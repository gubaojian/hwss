#ifndef slot_gateway_server_h
#define slot_gateway_server_h

#include "gateway_common.h"



using namespace wsg::gateway;

namespace wsg {
    namespace gateway {
        /**
        * custom socket data on per socket
        */
        struct WsgSlotSocketData {
            uint8_t role;
            uint8_t proto_version; //自定义通信协议版本，默认json，admin 和router才生效。
            int64_t inMessageCount = 0;
            int64_t outMessageCount = 0;
            int64_t connectTime = 0; //连接时间
            int32_t inMessageCountPerSeconds = 0; //每秒钟消息数量
            int64_t inMessageCountClockTime = 0; //每秒钟消息数量
            int64_t receivePingTime = 0;
            std::string appId;
            std::string connId;
            std::shared_ptr<std::string> serverConnId;
            std::shared_ptr<std::queue<WsgMessage> > messageQueue = nullptr;
        };


        //second clock time
        int64_t gatewaySlotSecondClockTime; //will update by client gateway every second.

        struct SlotFinderService {
            //only router connId ws map
            std::unordered_map<std::string, void *> slotConnIdWsMap;

            std::shared_ptr<std::vector<std::string> > slotConnIds;
        };


        class SlotGatewayServer {
        private:
            template<bool SSL>
            void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string &msg) {
                res->writeStatus(msg);
                res->end(msg, true);
            }

            inline std::string to_string(const std::string_view &str) {
                return std::string(str.data(), str.size());
            }

            std::string formatDateTime(int64_t timeSinceEpo) {
                if (timeSinceEpo <= 0) {
                        return "0";
                }
                auto timePoint = std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>(
                    std::chrono::milliseconds(timeSinceEpo + 28800000L));
                auto time = std::chrono::system_clock::to_time_t(timePoint);
                std::tm tm = *std::localtime(&time);
                auto formatTime = std::put_time(&tm, "%Y-%m-%d %H:%M:%S %Z");
                std::stringstream ss;
                ss << formatTime;
                return ss.str();
            }


            template<bool SSL>
            void handleUpgrade(uWS::HttpResponse<SSL> *res,
                               uWS::HttpRequest *req,
                               auto *context) {
                auto role = req->getQuery("role");
                if (role == "slot") {
                    auto slotAppId = to_string(req->getQuery("slotAppId"));
                    auto slotAppSecret = to_string(req->getQuery("slotAppSecret"));
                    if (slotAppId.empty() || slotAppSecret.empty()) {
                        failedUpgrade(res, "400 Bad Request missing slotAppId or slotAppSecret for server role");
                        return;
                    }
                    auto it = configFinder->appIdBusSlotsMap.find(slotAppId);
                    if (it == configFinder->appIdBusSlotsMap.end()) {
                        failedUpgrade(res, "400 Bad Request not exist slotAppId for role slot");
                        return;
                    }
                    bool authSuccess = false;
                    if (it->second.getSlotAppId() == slotAppId
                        && it->second.getSlotAppSecret() == slotAppSecret) {
                        authSuccess = true;
                    }
                    if (!authSuccess) {
                        failedUpgrade(res, "400 Bad Request slotAppId or slotAppToken check failed for slot role");
                        return;
                    }

                    auto connId = wsg::util::UUIDUtil::genUUID();
                    res->template upgrade<WsgSlotSocketData>({
                                                                 .role = wsg::gateway::Role_Slot,
                                                                 .proto_version = 0,
                                                                 .appId = slotAppId,
                                                                 .connId = connId,
                                                             }, req->getHeader("sec-websocket-key"),
                                                             req->getHeader("sec-websocket-protocol"),
                                                             req->getHeader("sec-websocket-extensions"),
                                                             context
                    );
                } else {
                    failedUpgrade(res, "400 Bad Request missing role query parameter, please pass connect role");
                }
            }


            template<bool SSL, typename UserData>
            void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
                WsgSlotSocketData *perSocketData = ws->getUserData();
                perSocketData->connectTime = gatewaySlotSecondClockTime;
                const std::string &connId = perSocketData->connId;
                if (perSocketData->role == wsg::gateway::Role_Slot) {
                    if (wsgDebug) {
                        std::cout << "slot connect open " << connId << std::endl;
                    }
                    slotFinderService->slotConnIdWsMap[connId] = ws;
                    slotFinderService->slotConnIds->emplace_back(connId);
                }
            }

