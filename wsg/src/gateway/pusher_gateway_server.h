
#ifndef pusher_gateway_server_h
#define pusher_gateway_server_h


#include "gateway_common.h"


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
            std::shared_ptr<std::deque<WsgMessage>> messageQueue = nullptr;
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

                        if (pusherIpWhitelist.hasWhiteList()) {
                            auto ip = getRemoteIp(res, req);
                            if (!pusherIpWhitelist.inWhiteList(ip)) {
                                failedUpgrade(res, "400 Bad Request ip not in whitelist");
                                return;
                            }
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

                std::shared_ptr<std::deque<WsgMessage>> queueStringViewMessage(WsgPusherSocketData* perSocketData,
                    const std::string_view& message,
                    const uWS::OpCode& opCode) {
                    std::shared_ptr<std::deque<WsgMessage>> messageQueue = perSocketData->messageQueue;
                    auto msg = std::make_shared<std::string>(message);
                    wsg::gateway::WsgMessage wsgMessage = {msg, opCode};
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgMessage>>();
                        perSocketData->messageQueue = messageQueue;
                    }
                    messageQueue->push_back(wsgMessage);
                    return messageQueue;
                }

                template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {

                    if(opCode == uWS::OpCode::TEXT) {
                        if (message == "cmdQueryConnInfo") { //help for debug
                            WsgPusherSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            const std::string& connId = perSocketData->connId;
                            auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId(), pusherGatewayPort);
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
                    std::shared_ptr<std::deque<WsgMessage>> messages = perSocketData->messageQueue;
                    if (messages == nullptr) {
                        return;
                    }
                    if (wsgDebug) {
                        std::cout << "queue size " << messages->size() << " connId " << perSocketData->connId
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
                        std::cout << "pusher queue size drain " << messages->size() << std::endl;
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
                            res->end("{\"success\":false,\"code\":-1,\"msg\":\"please pass content-type with application/json\"}");
                            return;
                        }
                        if (pusherIpWhitelist.hasWhiteList()) {
                            auto ip = getRemoteIp(res, req);
                            if (!pusherIpWhitelist.inWhiteList(ip)) {
                                failedUpgrade(res, "400 Bad Request ip not in whitelist");
                                return;
                            }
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

              template <bool SSL, typename UserData> void handleQueryAllConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    auto serverIt = pusherFinderService->pusherConnIdWsMap.begin();
                    nlohmann::ordered_json array;
                    size_t maxCount = 32;
                    for (; serverIt != pusherFinderService->pusherConnIdWsMap.end(); ++serverIt) {
                        if (maxCount <= 0) {
                            nlohmann::ordered_json json;
                            json["tip"] = "over max query count. max query count is 32";
                            array.push_back(json);
                            break;
                        }
                        --maxCount;
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData> *wsConn = nullptr;
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData>*)serverIt->second;
                        wsg::gateway::WsgPusherSocketData* wsgData = (wsg::gateway::WsgPusherSocketData*)wsConn->getUserData();
                        {
                            nlohmann::ordered_json json;
                            json["connId"] = wsgData->connId;
                            json["connIdHash"] = stringHash(wsgData->connId);
                            json["role"] = role_to_string(wsgData->role);
                            json["appId"] = (wsgData->appId);
                            json["inMessageCount"] = wsgData->inMessageCount;
                            json["outMessageCount"] = wsgData->outMessageCount;
                            json["connectionDurationSec"] =  ((gatewayPusherSecondClockTime - wsgData->connectTime)/1000);
                            json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                            json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                            json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                            json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                            if (wsgData->messageQueue) {
                                json["messageQueueSize"] = wsgData->messageQueue->size();
                            } else {
                                json["messageQueueSize"] = 0;
                            }
                            json["totalConn"] = pusherFinderService->pusherConnIdWsMap.size();
                            json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                            json["connIp"] = wsConn->getRemoteAddressAsText();
                            json["bufferedAmount"] = wsConn->getBufferedAmount();
                            array.push_back(json);
                        }
                    }
                    if (pusherFinderService->pusherConnIdWsMap.empty()) {
                        nlohmann::ordered_json json;
                        json["msg"] = "none pusher connect";
                        array.push_back(json);
                    }
                    std::string response = array.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

               template <bool SSL, typename UserData> void handleQueryOneConnJson(const std::string& connId, uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData> *wsConn = nullptr;
                    auto serverIt = pusherFinderService->pusherConnIdWsMap.find(connId);

                    if (serverIt != pusherFinderService->pusherConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgPusherSocketData>*)serverIt->second;
                    }

                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"conn not found\"}");
                        return;
                    }
                    wsg::gateway::WsgPusherSocketData* wsgData = (wsg::gateway::WsgPusherSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = (wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((gatewayPusherSecondClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = pusherFinderService->pusherConnIdWsMap.size();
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
                    auto& html = wsg::html::pusherQueryConnPageHtml();
                    res->end({html.data(), html.size()});
                }
                /**
                * @brief  bus pusher 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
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
                        if (wsgSystemClockDebug) {
                            std::cout << "pusher gateway update system clock time " << clockTime << std::endl;
                        }
                        wsg::gateway::gatewayPusherSecondClockTime =  clockTime;
                    },
                    1000, 1*1000);  //1s更新一次。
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
                    app.get("/diagnosticPusherConn.json", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConnJson<true, WsgPusherSocketData>(res, req);
                    });
                    app.get("/diagnosticPusherConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<true, WsgPusherSocketData>(res, req);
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
                    app.get("/diagnosticPusherConn.json", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConnJson<false, WsgPusherSocketData>(res, req);
                    });
                    app.get("/diagnosticPusherConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<false, WsgPusherSocketData>(res, req);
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
                 pusherGatewayPort = std::to_string(globalConfig->getPusherGatewayPort());
                 if (!globalConfig->getPusherGatewayIpWhitelist().empty()) {
                     auto&  patterns = globalConfig->getPusherGatewayIpWhitelist();
                     for (auto pattern : patterns) {
                         pusherIpWhitelist.addPattern(pattern);
                     }
                     pusherIpWhitelist.addPattern("127.0.0.*");
                 }
                 if (!globalConfig->getDiagnosticToolIpWhitelist().empty()) {
                     auto&  patterns = globalConfig->getDiagnosticToolIpWhitelist();
                     for (auto pattern : patterns) {
                         diagnosticToolIpWhitelist.addPattern(pattern);
                     }
                     diagnosticToolIpWhitelist.addPattern("127.0.0.*");
                 }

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
             std::string pusherGatewayPort;
             bool runWssProtocol = false;
             uWS::Loop *loop = nullptr;
             std::shared_ptr<wsg::gateway::PusherFinderService> pusherFinderService;
             std::hash<std::string> stringHash;
             IpMatcherPcre2 pusherIpWhitelist;
             IpMatcherPcre2 diagnosticToolIpWhitelist;

            };
    }

}


#endif