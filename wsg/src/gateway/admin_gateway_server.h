

#ifndef admin_gateway_server_h
#define admin_gateway_server_h

#include "gateway_common.h"
#include "FastSwapQueue.h"


using namespace wsg::gateway;

namespace wsg {
     namespace gateway {

        //second clock time
        int64_t gatewayAdminSecondClockTime; //will update by admin gateway every second.

         /**
         * custom socket data on per socket
         */
        struct WsgAdminSocketData {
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
            bool  needFlushMessageQueue = false;
        };


        struct AdminFinderService {
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;    
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;
        
        
        }; 


        class AdminGatewayServer {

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
                    if (role == "admin" || role == "server") {
                        auto adminAppId = to_string(req->getQuery("adminAppId"));
                        auto adminAppSecret = to_string(req->getQuery("adminAppSecret"));
                        if (adminAppId.empty() || adminAppSecret.empty()) {
                            failedUpgrade(res, "400 Bad Request missing adminAppId or adminAppSecret for server role");
                            return;
                        }

                        if (adminIpWhitelist.hasWhiteList()) {
                            auto ip = getRemoteIp(res, req);
                            if (!adminIpWhitelist.inWhiteList(ip)) {
                                failedUpgrade(res, "400 Bad Request ip not in whitelist");
                                return;
                            }
                        }

                        auto it = configFinder->appIdAdminsMap.find(adminAppId);
                        if (it == configFinder->appIdAdminsMap.end()) {
                            failedUpgrade(res, "400 Bad Request not exist adminAppId for admin role");
                            return;
                        }
                        bool authSuccess = false;
                        if (it->second.getAdminAppId() == adminAppId && it->second.getAdminAppSecret() == adminAppSecret) {
                            authSuccess = true;
                        }
                        if (!authSuccess) {
                            failedUpgrade(res, "400 Bad Request adminAppId or adminAppSecret check failed for admin role");
                            return;
                        }

                        auto connId = wsg::util::UUIDUtil::genUUID();
                        configFinder->connIdServersMap[connId] = it->second;
                        res->template upgrade<WsgAdminSocketData>({
                            .role = wsg::gateway::Role_Admin,
                            .proto_version = 0,
                            .appId = adminAppId,
                            .connId = connId,
                        },  req->getHeader("sec-websocket-key"),
                            req->getHeader("sec-websocket-protocol"),
                            req->getHeader("sec-websocket-extensions"),
                            context
                        );
                    } else {
                        failedUpgrade(res, "400 Bad Request missing role query parameter, or not support connect role for admin gateway server");
                    }
                }


                template <bool SSL, typename UserData> void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgAdminSocketData* perSocketData = ws->getUserData();
                    perSocketData->connectTime = wsg::gateway::gatewayAdminSecondClockTime;
                    const std::string& connId = perSocketData->connId;
                    if (perSocketData->role == wsg::gateway::Role_Admin) { //online server
                        if (wsgDebug) {
                            std::cout << "admin server connect open " << connId << std::endl;
                        }
                        ws->setSendBufferNoNeedShinkToFit();
                        adminFinderService->serverConnIdWsMap[connId] = ws;
                        auto it = configFinder->connIdServersMap.find(connId);
                        if (it == configFinder->connIdServersMap.end()) {
                            ws->end(1000, "find none config server");
                            return;
                        }
                        auto handleClientAppIds = it->second.getHandleClientAppIds();
                        for(auto clientAppId : handleClientAppIds) {
                        auto findServerIt = adminFinderService->appIdHandleServersMap.find(clientAppId);
                        if (findServerIt == adminFinderService->appIdHandleServersMap.end()) {
                                std::shared_ptr<std::vector<std::string>> handleServerConns = std::make_shared<std::vector<std::string>>();
                                handleServerConns->emplace_back(connId);
                                adminFinderService->appIdHandleServersMap[clientAppId] = handleServerConns;
                            } else {
                                auto handleServerConns = findServerIt->second;
                                handleServerConns->emplace_back(connId);
                            }
                        }
                    } else {
                        if (wsgDebug) {
                            std::cout << "admin gateway connect open unkown role " << connId << std::endl;
                        }
                    }

                }

