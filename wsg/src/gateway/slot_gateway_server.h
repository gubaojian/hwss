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
            std::shared_ptr<std::deque<WsgMessage> > messageQueue = nullptr;
        };


        //second clock time
        int64_t gatewaySlotSecondClockTime; //will update by client gateway every second.

        struct SlotFinderService {
            //only router connId ws map
            std::unordered_map<std::string, void *> slotConnIdWsMap;

            std::shared_ptr<std::vector<std::string>> slotConnIds;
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

            template <bool SSL> std::string getRemoteIp(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                auto ip = res->getRemoteAddressAsText();
                if (ip.starts_with("127.0.0")) {
                    auto headerIp =  req->getHeader("X-Real-IP");
                    if (!headerIp.empty()) {
                        return std::string(headerIp);
                    }
                }
                return std::string(ip);
            }


            template<bool SSL>
            void handleUpgrade(uWS::HttpResponse<SSL> *res,
                               uWS::HttpRequest *req,
                               auto *context) {
                auto role = req->getQuery("role");
                if (role == "slot") {
                    auto slotAppId = to_string(req->getQuery("slotAppId"));
                    auto slotAppSecret = to_string(req->getQuery("slotAppSecret"));

                    if (slotIpWhitelist.hasWhiteList()) {
                        auto ip = getRemoteIp(res, req);
                        if (!slotIpWhitelist.inWhiteList(ip)) {
                            failedUpgrade(res, "400 Bad Request ip not in whitelist");
                            return;
                        }
                    }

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

            std::shared_ptr<std::deque<WsgMessage> > queueStringViewMessage(WsgSlotSocketData *perSocketData,
                                                                  const std::string_view &message,
                                                                  const uWS::OpCode &opCode) {
                std::shared_ptr<std::deque<WsgMessage> > messageQueue = perSocketData->messageQueue;
                WsgMessage wsgMessage = {std::make_shared<std::string>(message), opCode};
                if (messageQueue == nullptr) {
                    messageQueue = std::make_shared<std::deque<wsg::gateway::WsgMessage> >();
                    perSocketData->messageQueue = messageQueue;
                }
                messageQueue->push_back(wsgMessage);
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
                        auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId(), slotGatewayPort);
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
                std::shared_ptr<std::deque<WsgMessage> > messages = perSocketData->messageQueue;
                if (messages == nullptr) {
                    return;
                }
                if (wsgDebug) {
                    std::cout << "slot queue size " << messages->size() << " connId " << perSocketData->connId
                            << " role " << role_to_string(perSocketData->role) << std::endl;
                }

                std::vector<uWS::uWSMessage> batchMessages;
                batchMessages.reserve(SEND_BATCH_MESSAGE_SIZE);
                while (!messages->empty()) {
                    if (!ws->hasSendBufferSpace()) {
                        break;
                    }
                    size_t batchSize = SEND_BATCH_MESSAGE_SIZE;
                    if (messages->size() < batchSize) {
                        batchSize = messages->size();
                    }
                    for (int i=0; i<batchSize; i++) {
                        uWS::uWSMessage uMessage{*(messages->at(i).msg), messages->at(i).opCode};
                        batchMessages.push_back(uMessage);
                    }
                    ws->sendBatch(batchMessages);
                    perSocketData->outMessageCount += batchSize;
                    batchMessages.clear();
                    for (int i=0; i<batchSize; i++) {
                        messages->pop_front();
                    }
                }

                if (wsgDebug) {
                    std::cout << "slot queue size drain " << messages->size() << std::endl;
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

            template <bool SSL, typename UserData> void handleQueryAllConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    auto serverIt = slotFinderService->slotConnIdWsMap.begin();
                    nlohmann::ordered_json array;
                    size_t maxCount = 32;
                    for (; serverIt != slotFinderService->slotConnIdWsMap.end(); ++serverIt) {
                        if (maxCount <= 0) {
                            nlohmann::ordered_json json;
                            json["tip"] = "over max query count. max query count is 32";
                            array.push_back(json);
                            break;
                        }
                        --maxCount;
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData> *wsConn = nullptr;
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData>*)serverIt->second;
                        wsg::gateway::WsgSlotSocketData* wsgData = (wsg::gateway::WsgSlotSocketData*)wsConn->getUserData();
                        {
                            nlohmann::ordered_json json;
                            json["connId"] = wsgData->connId;
                            json["connIdHash"] = stringHash(wsgData->connId);
                            json["role"] = role_to_string(wsgData->role);
                            json["appId"] = (wsgData->appId);
                            json["inMessageCount"] = wsgData->inMessageCount;
                            json["outMessageCount"] = wsgData->outMessageCount;
                            json["connectionDurationSec"] =  ((gatewaySlotSecondClockTime - wsgData->connectTime)/1000);
                            json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                            json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                            json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                            json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                            if (wsgData->messageQueue) {
                                json["messageQueueSize"] = wsgData->messageQueue->size();
                            } else {
                                json["messageQueueSize"] = 0;
                            }
                            json["totalConn"] = slotFinderService->slotConnIdWsMap.size();
                            json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                            json["connIp"] = wsConn->getRemoteAddressAsText();
                            json["bufferedAmount"] = wsConn->getBufferedAmount();
                            array.push_back(json);
                        }
                    }
                    if (slotFinderService->slotConnIdWsMap.empty()) {
                        nlohmann::ordered_json json;
                        json["msg"] = "none slot connect";
                        array.push_back(json);
                    }
                    std::string response = array.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

               template <bool SSL, typename UserData> void handleQueryOneConnJson(const std::string& connId, uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData> *wsConn = nullptr;
                    auto serverIt = slotFinderService->slotConnIdWsMap.find(connId);

                    if (serverIt != slotFinderService->slotConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSlotSocketData>*)serverIt->second;
                    }

                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"conn not found\"}");
                        return;
                    }
                    wsg::gateway::WsgSlotSocketData* wsgData = (wsg::gateway::WsgSlotSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = (wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((gatewaySlotSecondClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = slotFinderService->slotConnIdWsMap.size();
                    json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                    json["connIp"] = wsConn->getRemoteAddressAsText();
                    json["bufferedAmount"] = wsConn->getBufferedAmount();
                    std::string response = json.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }



            template<bool SSL, typename UserData>
            void handleQueryConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest *req) {
                auto ip = getRemoteIp(res, req);
                if (diagnosticToolIpWhitelist.hasWhiteList()) {
                    if (!diagnosticToolIpWhitelist.inWhiteList(ip)) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        auto& html = wsg::html::errorIpPageJson;
                        res->end({html.data(), html.size()});
                        return;
                    }
                }

                std::string type= to_string(req->getQuery("type"));
                std::string connId = to_string(req->getQuery("connId"));
                std::string appId = to_string(req->getQuery("appId"));
                std::string diagnosticToolPwd = to_string(req->getQuery("diagnosticToolPwd"));

                if(diagnosticToolPwd != globalConfig->getDiagnosticToolPwd()) {
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end("{\"success\":false,\"code\":-10,\"msg\":\"diagnosticToolPwd not right\"}");
                    return;
                }

                if ("queryAll" == type) {
                    handleQueryAllConnJson<SSL, UserData>(res, req);
                    return;
                }
                handleQueryOneConnJson<SSL, UserData>(connId, res, req);
            }

            template<bool SSL, typename UserData>
            void handleQueryConnHtml(uWS::HttpResponse<SSL> *res, uWS::HttpRequest *req) {
                auto ip = getRemoteIp(res, req);
                if (diagnosticToolIpWhitelist.hasWhiteList()) {
                    if (!diagnosticToolIpWhitelist.inWhiteList(ip)) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        auto& html = wsg::html::errorIpPageJson;
                        res->end({html.data(), html.size()});
                        return;
                    }
                }
                res->writeHeader("content-type", "text/html; charset=utf-8");
                auto& html = wsg::html::slotQueryConnPageHtml();
                res->end({html.data(), html.size()});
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
                    if (wsgSystemClockDebug) {
                        std::cout << "slot gateway update system clock time " << clockTime << std::endl;
                    }
                    wsg::gateway::gatewaySlotSecondClockTime =  clockTime;
                },
                1000, 1*1000);  //1s更新一次,前面一次随机，防止都在同一时刻，打印log错乱。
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
                app.get("/diagnosticSlotConn.json", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                      handleQueryConnJson<true, WsgSlotSocketData>(res, req);
                   });
                app.get("/diagnosticSlotConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                    handleQueryConnHtml<true, WsgSlotSocketData>(res, req);
                });
                app.ws<WsgSlotSocketData>("/slot", {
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
                app.get("/diagnosticSlotConn.json", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                     handleQueryConnJson<false, WsgSlotSocketData>(res, req);
                  });
                app.get("/diagnosticSlotConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                    handleQueryConnHtml<false, WsgSlotSocketData>(res, req);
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
                slotFinderService->slotConnIds  = std::make_shared<std::vector<std::string>>();
                slotGatewayPort = std::to_string(globalConfig->getSlotGatewayPort());
                if (!globalConfig->getSlotGatewayIpWhitelist().empty()) {
                    auto&  patterns = globalConfig->getSlotGatewayIpWhitelist();
                    for (auto pattern : patterns) {
                        slotIpWhitelist.addPattern(pattern);
                    }
                    slotIpWhitelist.addPattern("127.0.0.*");
                }
                if (!globalConfig->getDiagnosticToolIpWhitelist().empty()) {
                    auto&  patterns = globalConfig->getDiagnosticToolIpWhitelist();
                    for (auto pattern : patterns) {
                        diagnosticToolIpWhitelist.addPattern(pattern);
                    }
                    diagnosticToolIpWhitelist.addPattern("127.0.0.*");
                }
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
            std::string slotGatewayPort;
            bool runWssProtocol = false;
            std::hash<std::string> stringHash;
            uWS::Loop *loop = nullptr;
            std::shared_ptr<wsg::gateway::SlotFinderService> slotFinderService;
            IpMatcherPcre2 slotIpWhitelist;
            IpMatcherPcre2 diagnosticToolIpWhitelist;
        };
    }
}


#endif