            std::shared_ptr<std::queue<WsgMessage> > queueStringViewMessage(WsgSlotSocketData *perSocketData,
                                                                  const std::string_view &message,
                                                                  const uWS::OpCode &opCode) {
                std::shared_ptr<std::queue<WsgMessage> > messageQueue = perSocketData->messageQueue;
                auto msg = std::make_shared<std::string>(message);
                wsg::gateway::WsgMessage wsgMessage = {msg, opCode};
                if (messageQueue == nullptr) {
                    messageQueue = std::make_shared<std::queue<wsg::gateway::WsgMessage> >();
                    perSocketData->messageQueue = messageQueue;
                }
                messageQueue->push(wsgMessage);
                return messageQueue;
            }

            template<bool SSL, typename UserData>
            bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                               const std::string_view &message, const uWS::OpCode &opCode) {
                if (opCode == uWS::OpCode::TEXT) {
                    if (message == "connInfo") {
                        //help for debug
                        WsgSlotSocketData *perSocketData = ws->getUserData();
                        ++perSocketData->inMessageCount;
                        const std::string &connId = perSocketData->connId;
                        auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId());
                        auto status = ws->send(*packMessage, uWS::OpCode::TEXT);
                        ++perSocketData->outMessageCount;
                        return true;
                    } else if (message == "PING") {
                        //help for debug
                        WsgSlotSocketData *perSocketData = ws->getUserData();
                        ++perSocketData->inMessageCount;
                        ws->send("PONG", uWS::OpCode::TEXT);
                        ++perSocketData->outMessageCount;
                        return true;
                    }
                }
                return false;
            }

            template<bool SSL, typename UserData>
            void handleMessage(uWS::WebSocket<SSL, true, UserData> *ws,
                               const std::string_view &message, const uWS::OpCode &opCode) {
                if (opCode == uWS::OpCode::PING) {
                    ws->send("", uWS::OpCode::PONG);
                    return;
                }
                if (opCode == uWS::OpCode::PONG) {
                    return;
                }
                if (message.empty()) {
                    return; //ignore empty message
                }
                WsgSlotSocketData *perSocketData = ws->getUserData();

                //统计发送速度
                if (perSocketData->inMessageCountClockTime != gatewaySlotSecondClockTime) {
                    perSocketData->inMessageCountPerSeconds = 0;
                    perSocketData->inMessageCountClockTime = gatewaySlotSecondClockTime;
                }
                perSocketData->inMessageCountPerSeconds += 1;

                //看一下是否内置命令
                if (handleHelpCmd(ws, message, opCode)) {
                    return;
                }
                ++perSocketData->inMessageCount;
                if (perSocketData->role == wsg::gateway::Role_Slot) {
                    //数据是 JSON，但放到二进制字段中，减少编解码验证效率
                    if (opCode == uWS::OpCode::TEXT
                        || opCode == uWS::OpCode::BINARY) {
                        auto forwardMessage = std::make_shared<wsg::gateway::ForwardToClientMessage>();
                        forwardMessage->message = std::make_shared<std::string>(message);
                        wsg::gateway::forward::forwardMessageToClient(forwardMessage);
                    }
                }
            }

            /**
            *   alread send pong for ping. so none need send pong.
            *   if (opCode == PING) {
            *    webSocket->send(std::string_view(data, length), (OpCode) OpCode::PONG);
            *    if (webSocketContextData->pingHandler) {
            *     webSocketContextData->pingHandler(webSocket, {data, length});
            *   }
            *  }
            */
            template<bool SSL, typename UserData>
            void handlePing(uWS::WebSocket<SSL, true, UserData> *ws,
                            const std::string_view &message) {
                WsgSlotSocketData *perSocketData = ws->getUserData();
                perSocketData->receivePingTime = gatewaySlotSecondClockTime;
            }


            template<bool SSL, typename UserData>
            void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
                WsgSlotSocketData *perSocketData = ws->getUserData();
                std::shared_ptr<std::queue<WsgMessage> > messages = perSocketData->messageQueue;
                if (messages == nullptr) {
                    return;
                }
                if (wsgDebug) {
                    std::cout << "queue size " << messages->size() << " connId " << perSocketData->connId
                            << " role " << role_to_string(perSocketData->role) << std::endl;
                }

                while (!messages->empty()) {
                    const WsgMessage &message = messages->front();
                    auto status = ws->send(*message.msg, message.opCode);
                    if (status == uWS::WebSocket<SSL, true, UserData>::SendStatus::BACKPRESSURE) {
                        ++perSocketData->outMessageCount;
                        messages->pop();
                        break;
                    } else if (status == uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        break;
                    } else {
                        ++perSocketData->outMessageCount;
                        messages->pop();
                    }
                }
                if (wsgDebug) {
                    std::cout << "queue size drain " << messages->size() << std::endl;
                }
                if (messages->empty()) {
                    perSocketData->messageQueue = nullptr;
                }
            }

            template<bool SSL, typename UserData>
            void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view &reason) {
                WsgSlotSocketData *perSocketData = ws->getUserData(); //send close event. for client
                const std::string &connId = perSocketData->connId;
                if (wsgDebug) {
                    std::string role = role_to_string(perSocketData->role);
                    size_t queueSize = 0;
                    if (perSocketData->messageQueue != nullptr) {
                        queueSize = perSocketData->messageQueue->size();
                    }
                    std::cout << perSocketData->connId << " role " << role
                            << " code " << code << " reason " << reason
                            << " ip " << ws->getRemoteAddressAsText()
                            << " in " << perSocketData->inMessageCount << " out " << perSocketData->outMessageCount
                            << " queue " << queueSize
                            << " at time " << std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::high_resolution_clock::now().time_since_epoch()).count()
                            << std::endl;
                }
                perSocketData->messageQueue = nullptr;

                if (perSocketData->role == wsg::gateway::Role_Slot) {
                    slotFinderService->slotConnIdWsMap.erase(connId);
                    auto eraseIt = std::find(slotFinderService->slotConnIds->begin(),
                                             slotFinderService->slotConnIds->end(), connId);
                    if (eraseIt != slotFinderService->slotConnIds->end()) {
                        slotFinderService->slotConnIds->erase(eraseIt);
                    }
                }
            }


            template<bool SSL, typename UserData>
            void handleQueryConn(uWS::HttpResponse<SSL> *res, uWS::HttpRequest *req) {
                std::string connId = to_string(req->getQuery("connId"));
                std::string queryConnPwd = to_string(req->getQuery("queryConnPwd"));

                bool authSuccess = false;

                if (queryConnPwd == globalConfig->getDiagnosticToolPwd()) {
                    authSuccess = true;
                }

                //支持查询client等角色端连接信息
                uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData> *wsConn = nullptr;

                if (authSuccess) {
                    auto slotIt = slotFinderService->slotConnIdWsMap.find(connId);

                    if (slotIt != slotFinderService->slotConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData> *) slotIt->second;
                    }
                }


                std::stringstream os;
                os << "<!DOCTYPE html>" << std::endl;
                os << "<html lang=\"zh-CN\">" << std::endl;
                os << "<head>" << std::endl;
                os << "<head>" << std::endl;
                os << "<meta charset=\"UTF-8\">" << std::endl;
                os << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">" << std::endl;
                os << "<title>连接查询</title>" << std::endl;
                os << "<style>" << std::endl;
                os <<
                        "body{font-family:Arial,sans-serif;padding:20px;text-align:center}.search-container{max-width:600px;margin:50px auto}h1{color:#333;margin-bottom:20px}.search-box{display:flex;width:100%}input[type=text]{flex:1;padding:10px;border:1px solid #ddd;border-radius:4px 0 0 4px;font-size:16px}button{padding:10px 20px;background-color:#4caf50;color:#fff;border:none;border-radius:0 4px 4px 0;cursor:pointer;font-size:16px}button:hover{background-color:#45a049}.results{margin-top:30px;text-align:left}.result-item{padding:10px;border-bottom:1px solid #eee}.result-item:last-child{border-bottom:none}.no-results{color:#666;font-style:italic}"
                        << std::endl;
                os << "</style>" << std::endl;
                os << "<body>" << std::endl;


                os << " <div class=\"search-container\">" << std::endl;

                os << "<h1>连接查询</h1>" << std::endl;

                os << "<div class=\"search-box\">" << std::endl;
                os << "<input type=\"text\" id=\"search-input\"" << std::endl;
                os << "value=\"" << connId << "\"" << std::endl;
                os << "placeholder=\"输入连接标识符connId\">" << std::endl;
                os << "</div>" << std::endl;
                os << "<br/>" << std::endl;
                os << "<div class=\"search-box\">" << std::endl;
                os << "<input type=\"text\" id=\"pwd-input\"" << std::endl;
                os << "value=\"" << queryConnPwd << "\"" << std::endl;
                os << "placeholder=\"输入查询密码\">" << std::endl;
                os << "<button id=\"search-button\">查询</button>" << std::endl;
                os << "</div>" << std::endl;

                os << "<div class=\"results\" id=\"search-results\">" << std::endl;


                os << "<div class=\"no-result\">" << std::endl;
                if (wsConn != nullptr) {
                    wsg::gateway::WsgSlotSocketData *wsgData = (wsg::gateway::WsgSlotSocketData *) wsConn->getUserData();
                    os << "连接详细信息<br/>" << std::endl;
                    os << "角色: " << role_to_string(wsgData->role) << "<br/>" << std::endl;
                    os << "appId: " << wsgData->appId << "<br/>" << std::endl;
                    os << "connId: " << wsgData->connId << "<br/>" << std::endl;
                    os << "发送数量: " << wsgData->inMessageCount << "<br/>" << std::endl;
                    os << "接收数量: " << wsgData->outMessageCount << "<br/>" << std::endl;
                    os << "连接时长: " << ((gatewaySlotSecondClockTime - wsgData->connectTime) / 1000)
                            << "s" << "<br/>" << std::endl;
                    os << "连接时间since_epoch: " << wsgData->connectTime << "<br/>" << std::endl;
                    os << "连接时间: " << formatDateTime(wsgData->connectTime) << "<br/>" << std::endl;
                    os << "client最近每秒消息数: " << wsgData->inMessageCountPerSeconds << "<br/>" << std::endl;
                    if (wsgData->inMessageCountClockTime > 0) {
                        os << "client最近消息时间: " << formatDateTime(wsgData->inMessageCountClockTime) << "<br/>" <<
                                std::endl;
                    } else {
                        os << "client无任息发送 " << "<br/>" << std::endl;
                    }
                    if (wsgData->receivePingTime > 0) {
                        os << "收到ping时间: " << formatDateTime(wsgData->receivePingTime) << "<br/>" << std::endl;
                    } else {
                        os << "收到ping时间: 无" << "<br/>" << std::endl;
                    }
                    os << "连接Ip: " << wsConn->getRemoteAddressAsText() << "<br/>" << std::endl;
                    os << "处理服务器: " << wsgData->serverConnId << "<br/>" << std::endl;
                    if (wsgData->messageQueue) {
                        os << "消息队列: " << wsgData->messageQueue->size() << "<br/>" << std::endl;
                    }
                }

                if (authSuccess) {
                    if (wsConn == nullptr) {
                        os << "未找到连接信息<br/>" << std::endl;
                    }
                } else {
                    if (queryConnPwd.empty()) {
                        os << "请输入查询密码<br/>" << std::endl;
                    } else {
                        os << "查询密码错误<br/>" << std::endl;
                    }
                }

                if (authSuccess) {
                    os << " <br/>" << std::endl;
                    os << "slot连接数量: " << slotFinderService->slotConnIdWsMap.size() << " <br/>" << std::endl;
                }

                os << "</div>" << std::endl;

                os << "</div>" << std::endl;

                os << "</div>" << std::endl;


                os << " <script>" << std::endl;
                os << " document.getElementById('search-button').addEventListener('click', function() {" << std::endl;
                os << " var searchTerm = document.getElementById('search-input').value.trim();" << std::endl;
                os << " var pwd = document.getElementById('pwd-input').value.trim();" << std::endl;
                os << " var href = window.location.href.split(\"?\")[0];" << std::endl;
                os << " var url = href + \"?connId=\" +  searchTerm + \"&queryConnPwd=\" + pwd;" << std::endl;
                os << " window.location.href = url;" << std::endl;
                os << "});" << std::endl;
                os << "</script>" << std::endl;

                os << "</body>" << std::endl;
                os << "</html>" << std::endl;


                res->writeHeader("Connection", "keep-alive");
                res->end(os.str());
                res->onAborted([]() {
                });
            }


            /**
            * @brief  bus slot 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
            * @tparam SSL
            * @tparam UserData
            */
            template <bool SSL, typename UserData> void startPingPongForSlotTimer() {
                struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(SlotGatewayServer*));
                SlotGatewayServer* outerTarget  = (SlotGatewayServer* )us_timer_ext(delayTimer);
                outerTarget = this;
                memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(SlotGatewayServer*));

                us_timer_set(delayTimer, [](struct us_timer_t *t) {
                    SlotGatewayServer* target;
                    memcpy(&target, us_timer_ext(t), sizeof(SlotGatewayServer*));
                    auto&  slotConnIdWsMap = target->slotFinderService->slotConnIdWsMap;
                    if (wsgDebug) {
                        if (!slotConnIdWsMap.empty()) {
                            std::cout << "ping keep alive for slot connection " << slotConnIdWsMap.size() << std::endl;
                        }
                    }
                    for (auto it = slotConnIdWsMap.begin(); it != slotConnIdWsMap.end(); ++it) {
                        uWS::WebSocket<SSL, true, UserData>* slotWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                        slotWs->send("",  uWS::OpCode::PING);
                        slotWs->send("",  uWS::OpCode::PONG);
                    }
                },
                (30 + std::rand()%15)*1000, 30*1000);  //保活30s一次。
            }


            /**
            * @brief  更新timer信息
            * @tparam SSL
            * @tparam UserData
            */
            template <bool SSL, typename UserData> void startUpdateClockTimeTimer() {
                struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(SlotGatewayServer*));
                SlotGatewayServer* outerTarget  = (SlotGatewayServer* )us_timer_ext(delayTimer);
                outerTarget = this;
                memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(SlotGatewayServer*));
                us_timer_set(delayTimer, [](struct us_timer_t *t) {
                    SlotGatewayServer* target;
                    memcpy(&target, us_timer_ext(t), sizeof(SlotGatewayServer*));
                    auto clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                    if (wsgDebug) {
                        std::cout << "update slot gateway system clock time " << clockTime << std::endl;
                    }
                    wsg::gateway::gatewaySlotSecondClockTime =  clockTime;
                },
                700, 1*1000);  //1s更新一次,前面一次随机，防止都在同一时刻，打印log错乱。
            }




            // wss协议，ssl连接
            void runWssApp() {
                startPingPongForSlotTimer<true, WsgSlotSocketData>();
                startUpdateClockTimeTimer<true, WsgSlotSocketData>();
                auto app = uWS::SSLApp({
                    .key_file_name = globalConfig->getSlotGatewayKeyFileName().c_str(),
                    .cert_file_name = globalConfig->getSlotGatewayCertFileName().c_str(),
                    .passphrase = globalConfig->getSlotGatewayPassphrase().c_str()
                });
                app.any("/*", [](auto *res, auto */*req*/) {
                    res->writeStatus("404 File Not Found");
                    res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                });
                app.get("/diagnosticSlotConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest *req) {
                    handleQueryConn<true, WsgSlotSocketData>(res, req);
                });
                app.ws<WsgSlotSocketData>("/wsg", {
                     .compression = uWS::DISABLED,
                     .idleTimeout = 60,
                     .maxBackpressure = 1024 * 1024,
                     .closeOnBackpressureLimit = false,
                     .resetIdleTimeoutOnSend = true,
                     .sendPingsAutomatically = true,
                     /* Handlers */
                     .upgrade = [this](uWS::HttpResponse<true> *res, uWS::HttpRequest *req,
                                   auto *context) {
                         handleUpgrade<true>(res, req, context);
                     },
                     .open = [this](auto *ws) {
                         handleOpen<true, WsgSlotSocketData>(ws);
                     },
                     .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                         handleMessage<true, WsgSlotSocketData>(ws, message, opCode);
                     },
                     .drain = [this](auto *ws) {
                         handleDrain<true, WsgSlotSocketData>(ws);
                     },
                     .ping = [this](auto *ws, std::string_view message) {
                         handlePing<true, WsgSlotSocketData>(ws, message);
                     },

                     .close = [this](auto *ws, int code, std::string_view message) {
                         handleClose<true, WsgSlotSocketData>(ws, code, message);
                     }
                 }).listen((int) globalConfig->getSlotGatewayPort(), [this](const auto *listen_socket) {
                         loop = uWS::Loop::get();
                         if (listen_socket) {
                            std::cout << "slot gateway server Start Success" << std::endl;
                        } else {
                            std::cout << "slot gateway server Start Failed" << std::endl;
                        }
                }).run();
            }

            //ws协议，非ssl连接
            void runWsApp() {
                startPingPongForSlotTimer<false, WsgSlotSocketData>();
                startUpdateClockTimeTimer<false, WsgSlotSocketData>();
                auto app = uWS::App({
                    /* There are example certificates in uWebSockets.js repo */
                    .key_file_name = "",
                    .cert_file_name = "",
                    .passphrase = ""
                });
                app.any("/*", [](auto *res, auto */*req*/) {
                    res->writeStatus("404 File Not Found");
                    res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                });
                app.get("/diagnosticSlotConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest *req) {
                    handleQueryConn<false, WsgSlotSocketData>(res, req);
                });
                app.ws<WsgSlotSocketData>("/slot", {
                      /* Settings */
                      .compression = uWS::DISABLED,
                      .idleTimeout = 60,
                      .maxBackpressure = 1024 * 1024,
                      .closeOnBackpressureLimit = false,
                      .resetIdleTimeoutOnSend = true,
                      .sendPingsAutomatically = true,
                      /* Handlers */
                      .upgrade = [this](uWS::HttpResponse<false> *res, uWS::HttpRequest *req,
                                        auto *context) {
                          handleUpgrade<false>(res, req, context);
                      },
                      .open = [this](auto *ws) {
                          handleOpen<false, WsgSlotSocketData>(ws);
                      },
                      .message = [this
                      ](auto *ws, std::string_view message, uWS::OpCode opCode) {
                          handleMessage<false, WsgSlotSocketData>(ws, message, opCode);
                      },
                      .drain = [this](auto *ws) {
                          handleDrain<false, WsgSlotSocketData>(ws);
                      },
                      .ping = [this](auto *ws, std::string_view message) {
                          handlePing<false, WsgSlotSocketData>(ws, message);
                      },
                      .close = [this](auto *ws, int code, std::string_view message) {
                          handleClose<false, WsgSlotSocketData>(ws, code, message);
                      }
                  }).listen((int) globalConfig->getSlotGatewayPort(), [this](const auto *listen_socket) {
                        loop = uWS::Loop::get();
                        if (listen_socket) {
                            std::cout << "slot gateway server Start Success" << std::endl;
                        } else {
                            std::cout << "slot gateway server Start Failed" << std::endl;
                        }
                 }).run();
            }

        public:
            void runApp() {
                wsg::gateway::gatewaySlotSecondClockTime = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                slotFinderService = std::make_shared<wsg::gateway::SlotFinderService>();
                std::cout << "Slot gateway server use protocol "
                        << globalConfig->getSlotGatewayProtocol()
                        << " at port " << globalConfig->getSlotGatewayPort() << std::endl;

                if (globalConfig->getSlotGatewayProtocol() == "wss") {
                    runWssProtocol = true;
                    std::cout << "you can connect by path: wss://127.0.0.1:"
                                    << globalConfig->getSlotGatewayPort() << "/slot"
                                    << std::endl;
                    std::cout << "you can query Slot conn info by url" << std::endl;
                    std::cout << "https://127.0.0.1:"
                            << globalConfig->getSlotGatewayPort()
                            << "/diagnosticSlotConn.htm" << std::endl;
                    runWssApp();
                } else {
                    runWssProtocol = false;
                    std::cout << "you can connect by path: ws://127.0.0.1:"
                                    << globalConfig->getSlotGatewayPort() << "/slot"
                                    << std::endl;
                    std::cout << "you can query Slot conn info by url" << std::endl;
                    std::cout << "http://127.0.0.1:"
                            << globalConfig->getSlotGatewayPort()
                            << "/diagnosticSlotConn.htm" << std::endl;
                    runWsApp();
                }
            }

        private:
            bool runWssProtocol = false;
            uWS::Loop *loop = nullptr;
            std::shared_ptr<wsg::gateway::SlotFinderService> slotFinderService;
        };
    }
}


#endif
