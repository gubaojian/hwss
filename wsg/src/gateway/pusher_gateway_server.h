
#ifndef pusher_gateway_server_h
#define pusher_gateway_server_h


#include "gateway_common.h"
#include "slot_gateway_server.h"


using namespace wsg::gateway;

namespace wsg {
    namespace gateway {

        //second clock time
        int64_t gatewayPusherSecondClockTime; //will update by client gateway every second.

        /**
        * custom socket data on per socket
        */
        struct WsgPusherSocketData {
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
            std::shared_ptr<std::queue<WsgMessage>> messageQueue = nullptr;
        };

        struct PusherFinderService {
            //only pusher connId ws map
            std::unordered_map<std::string, void*> pusherConnIdWsMap;
        };

         class PusherGatewayServer {
         private:
                template <bool SSL> void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
                    res->writeStatus(msg);
                    res->end(msg, true);
                }

                inline std::string to_string(const std::string_view& str) {
                    return std::string(str.data(), str.size());
                }

                std::string formatDateTime(int64_t timeSinceEpo) {
                    if (timeSinceEpo <= 0) {
                        return "0";
                    }
                    auto timePoint = std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>(std::chrono::milliseconds(timeSinceEpo + 28800000L));
                    auto time =  std::chrono::system_clock::to_time_t(timePoint);
                    std::tm tm = *std::localtime(&time);
                    auto formatTime = std::put_time(&tm, "%Y-%m-%d %H:%M:%S %Z");
                    std::stringstream ss;
                    ss << formatTime;
                    return ss.str();
                }

                template <bool SSL> void handleUpgrade(uWS::HttpResponse<SSL> *res,
                                                        uWS::HttpRequest* req,
                                                        auto *context) {
                    auto role = req->getQuery("role");
                    if (role == "pusher") {
                        auto pusherAppId = to_string(req->getQuery("pusherAppId"));
                        auto pusherAppSecret = to_string(req->getQuery("pusherAppSecret"));
                        if (pusherAppId.empty() || pusherAppSecret.empty()) {
                            failedUpgrade(res, "400 Bad Request missing pusherAppId or pusherAppSecret for server role");
                            return;
                        }
                        auto it = configFinder->appIdPushersMap.find(pusherAppId);
                        if (it == configFinder->appIdPushersMap.end()) {
                            failedUpgrade(res, "400 Bad Request not exist pusherAppId for role pusher");
                            return;
                        }
                        bool authSuccess = false;
                        if (it->second.getPusherAppId() == pusherAppId && it->second.getPusherAppSecret() == pusherAppSecret) {
                            authSuccess = true;
                        }
                        if (!authSuccess) {
                            failedUpgrade(res, "400 Bad Request pusherAppId or pusherAppToken check failed for role pusher");
                            return;
                        }

                        auto connId = wsg::util::UUIDUtil::genUUID();
                        res->template upgrade<WsgPusherSocketData>({
                            .role = wsg::gateway::Role_Pusher,
                            .proto_version = 0,
                            .appId = pusherAppId,
                            .connId = connId,
                        },  req->getHeader("sec-websocket-key"),
                            req->getHeader("sec-websocket-protocol"),
                            req->getHeader("sec-websocket-extensions"),
                            context
                        );
                    } else {
                        failedUpgrade(res, "400 Bad Request missing role query parameter, please pass connect role");
                    }
                }


                template <bool SSL, typename UserData> void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgPusherSocketData* perSocketData = ws->getUserData();
                    perSocketData->connectTime = gatewayPusherSecondClockTime;
                    const std::string& connId = perSocketData->connId;
                    if (perSocketData->role == wsg::gateway::Role_Pusher) {
                        if (wsgDebug) {
                            std::cout << "pusher connect open " << connId << std::endl;
                        }
                        pusherFinderService->pusherConnIdWsMap[connId] = ws;
                    }
                }