                template <bool SSL, typename UserData> void sendMessageByQueue(uWS::WebSocket<SSL, true, UserData> *adminWs,
                    const std::shared_ptr<std::string>& message,
                    const uWS::OpCode& opCode) {
                    WsgAdminSocketData*  adminPerSocketData = adminWs->getUserData();
                    std::shared_ptr<std::deque<WsgMessage>> messageQueue = adminPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列
                    if (messageQueue != nullptr && !messageQueue->empty()) {  //in backpressure
                        wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                        messageQueue->emplace_back(wsgMessage);
                        return;
                    }
                    //队列为空，直接发送
                    auto status = adminWs->send(*message, opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        ++adminPerSocketData->outMessageCount;
                        return;
                    }

                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgMessage>>();
                        adminPerSocketData->messageQueue = messageQueue;
                    }
                    wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                    messageQueue->emplace_back(wsgMessage);
                }

                template <bool SSL, typename UserData> void enterMessageQueue(uWS::WebSocket<SSL, true, UserData> *adminWs,
                    const std::shared_ptr<std::string>& message,
                    const uWS::OpCode& opCode) {
                    WsgAdminSocketData*  adminPerSocketData = adminWs->getUserData();
                    std::shared_ptr<std::deque<WsgMessage>> messageQueue = adminPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列
                    if (messageQueue != nullptr && !messageQueue->empty()) {  //in backpressure
                        wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                        messageQueue->emplace_back(wsgMessage);
                        return;
                    }
                    adminPerSocketData->needFlushMessageQueue = true;
                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgMessage>>();
                        adminPerSocketData->messageQueue = messageQueue;
                    }
                    wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                    messageQueue->emplace_back(wsgMessage);
                }

                template <bool SSL, typename UserData> void sendStringViewMessageByQueue(uWS::WebSocket<SSL, true, UserData> *adminWs,
                    const std::string_view& stringViewMessage,
                    const uWS::OpCode& opCode) {
                    WsgAdminSocketData*  adminPerSocketData = adminWs->getUserData();
                    std::shared_ptr<std::deque<WsgMessage>> messageQueue = adminPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列
                    if (messageQueue != nullptr && !messageQueue->empty()) { //in backpressure
                        auto message= std::make_shared<std::string>(stringViewMessage);
                        wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                        messageQueue->push_back(wsgMessage);
                        return;
                    }
                    //队列为空，直接发送
                    auto status = adminWs->send(stringViewMessage, opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        ++adminPerSocketData->outMessageCount;
                        return;
                    }

                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgMessage>>();
                        adminPerSocketData->messageQueue = messageQueue;
                    }
                    auto message= std::make_shared<std::string>(stringViewMessage);
                    wsg::gateway::WsgMessage wsgMessage = {message, opCode};
                    messageQueue->push_back(wsgMessage);
                }


                template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {

                    if(opCode == uWS::OpCode::TEXT) {
                        if (message == "cmdQueryConnInfo") { //help for debug
                            WsgAdminSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            const std::string& connId = perSocketData->connId;
                            auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId(), adminGatewayPort);
                            sendMessageByQueue(ws, packMessage, uWS::OpCode::TEXT); //频率很小，文本发送。
                            return true;
                        } else if (message == "PING") { //help for debug
                            WsgAdminSocketData* perSocketData = ws->getUserData();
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
                    WsgAdminSocketData* perSocketData = ws->getUserData();

                    //统计发送速度
                    if (perSocketData->inMessageCountClockTime != wsg::gateway::gatewayAdminSecondClockTime) {
                        perSocketData->inMessageCountPerSeconds = 0;
                        perSocketData->inMessageCountClockTime = wsg::gateway::gatewayAdminSecondClockTime;
                    }
                    ++perSocketData->inMessageCountPerSeconds;

                    //看一下是否内置命令
                    if (handleHelpCmd(ws, message, opCode)) {
                        return;
                    }
                    ++perSocketData->inMessageCount;
                    if (perSocketData->role == wsg::gateway::Role_Admin) {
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
                    WsgAdminSocketData* perSocketData = ws->getUserData();
                    perSocketData->receivePingTime = wsg::gateway::gatewayAdminSecondClockTime;
                }


                template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgAdminSocketData* perSocketData = ws->getUserData();
                    perSocketData->needFlushMessageQueue = false;
                    std::shared_ptr<std::deque<WsgMessage>> messages = perSocketData->messageQueue;
                    if (messages == nullptr || messages->empty()) {
                        return;
                    }
                    if (wsgDebug) {
                        std::cout << "admin server gateway queue size " << messages->size() << " connId " << perSocketData->connId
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
                        size_t messageBytesSize = 0;
                        for (int i=0; i<batchSize; i++) {
                            auto& sourceMessage = messages->at(i);
                            messageBytesSize += sourceMessage.msg->size();
                            uWS::uWSMessage uMessage{*sourceMessage.msg, sourceMessage.opCode};
                            batchMessages.push_back(uMessage);
                        }
                        auto sendStatus = ws->sendBatch(batchMessages);
                        perSocketData->outMessageCount += batchSize;
                        batchMessages.clear();
                        for (int i=0; i<batchSize; i++) {
                            messages->pop_front();
                        }
                        if (sendStatus == uWS::WebSocket<SSL, true, UserData>::SendStatus::BACKPRESSURE) {
                            break;
                        }
                    }

                    if (wsgDebug) {
                        std::cout << "admin queue size drain " << messages->size() << std::endl;
                    }
                    if (messages->empty()) {
                        perSocketData->messageQueue = nullptr;
                    }
                }

                template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
                    WsgAdminSocketData* perSocketData = ws->getUserData();  //send close event. for client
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
                    
                    if (perSocketData->role == wsg::gateway::Role_Admin) {
                        adminFinderService->serverConnIdWsMap.erase(connId);
                        adminFinderService->serverLoadsMap.erase(connId);
                        auto it = configFinder->connIdServersMap.find(connId);
                        if (it == configFinder->connIdServersMap.end()) {
                            return;
                        }
                        auto handleClientAppIds = it->second.getHandleClientAppIds();
                        for(auto clientAppId : handleClientAppIds) {
                            auto findServerIt = adminFinderService->appIdHandleServersMap.find(clientAppId);
                            if (findServerIt != adminFinderService->appIdHandleServersMap.end()) {
                                auto handleServerConns = findServerIt->second;
                                auto eraseIt = std::find(handleServerConns->begin(), handleServerConns->end(), connId);
                                if (eraseIt != handleServerConns->end()) {
                                    handleServerConns->erase(eraseIt);
                                }
                                adminFinderService->appIdHandleServersMap[clientAppId] = handleServerConns;
                            }
                        }
                        configFinder->connIdServersMap.erase(connId);
                    } else {
                       if (wsgDebug) {
                            std::cout << "admin gateway server unknown role handleClose" << connId << std::endl;
                        }
                    }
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

                 template <bool SSL, typename UserData> void handleQueryAllConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    auto serverIt = adminFinderService->serverConnIdWsMap.begin();
                    nlohmann::ordered_json array;
                    size_t maxCount = 32;
                    for (; serverIt != adminFinderService->serverConnIdWsMap.end(); ++serverIt) {
                        if (maxCount <= 0) {
                            nlohmann::ordered_json json;
                            json["tip"] = "over max query count. max query count is 32";
                            array.push_back(json);
                            break;
                        }
                        --maxCount;
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData> *wsConn = nullptr;
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData>*)serverIt->second;
                        wsg::gateway::WsgAdminSocketData* wsgData = (wsg::gateway::WsgAdminSocketData*)wsConn->getUserData();
                        {
                            nlohmann::ordered_json json;
                            json["connId"] = wsgData->connId;
                            json["connIdHash"] = stringHash(wsgData->connId);
                            json["role"] = role_to_string(wsgData->role);
                            json["appId"] = (wsgData->appId);
                            json["inMessageCount"] = wsgData->inMessageCount;
                            json["outMessageCount"] = wsgData->outMessageCount;
                            json["connectionDurationSec"] =  ((gatewayAdminSecondClockTime - wsgData->connectTime)/1000);
                            json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                            json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                            json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                            json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                            if (wsgData->messageQueue) {
                                json["messageQueueSize"] = wsgData->messageQueue->size();
                            } else {
                                json["messageQueueSize"] = 0;
                            }
                            json["totalConn"] = adminFinderService->serverConnIdWsMap.size();
                            json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                            json["connIp"] = wsConn->getRemoteAddressAsText();
                            json["bufferedAmount"] = wsConn->getBufferedAmount();
                            array.push_back(json);
                        }
                    }
                    if (adminFinderService->serverConnIdWsMap.empty()) {
                        nlohmann::ordered_json json;
                        json["msg"] = "none admin connect";
                        array.push_back(json);
                    }
                    std::string response = array.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

                template <bool SSL, typename UserData> void handleQueryDispatchConnJson(const std::string& appId, const std::string& connId, uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData> *wsConn = nullptr;
                     wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData>*) findHandleAdmin< SSL, UserData>(appId, stringHash(appId));
                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"msg\":\"none admin conn found, may be appId not right\"}");
                        return;
                    }
                    wsg::gateway::WsgAdminSocketData* wsgData = (wsg::gateway::WsgAdminSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = (wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((gatewayAdminSecondClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = adminFinderService->serverConnIdWsMap.size();
                    json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                    json["connIp"] = wsConn->getRemoteAddressAsText();
                    json["bufferedAmount"] = wsConn->getBufferedAmount();
                    std::string response = json.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

                template <bool SSL, typename UserData> void handleQueryOneConnJson(const std::string& connId, uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData> *wsConn = nullptr;
                    auto serverIt = adminFinderService->serverConnIdWsMap.find(connId);

                    if (serverIt != adminFinderService->serverConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData>*)serverIt->second;
                    }

                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"conn not found\"}");
                        return;
                    }
                    wsg::gateway::WsgAdminSocketData* wsgData = (wsg::gateway::WsgAdminSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = (wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((gatewayAdminSecondClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = adminFinderService->serverConnIdWsMap.size();
                    json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                    json["connIp"] = wsConn->getRemoteAddressAsText();
                    json["bufferedAmount"] = wsConn->getBufferedAmount();
                    std::string response = json.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

                template <bool SSL, typename UserData> void handleQueryConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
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
                    } else if ("queryDispatchAdmin" == type) {
                        handleQueryDispatchConnJson<SSL, UserData>(appId, connId, res, req);
                    }
                    handleQueryOneConnJson<SSL, UserData>(connId, res, req);
                }


               
                template <bool SSL, typename UserData> void handleQueryConnHtml(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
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
                    auto& html = wsg::html::adminQueryConnPageHtml();
                    res->end({html.data(), html.size()});
                }

                /**
                * @brief  admin连接，数据大时，pong响应不及时。 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void startPingPongForAdminTimer() {
                    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(AdminGatewayServer*));
                    AdminGatewayServer* outerTarget  = (AdminGatewayServer* )us_timer_ext(delayTimer);
                    outerTarget = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(AdminGatewayServer*));

                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        AdminGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(AdminGatewayServer*));
                        auto&  serverConnIdWsMap = target->adminFinderService->serverConnIdWsMap;
                        if (wsgDebug) {
                            if (!serverConnIdWsMap.empty()) {
                                std::cout << "ping keep alive for admin connection " << serverConnIdWsMap.size() << std::endl;
                            }
                        }
                        for (auto it = serverConnIdWsMap.begin(); it != serverConnIdWsMap.end(); ++it) {
                            uWS::WebSocket<SSL, true, UserData>* adminWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                            adminWs->send("",  uWS::OpCode::PING);
                            adminWs->send("",  uWS::OpCode::PONG);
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
                     struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(AdminGatewayServer*));
                    AdminGatewayServer* outerTarget  = (AdminGatewayServer* )us_timer_ext(delayTimer);
                    outerTarget = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(AdminGatewayServer*));

                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        AdminGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(AdminGatewayServer*));
                        auto clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                        if (wsgSystemClockDebug) {
                            std::cout << "admin gateway update system clock time " << clockTime << std::endl;
                        }
                        wsg::gateway::gatewayAdminSecondClockTime =  clockTime;
                    },
                    1000, 1*1000);  //1s更新一次。
                }

                // wss协议，ssl连接
                void runWssApp() {
                    startPingPongForAdminTimer<true, WsgAdminSocketData>();
                    startUpdateClockTimeTimer<true,  WsgAdminSocketData>();
                    auto app = uWS::SSLApp({
                        .key_file_name = globalConfig->getAdminGatewayKeyFileName().c_str(),
                        .cert_file_name = globalConfig->getAdminGatewayCertFileName().c_str(),
                        .passphrase = globalConfig->getAdminGatewayPassphrase().c_str()
                    });
#ifndef _WIN32
                    //admin 连接数量不会太多，主要追求吞吐量，大buffer适合高频率消息。
                    app.preOpen([](struct us_socket_context_t *context, LIBUS_SOCKET_DESCRIPTOR fd) -> LIBUS_SOCKET_DESCRIPTOR {
                        int send_buf_size = 1024*1024;
                        int recv_buf_size = 1024*1024;
                        if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_buf_size, sizeof(send_buf_size)) == -1) {
                            std::cout << fd << "admin gateway send_buf_size error " << send_buf_size << std::endl;
                        }
                        // 设置接收缓冲区
                        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recv_buf_size, sizeof(recv_buf_size)) == -1) {
                            std::cout << fd << "admin gateway receive_buf_size error " << send_buf_size << std::endl;
                        }
                        return fd;
                    });
#endif
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticAdminConn.json", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                       handleQueryConnJson<true, WsgAdminSocketData>(res, req);
                    });
                    app.get("/diagnosticAdminConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<true, WsgAdminSocketData>(res, req);
                    });
                    app.ws<WsgAdminSocketData>("/admin", {
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxPayloadLength = 32 * 1024,
                        .maxBackpressure = 4*1024 * 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<true>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<true,WsgAdminSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<true,WsgAdminSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<true,WsgAdminSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<true,WsgAdminSocketData>(ws, message);
                        },
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<true,WsgAdminSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getAdminGatewayPort(), [this](auto *listen_socket) {
                        loop = uWS::Loop::get();
                        initFastSwapQueueConsumeFunc();
                        if (listen_socket) {
                           std::cout << "admin gateway server Start Success" << std::endl;
                        } else {
                            std::cout << "admin gateway server Start Failed" << std::endl;
                        }
                    }).run();
                }

                //ws协议，非ssl连接
                void runWsApp() {
                    startPingPongForAdminTimer<false, WsgAdminSocketData>();
                    startUpdateClockTimeTimer<false,  WsgAdminSocketData>();
                    auto app = uWS::App({
                        /* There are example certificates in uWebSockets.js repo */
                        .key_file_name = "",
                        .cert_file_name = "",
                        .passphrase = ""
                    });

#ifndef _WIN32
                    //admin 连接数量不会太多，主要追求吞吐量，大buffer适合高频率消息。
                    app.preOpen([](struct us_socket_context_t *context, LIBUS_SOCKET_DESCRIPTOR fd) -> LIBUS_SOCKET_DESCRIPTOR {
                        int send_buf_size = 1024*1024;
                        int recv_buf_size = 1024*1024;
                        if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_buf_size, sizeof(send_buf_size)) == -1) {
                            std::cout << fd << "admin gateway send_buf_size error " << send_buf_size << std::endl;
                        }
                        // 设置接收缓冲区
                        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recv_buf_size, sizeof(recv_buf_size)) == -1) {
                            std::cout << fd << "admin gateway receive_buf_size error " << send_buf_size << std::endl;
                        }
                        return fd;
                    });