                std::shared_ptr<std::queue<WsgMessage>> queueStringViewMessage(WsgPusherSocketData* perSocketData,
                    const std::string_view& message,
                    const uWS::OpCode& opCode) {
                    std::shared_ptr<std::queue<WsgMessage>> messageQueue = perSocketData->messageQueue;
                    auto msg = std::make_shared<std::string>(message);
                    wsg::gateway::WsgMessage wsgMessage = {msg, opCode};
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::queue<wsg::gateway::WsgMessage>>();
                        perSocketData->messageQueue = messageQueue;
                    }
                    messageQueue->push(wsgMessage);
                    return messageQueue;
                }

                template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {

                    if(opCode == uWS::OpCode::TEXT) {
                        if (message == "cmdQueryConnInfo") { //help for debug
                            WsgPusherSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            const std::string& connId = perSocketData->connId;
                            auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId());
                            auto status = ws->send(*packMessage, uWS::OpCode::TEXT);
                            ++perSocketData->outMessageCount;
                            return true;
                        } else if (message == "PING") { //help for debug
                            WsgPusherSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            ws->send("PONG", uWS::OpCode::TEXT);
                            ++perSocketData->outMessageCount;
                            return true;
                        }
                    }
                    return false;
                }


                template <bool SSL, typename UserData> void handleMessage(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {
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
                    WsgPusherSocketData* perSocketData = ws->getUserData();

                    //统计发送速度
                    if (perSocketData->inMessageCountClockTime != gatewayPusherSecondClockTime) {
                        perSocketData->inMessageCountPerSeconds = 0;
                        perSocketData->inMessageCountClockTime = gatewayPusherSecondClockTime;
                    }
                    perSocketData->inMessageCountPerSeconds += 1;

                    //看一下是否内置命令
                    if (handleHelpCmd(ws, message, opCode)) {
                        return;
                    }

                    ++perSocketData->inMessageCount;
                    if (perSocketData->role == wsg::gateway::Role_Pusher) {
                        //数据是 JSON，但放到二进制字段中，减少编解码验证效率
                        if(opCode == uWS::OpCode::TEXT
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
                template <bool SSL, typename UserData> void handlePing(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message){
                    WsgPusherSocketData* perSocketData = ws->getUserData();
                    perSocketData->receivePingTime = gatewayPusherSecondClockTime;
                }


                template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgPusherSocketData* perSocketData = ws->getUserData();
                    std::shared_ptr<std::queue<WsgMessage>> messages = perSocketData->messageQueue;
                    if (messages == nullptr) {
                        return;
                    }
                    if (wsgDebug) {
                        std::cout << "queue size " << messages->size() << " connId " << perSocketData->connId
                        << " role " << role_to_string(perSocketData->role) << std::endl;
                    }

                    while (!messages->empty()) {
                        const WsgMessage&  message = messages->front();
                        auto status = ws->send(*message.msg, message.opCode);
                        if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::BACKPRESSURE) {
                            ++perSocketData->outMessageCount;
                            messages->pop();
                            break;
                        } else if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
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

                template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
                    WsgPusherSocketData* perSocketData = ws->getUserData();  //send close event. for client
                    const std::string& connId = perSocketData->connId;
                    if (wsgDebug) {
                        std::string role = role_to_string(perSocketData->role);
                        size_t queueSize = 0;
                        if (perSocketData->messageQueue != nullptr) {
                            queueSize = perSocketData->messageQueue->size();
                        }
                        std::cout << perSocketData->connId << " role " << role
                            << " code " << code << " reason " << reason
                            << " ip " <<  ws->getRemoteAddressAsText()
                            << " in " << perSocketData->inMessageCount << " out " << perSocketData->outMessageCount
                            << " queue " << queueSize
                            << " at time " << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now().time_since_epoch()).count()
                            << std::endl;
                    }
                    perSocketData->messageQueue = nullptr;
                    if (perSocketData->role == wsg::gateway::Role_Pusher) {
                        pusherFinderService->pusherConnIdWsMap.erase(connId);
                    }
                }

                template <bool SSL, typename UserData> void handleRestfulSendMsg(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                        const std::string contentType(req->getHeader("content-type"));
                        if (contentType.empty() || contentType.find("application/json") < 0) {
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-1,\"msg\":\"please pass content-type with applicaiton/json\"}");
                            return;
                        }
                        const std::string query(req->getQuery());
                        const auto queryParameters = wsg::util::Uri::parseQuery(query);
                        const std::string role(wsg::util::Uri::getParameter(queryParameters, "role"));
                        const std::string pusherAppId(wsg::util::Uri::getParameter(queryParameters, "pusherAppId"));
                        const std::string pusherAppSecret(wsg::util::Uri::getParameter(queryParameters,"pusherAppSecret"));
                        if (role == "pusher") {
                            auto it = configFinder->appIdPushersMap.find(pusherAppId);
                            if (it == configFinder->appIdPushersMap.end()) {
                                res->writeHeader("Connection", "keep-alive");
                                res->end("{\"success\":false,\"code\":-2,\"msg\":\"Bad Request not exist pusherAppId for role pusher\"}");
                                return;
                            }
                            bool authSuccess = false;
                            if (it->second.getPusherAppId() == pusherAppId && it->second.getPusherAppSecret() == pusherAppSecret) {
                                authSuccess = true;
                            }
                            if (!authSuccess) {
                                res->writeHeader("Connection", "keep-alive");
                                res->end("{\"success\":false,\"code\":-3,\"msg\":\" pusherAppId pusherAppSecret not match\"}");
                                return;
                            }
                        } else {
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-10,\"msg\":\"only role pusher support send msg via restful api\"}");
                            return;
                        }
                        std::shared_ptr<std::string> body = std::make_shared<std::string>();
                        res->onData([body, res, role](std::string_view buffer, bool isLast) {
                            body->append(buffer);
                            if(isLast) {
                                auto forwardMessage = std::make_shared<wsg::gateway::ForwardToClientMessage>();
                                forwardMessage->message = body;
                                wsg::gateway::forward::forwardMessageToClient(forwardMessage);
                                res->writeHeader("Connection", "keep-alive");
                                res->end(R"({"success":true,"code":0,"msg":"send success"})");
                            }
                        });
                        res->onAborted([]() {});
                }

                template <bool SSL, typename UserData> void handleQueryConn(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    std::string connId = to_string(req->getQuery("connId"));
                    std::string queryConnPwd = to_string(req->getQuery("queryConnPwd"));

                    bool authSuccess = false;

                    if(queryConnPwd == globalConfig->getDiagnosticToolPwd()) {
                        authSuccess = true;
                    }

                    //支持查询client等角色端连接信息
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData> *wsConn = nullptr;

                    if (authSuccess) {
                        auto pusherIt = pusherFinderService->pusherConnIdWsMap.find(connId);
                        if (pusherIt != pusherFinderService->pusherConnIdWsMap.end()) {
                            wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData>*)pusherIt->second;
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
                    os << "body{font-family:Arial,sans-serif;padding:20px;text-align:center}.search-container{max-width:600px;margin:50px auto}h1{color:#333;margin-bottom:20px}.search-box{display:flex;width:100%}input[type=text]{flex:1;padding:10px;border:1px solid #ddd;border-radius:4px 0 0 4px;font-size:16px}button{padding:10px 20px;background-color:#4caf50;color:#fff;border:none;border-radius:0 4px 4px 0;cursor:pointer;font-size:16px}button:hover{background-color:#45a049}.results{margin-top:30px;text-align:left}.result-item{padding:10px;border-bottom:1px solid #eee}.result-item:last-child{border-bottom:none}.no-results{color:#666;font-style:italic}" << std::endl;
                    os << "</style>" << std::endl;
                    os << "<body>" << std::endl;


                    os << " <div class=\"search-container\">" << std::endl;

                    os << "<h1>连接查询</h1>" << std::endl;

                    os << "<div class=\"search-box\">" << std::endl;
                    os << "<input type=\"text\" id=\"search-input\"" << std::endl;
                    os << "value=\""<<  connId << "\"" << std::endl;
                    os << "placeholder=\"输入连接标识符connId\">" << std::endl;
                    os << "</div>" << std::endl;
                    os << "<br/>" << std::endl;
                    os << "<div class=\"search-box\">" << std::endl;
                    os << "<input type=\"text\" id=\"pwd-input\"" << std::endl;
                    os << "value=\""<<  queryConnPwd << "\"" << std::endl;
                    os << "placeholder=\"输入查询密码\">" << std::endl;
                    os << "<button id=\"search-button\">查询</button>" << std::endl;
                    os << "</div>" << std::endl;

                    os << "<div class=\"results\" id=\"search-results\">" << std::endl;


                    os << "<div class=\"no-result\">" << std::endl;
                    if(wsConn != nullptr) {
                        wsg::gateway::WsgPusherSocketData* wsgData = (wsg::gateway::WsgPusherSocketData*)wsConn->getUserData();
                        os << "连接详细信息<br/>" << std::endl;
                        os << "角色: " << role_to_string(wsgData->role) << "<br/>"<< std::endl;
                        os << "appId: " << wsgData->appId << "<br/>"<< std::endl;
                        os << "connId: " << wsgData->connId << "<br/>"<< std::endl;
                        os << "发送数量: " << wsgData->inMessageCount << "<br/>"<< std::endl;
                        os << "接收数量: " << wsgData->outMessageCount << "<br/>"<< std::endl;
                        os << "连接时长: " << ((gatewayPusherSecondClockTime - wsgData->connectTime)/1000)
                                        << "s" << "<br/>"<< std::endl;
                        os << "连接时间since_epoch: " << wsgData->connectTime << "<br/>"<< std::endl;
                        os << "连接时间: " << formatDateTime(wsgData->connectTime) << "<br/>"<< std::endl;
                        os << "client最近每秒消息数: " << wsgData->inMessageCountPerSeconds << "<br/>"<< std::endl;
                        if (wsgData->inMessageCountClockTime > 0 ){
                            os << "client最近消息时间: " << formatDateTime(wsgData->inMessageCountClockTime) << "<br/>"<< std::endl;
                        } else {
                            os << "client无任息发送 " << "<br/>"<< std::endl;
                        }
                        if (wsgData->receivePingTime > 0 ) {
                            os << "收到ping时间: " << formatDateTime(wsgData->receivePingTime) << "<br/>"<< std::endl;
                        } else {
                            os << "收到ping时间: 无" << "<br/>"<< std::endl;
                        }
                        os << "连接Ip: " << wsConn->getRemoteAddressAsText() << "<br/>"<< std::endl;
                        if (wsgData->messageQueue) {
                            os << "消息队列: " << wsgData->messageQueue->size() << "<br/>"<< std::endl;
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
                        os << "pusher连接数量: " << pusherFinderService->pusherConnIdWsMap.size() << " <br/>" << std::endl;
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
                    res->onAborted([]() {});
                }

                /**
                * @brief  bus slot 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void startPingPongForPusherTimer() {
                    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(PusherGatewayServer*));
                    PusherGatewayServer* outerTarget  = (PusherGatewayServer* )us_timer_ext(delayTimer);
                    outerTarget = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(PusherGatewayServer*));

                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        PusherGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(PusherGatewayServer*));
                        auto&  pusherConnIdWsMap = target->pusherFinderService->pusherConnIdWsMap;
                        if (wsgDebug) {
                            if (!pusherConnIdWsMap.empty()) {
                                std::cout << "ping keep alive for pusher connection " << pusherConnIdWsMap.size() << std::endl;
                            }
                        }
                        for (auto it = pusherConnIdWsMap.begin(); it != pusherConnIdWsMap.end(); ++it) {
                            uWS::WebSocket<SSL, true, UserData>* pusherWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                            pusherWs->send("",  uWS::OpCode::PING);
                            pusherWs->send("",  uWS::OpCode::PONG);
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
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(PusherGatewayServer*));
                    PusherGatewayServer* outerTarget  = (PusherGatewayServer* )us_timer_ext(delayTimer);
                    outerTarget = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(PusherGatewayServer*));
                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        PusherGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(PusherGatewayServer*));
                        auto clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                        if (wsgDebug) {
                            std::cout << "update pusher gateway system clock time " << clockTime << std::endl;
                        }
                        wsg::gateway::gatewayPusherSecondClockTime =  clockTime;
                    },
                    500, 1*1000);  //1s更新一次。
                }

                // wss协议，ssl连接
                void runWssApp() {
                    startPingPongForPusherTimer<true, WsgPusherSocketData>();
                    startUpdateClockTimeTimer<true, WsgPusherSocketData>();
                    auto app = uWS::SSLApp({
                        .key_file_name = globalConfig->getPusherGatewayKeyFileName().c_str(),
                        .cert_file_name = globalConfig->getPusherGatewayCertFileName().c_str(),
                        .passphrase = globalConfig->getPusherGatewayPassphrase().c_str()
                    });
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticPusherConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConn<true, WsgPusherSocketData>(res, req);
                    });
                    app.post("/sendMsg", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleRestfulSendMsg<true, WsgPusherSocketData>(res, req);
                    }).ws<WsgPusherSocketData>("/pusher", {
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxBackpressure = 1024 * 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<true>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<true,WsgPusherSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<true,WsgPusherSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<true,WsgPusherSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<true,WsgPusherSocketData>(ws, message);
                        },
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<true,WsgPusherSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getPusherGatewayPort(), [this](auto *listen_socket) {
                        loop = uWS::Loop::get();
                         if (listen_socket) {
                            std::cout << "pusher gateway server Start Success" << std::endl;
                         } else {
                             std::cout << "pusher gateway server Start Failed" << std::endl;
                         }
                    }).run();
                }

                //ws协议，非ssl连接
                void runWsApp() {
                    startPingPongForPusherTimer<false, WsgPusherSocketData>();
                    startUpdateClockTimeTimer<false, WsgPusherSocketData>();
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
                    app.get("/diagnosticPusherConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConn<false, WsgPusherSocketData>(res, req);
                    });
                    app.post("/sendMsg", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleRestfulSendMsg<false, WsgPusherSocketData>(res, req);
                    }).ws<WsgPusherSocketData>("/pusher", {
                        /* Settings */
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxBackpressure = 1024 * 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<false>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<false,WsgPusherSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<false,WsgPusherSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<false, WsgPusherSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<false, WsgPusherSocketData>(ws, message);
                        },
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<false, WsgPusherSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getPusherGatewayPort(), [this](auto *listen_socket) {
                         loop = uWS::Loop::get();
                         if (listen_socket) {
                            std::cout << "pusher gateway server Start Success" << std::endl;
                         } else {
                             std::cout << "pusher gateway server Start Failed" << std::endl;
                         }
                    }).run();
                }
         public:
             void runApp() {
                 wsg::gateway::gatewayPusherSecondClockTime =  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                 pusherFinderService = std::make_shared<wsg::gateway::PusherFinderService>();
                 std::cout << "pusher gateway server use protocol "
                     << globalConfig->getPusherGatewayProtocol()
                     << " at port " << globalConfig->getPusherGatewayPort() << std::endl;

                 if (globalConfig->getPusherGatewayProtocol() == "wss") {
                     runWssProtocol = true;
                     std::cout << "you can connect by path: wss://127.0.0.1:"
                            << globalConfig->getPusherGatewayPort() << "/pusher" << std::endl;
                     std::cout << "you can query pusher conn info by url" << std::endl;
                     std::cout << "https://127.0.0.1:"
                     <<  globalConfig->getPusherGatewayPort()
                     << "/diagnosticPusherConn.htm" << std::endl;
                     runWssApp();
                 } else {
                     runWssProtocol = false;
                     std::cout << "you can connect by path: ws://127.0.0.1:"
                           << globalConfig->getPusherGatewayPort() << "/pusher" << std::endl;
                     std::cout << "you can query pusher conn info by url" << std::endl;
                     std::cout << "http://127.0.0.1:"
                     <<  globalConfig->getPusherGatewayPort()
                     << "/diagnosticPusherConn.htm" << std::endl;
                     runWsApp();
                 }
             }
         private:
             bool runWssProtocol = false;
             uWS::Loop *loop = nullptr;
             std::shared_ptr<wsg::gateway::PusherFinderService> pusherFinderService;

            };
    }

}


#endif