#endif
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticAdminConn.json", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConnJson<false, WsgAdminSocketData>(res, req);
                    });
                    app.get("/diagnosticAdminConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<false, WsgAdminSocketData>(res, req);
                    });
                    app.ws<WsgAdminSocketData>("/admin", {
                        /* Settings */
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxPayloadLength = 32 * 1024,
                        .maxBackpressure = 4*1024* 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<false>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<false,WsgAdminSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<false,WsgAdminSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<false, WsgAdminSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<false, WsgAdminSocketData>(ws, message);
                        },
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<false, WsgAdminSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getAdminGatewayPort(), [this](auto *listen_socket) {
                        loop = uWS::Loop::get();
                        initFastSwapQueueConsumeFunc();
                        if (listen_socket) {
                           std::cout << "admin gateway server Start Success" << std::endl;
                        } else {
                            std::cout << "admin gateway server Start Failed"<< std::endl;
                        }
                    }).run();
                }
            public:
                 void runApp() {
                     wsg::gateway::gatewayAdminSecondClockTime =  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                     adminFinderService = std::make_shared<wsg::gateway::AdminFinderService>();
                     adminGatewayPort = std::to_string(globalConfig->getAdminGatewayPort());
                     if (!globalConfig->getAdminGatewayIpWhitelist().empty()) {
                         auto&  patterns = globalConfig->getAdminGatewayIpWhitelist();
                         for (auto pattern : patterns) {
                             adminIpWhitelist.addPattern(pattern);
                         }
                         adminIpWhitelist.addPattern("127.0.0.*");
                     }
                     if (!globalConfig->getDiagnosticToolIpWhitelist().empty()) {
                         auto&  patterns = globalConfig->getDiagnosticToolIpWhitelist();
                         for (auto pattern : patterns) {
                             diagnosticToolIpWhitelist.addPattern(pattern);
                         }
                         diagnosticToolIpWhitelist.addPattern("127.0.0.*");
                     }

                    std::cout << "admin gateway server use protocol "
                        << globalConfig->getAdminGatewayProtocol()
                        << " at port " << globalConfig->getAdminGatewayPort() << std::endl;
                    if (globalConfig->getAdminGatewayProtocol() == "wss") {
                        runWssProtocol = true;
                        std::cout << "you can connect by path: wss://127.0.0.1:"
                            << globalConfig->getAdminGatewayPort() << "/admin" << std::endl;
                        std::cout << "you can query admin conn info by url" << std::endl;
                        std::cout << "https://127.0.0.1:" 
                        <<  globalConfig->getAdminGatewayPort()
                        << "/diagnosticAdminConn.htm" << std::endl;
                        runWssApp();
                    } else {
                        runWssProtocol = false;
                        std::cout << "you can connect by path: ws://127.0.0.1:"
                            << globalConfig->getAdminGatewayPort() << "/admin" << std::endl;
                        std::cout << "you can query admin conn info by url" << std::endl;
                        std::cout << "http://127.0.0.1:" 
                        <<  globalConfig->getAdminGatewayPort()
                        << "/diagnosticAdminConn.htm" << std::endl;
                        runWsApp();
                    }
                }
            private:
                template <bool SSL, typename UserData> void* findHandleAdmin(const std::string& appId, size_t connIdHash) {
                    auto findServerIt = adminFinderService->appIdHandleServersMap.find(appId);
                    if (findServerIt == adminFinderService->appIdHandleServersMap.end()) {
                        return nullptr;
                    }
                    auto& handleServerConnIds = findServerIt->second;
                    if (handleServerConnIds->empty()) {
                        return nullptr;
                    }
                    //暂时按取模来处理。
                    size_t index = connIdHash % handleServerConnIds->size();
                    const std::string& adminConnId = handleServerConnIds->at(index);
                    const auto it = adminFinderService->serverConnIdWsMap.find(adminConnId);
                    if (it == adminFinderService->serverConnIdWsMap.end()) {
                        return nullptr;
                    }
                    auto* adminWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                    return adminWs;
               }
               template <bool SSL, typename UserData> void handlePostMessage(const std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                    auto* adminWs = (uWS::WebSocket<SSL, true, UserData> *)findHandleAdmin< SSL, UserData>(*(forwardToAdminMessage->appId), forwardToAdminMessage->connIdHash);
                    if (adminWs == nullptr) {
                        return;
                    }
                    sendMessageByQueue(adminWs, forwardToAdminMessage->message, uWS::OpCode::BINARY);
               }
            private:
                void initFastSwapQueueConsumeFunc() {
                    if (runWssProtocol) {
                        if (loop) {
                            fastSwapQueue.setConsumeTasksFunc([this] {
                                loop->defer([this] {
                                   fastSwapQueue.consumeTasks();
                                    flushFastSwapMessage<true, WsgAdminSocketData>();
                                });
                            });
                        }
                    } else {
                        if (loop) {
                            fastSwapQueue.setConsumeTasksFunc([this] {
                                loop->defer([this] {
                                    fastSwapQueue.consumeTasks();
                                    flushFastSwapMessage<false, WsgAdminSocketData>();
                                });
                            });
                        }
                    }
                }

               template <bool SSL, typename UserData> void flushFastSwapMessage() {
                    auto&  serverConnIdWsMap = adminFinderService->serverConnIdWsMap;
                    for (auto it = serverConnIdWsMap.begin(); it != serverConnIdWsMap.end(); ++it) {
                        uWS::WebSocket<SSL, true, UserData>* adminWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                        WsgAdminSocketData*  adminPerSocketData = adminWs->getUserData();
                        if ( adminPerSocketData->needFlushMessageQueue) {
                            adminPerSocketData->needFlushMessageQueue = false;
                            handleDrain(adminWs);
                        }
                    }
                }
                template <bool SSL, typename UserData> void handleFastSwapMessage(const std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                    auto* adminWs = (uWS::WebSocket<SSL, true, UserData> *)findHandleAdmin< SSL, UserData>(*(forwardToAdminMessage->appId), forwardToAdminMessage->connIdHash);
                    if (adminWs == nullptr) {
                        return;
                    }
                    enterMessageQueue(adminWs, forwardToAdminMessage->message, uWS::OpCode::BINARY);
                }
            public:
               void postMessage(const std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                   if (runWssProtocol) {
                      if (loop) {
                          fastSwapQueue.post([this, forwardToAdminMessage] {
                             handleFastSwapMessage<true, WsgAdminSocketData>(forwardToAdminMessage);
                          });
                      }
                   } else {
                      if (loop) {
                          fastSwapQueue.post([this, forwardToAdminMessage] {
                             handleFastSwapMessage<false, WsgAdminSocketData>(forwardToAdminMessage);
                          });
                      }
                   }
               }
            private:
               std::string adminGatewayPort;
               bool runWssProtocol = false;
               std::hash<std::string> stringHash;
               std::shared_ptr<wsg::gateway::AdminFinderService> adminFinderService;
               uWS::Loop *loop = nullptr;
               IpMatcherPcre2 adminIpWhitelist;
               IpMatcherPcre2 diagnosticToolIpWhitelist;
               FastSwapQueue fastSwapQueue = FastSwapQueue(false);
        };

  }
}

#endif