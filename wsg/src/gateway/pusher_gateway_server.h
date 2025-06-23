
#ifndef pusher_gateway_server_h
#define pusher_gateway_server_h


#include "gateway_common.h"

extern std::shared_ptr<wsg::gateway::PusherFinderService> pusherFinderService;


using namespace wsg::gateway;

namespace wsg {
    namespace client_gateway_server {

        template <bool SSL> void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
            res->writeStatus(msg);
            res->end(msg, true);
        }

        inline std::string to_string(const std::string_view& str) {
            return std::string(str.data(), str.size());
        }

        std::string formatDateTime(int64_t timeSinceEpo) {
            auto timePoint = std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>(std::chrono::milliseconds(timeSinceEpo + 28800000L));
            auto time =  std::chrono::system_clock::to_time_t(timePoint);
            std::tm tm = *std::localtime(&time);
            auto formatTime = std::put_time(&tm, "%Y-%m-%d %H:%M:%S %Z");
            std::stringstream ss;
            ss << formatTime;
            return ss.str();
        }


        /**
         * glic内存分配有缓存，程序释放了内存，但glibc缓存了，未归还给系统，
         * 定期trim一次，把缓存内存归还给系统。
         **/
        void wsgTrimHeapMemory() {
            #ifdef __GLIBC__
                malloc_trim(0)
            #endif
        }



        inline void* findClientWs(const std::string& connId) {
            auto clientWsIt = pusherFinderService->clientConnIdWsMap.find(connId);
            if (clientWsIt != pusherFinderService->clientConnIdWsMap.end()) {
                return clientWsIt->second;
            }
            return nullptr;
        }

        /**
         * 仅清理通过appId和appToken连接的,  这种方式连接6分钟内要发送认证消息
         * 通过jwt认证的无需处理。
         */
        template <bool SSL> void cleanBadClientConn() {
            while (!pusherFinderService->checkBadClientConnsQueue.empty()) {
                auto& connId = pusherFinderService->checkBadClientConnsQueue.front();
                uWS::WebSocket<SSL, true, wsg::WsgSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::WsgSocketData> *)findClientWs(connId);

                //连接已断开
                if (clientWs == nullptr) {
                    pusherFinderService->checkBadClientConnsQueue.pop();
                    continue;;
                }

                //已经发过消息认证过,无需再检查处理
                WsgSocketData* perSocketData = clientWs->getUserData();
                if (!perSocketData->serverConnId.empty()) {
                    pusherFinderService->checkBadClientConnsQueue.pop();
                    continue;
                }

                //连接数量少时,清理超过6分钟无任何消息的连接
                if (pusherFinderService->clientConnIdWsMap.size() < globalConfig->getMaxConnNum()) {
                    if (perSocketData->connectTime <= 0) {
                        break;
                    }
                    int64_t stayTime = pusherFinderService->clockTime - perSocketData->connectTime;
                    if(stayTime >= 1000L*60*6) { //超过6分钟，无消息发送，自动关闭。
                    pusherFinderService->checkBadClientConnsQueue.pop();
                    clientWs->end(1000, "close by bad conn check");
                    continue;
                    }
                    break;
                }

                //连接数量多时，清理最先创建的无效的连接
                clientWs->end(1000, "close by bad conn check");
                pusherFinderService->checkBadClientConnsQueue.pop();
            }

            //队列数量多时，针对异常中间连接频繁创建断开，强制清理最先创建的无效的连接
            while (pusherFinderService->checkBadClientConnsQueue.size() > globalConfig->getMaxConnNum()) {
                auto& connId = pusherFinderService->checkBadClientConnsQueue.front();
                uWS::WebSocket<SSL, true, wsg::WsgSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::WsgSocketData> *)findClientWs(connId);

                //连接已断开
                if (clientWs == nullptr) {
                    pusherFinderService->checkBadClientConnsQueue.pop();
                    continue;;
                }

                WsgSocketData* perSocketData = clientWs->getUserData();
                if (!perSocketData->serverConnId.empty()) {
                    pusherFinderService->checkBadClientConnsQueue.pop();
                    continue;
                }

                clientWs->end(1000, "close by bad conn check");
                pusherFinderService->checkBadClientConnsQueue.pop();
            }
        }


        template <bool SSL> void handleUpgrade(uWS::HttpResponse<SSL> *res,
                                                uWS::HttpRequest* req,
                                                auto *context) {
            auto role = req->getQuery("role");
            if (role == "client") {
                auto jwtToken = to_string(req->getQuery("jwtToken"));
                auto appId = to_string(req->getQuery("appId"));
                auto appToken = to_string(req->getQuery("appToken"));
                if (appId.empty()) {
                    failedUpgrade(res, "400 Bad Request missing appId or appToken for client role");
                    return;
                }
                if (!jwtToken.empty()) {
                    auto it = configFinder->appIdClientsMap.find(appId);
                    if (it == configFinder->appIdClientsMap.end()) {
                        failedUpgrade(res, "400 Bad Request not exist appId or appToken for client role");
                        return;
                    }
                    bool authSuccess = false;
                    std::string connId;
                    if (it->second.getAppId() == appId
                        && !(it->second.getJwtSecret().empty())) {
                        auto decoded = jwt::decode(jwtToken);
                        auto playload = decoded.get_payload_json();
                        auto header = decoded.get_header_json();
                        auto algIt = header.find("alg");
                        if (algIt != header.end()) {
                            auto alg = algIt->second.to_str();
                            std::transform(alg.begin(), alg.end(), alg.begin(), ::toupper);
                            auto verifier = jwt::verify();
                            if ("HS256" == alg) { //current only support HS256
                                verifier = verifier.allow_algorithm(jwt::algorithm::hs256{
                                    it->second.getJwtSecret()});
                            }
                            for(auto it = playload.begin(); it != playload.end(); it++) {
                                if (it->first == "exp" || it->first == "iat") {
                                    continue;
                                }
                                if (it->first == "connId") {
                                    connId = it->second.to_str();
                                }
                                verifier = verifier.with_claim(it->first, jwt::claim(it->second));
                            }
                            std::error_code ec;
                            verifier.verify(decoded, ec);
                            if (!ec) {
                                authSuccess = true;
                            }
                        }
                    }
                    if (!authSuccess) {
                        failedUpgrade(res, "400 Bad Request jwt check failed for client role");
                        return;
                    }
                    if (connId.empty()) {
                        failedUpgrade(res, "400 Bad Request jwt connId missing for client role");
                        return;
                    }
                    uWS::WebSocket<SSL, true, wsg::WsgSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::WsgSocketData> *)findClientWs(connId);
                    if (clientWs != nullptr) {
                        clientWs->end(1000, "close same connId when upgrade");
                    }

                    //超过连接数量时，先清理无效连接
                    if (globalConfig->getMaxConnNum() < pusherFinderService->clientConnIdWsMap.size()) {
                        cleanBadClientConn<SSL>();
                    }

                    //限制client端最大连接数量
                    if (globalConfig->getMaxConnNum() < pusherFinderService->clientConnIdWsMap.size()) {
                        failedUpgrade(res, "conn over max conn num limit");
                        return;
                    }

                    res->template upgrade<WsgSocketData>({
                        .role = wsg::Role_Client,
                        .proto_version = 0,
                        .appId = appId,
                        .connId = connId
                    },  req->getHeader("sec-websocket-key"),
                        req->getHeader("sec-websocket-protocol"),
                        req->getHeader("sec-websocket-extensions"),
                        context
                    );
                    return;
                }
                if (appToken.empty()) {
                    failedUpgrade(res, "400 Bad Request missing appId or appToken for client role");
                    return;
                }
                auto it = configFinder->appIdClientsMap.find(appId);
                if (it == configFinder->appIdClientsMap.end()) {
                    failedUpgrade(res, "400 Bad Request not exist appId or appToken for client role");
                    return;
                }
                bool authSuccess = false;
                if (it->second.getAppId() == appId && it->second.getAppToken() == appToken) {
                    authSuccess = true;
                }
                if (!authSuccess) {
                    failedUpgrade(res, "400 Bad Request appId or appToken check failed for client role");
                    return;
                }

                //超过连接数量时，先清理无效连接
                if (globalConfig->getMaxConnNum() < pusherFinderService->clientConnIdWsMap.size()) {
                    cleanBadClientConn<SSL>();
                }

                //限制client端最大连接数量
                if (globalConfig->getMaxConnNum() < pusherFinderService->clientConnIdWsMap.size()) {
                    failedUpgrade(res, "conn over max conn num limit");
                    return;
                }

                auto connId = wsg::util::UUIDUtil::genUUID();
                pusherFinderService->checkBadClientConnsQueue.push(connId);
                res->template upgrade<WsgSocketData>({
                    .role = wsg::Role_Client,
                    .proto_version = 0,
                    .appId = appId,
                    .connId = connId,
                },  req->getHeader("sec-websocket-key"),
                    req->getHeader("sec-websocket-protocol"),
                    req->getHeader("sec-websocket-extensions"),
                    context
                );
            } else if (role == "admin" || role == "server") {
                auto adminAppId = to_string(req->getQuery("adminAppId"));
                auto adminAppToken = to_string(req->getQuery("adminAppToken"));
                if (adminAppId.empty() || adminAppToken.empty()) {
                    failedUpgrade(res, "400 Bad Request missing adminAppId or adminAppToken for server role");
                    return;
                }
                auto it = configFinder->appIdAdminsMap.find(adminAppId);
                if (it == configFinder->appIdAdminsMap.end()) {
                    failedUpgrade(res, "400 Bad Request not exist adminAppId for admin role");
                    return;
                }
                bool authSuccess = false;
                if (it->second.getAdminAppId() == adminAppId && it->second.getAdminAppToken() == adminAppToken) {
                    authSuccess = true;
                }
                if (!authSuccess) {
                    failedUpgrade(res, "400 Bad Request adminAppId or adminAppToken check failed for server role");
                    return;
                }

                auto connId = wsg::util::UUIDUtil::genUUID();
                configFinder->connIdServersMap[connId] = it->second;
                res->template upgrade<WsgSocketData>({
                    .role = wsg::Role_Admin,
                    .proto_version = 0,
                    .appId = adminAppId,
                    .connId = connId,
                },  req->getHeader("sec-websocket-key"),
                    req->getHeader("sec-websocket-protocol"),
                    req->getHeader("sec-websocket-extensions"),
                    context
                );
            } else if (role == "slot") {
                auto slotAppId = to_string(req->getQuery("slotAppId"));
                auto slotAppToken = to_string(req->getQuery("slotAppToken"));
                if (slotAppId.empty() || slotAppToken.empty()) {
                    failedUpgrade(res, "400 Bad Request missing slotAppId or slotAppToken for server role");
                    return;
                }
                auto it = configFinder->appIdBusSlotsMap.find(slotAppId);
                if (it == configFinder->appIdBusSlotsMap.end()) {
                    failedUpgrade(res, "400 Bad Request not exist slotAppId for role slot");
                    return;
                }
                bool authSuccess = false;
                if (it->second.getSlotAppId() == slotAppId
                    && it->second.getSlotAppToken() == slotAppToken) {
                    authSuccess = true;
                }
                if (!authSuccess) {
                    failedUpgrade(res, "400 Bad Request slotAppId or slotAppToken check failed for slot role");
                    return;
                }

                auto connId = wsg::util::UUIDUtil::genUUID();
                res->template upgrade<WsgSocketData>({
                    .role = wsg::Role_BusSlot,
                    .proto_version = 0,
                    .appId = slotAppId,
                    .connId = connId,
                },  req->getHeader("sec-websocket-key"),
                    req->getHeader("sec-websocket-protocol"),
                    req->getHeader("sec-websocket-extensions"),
                    context
                );
            } else if (role == "pusher") {
                auto pusherAppId = to_string(req->getQuery("pusherAppId"));
                auto pusherAppToken = to_string(req->getQuery("pusherAppToken"));
                if (pusherAppId.empty() || pusherAppToken.empty()) {
                    failedUpgrade(res, "400 Bad Request missing pusherAppId or pusherAppToken for server role");
                    return;
                }
                auto it = configFinder->appIdPushersMap.find(pusherAppId);
                if (it == configFinder->appIdPushersMap.end()) {
                    failedUpgrade(res, "400 Bad Request not exist pusherAppId for role pusher");
                    return;
                }
                bool authSuccess = false;
                if (it->second.getPusherAppId() == pusherAppId && it->second.getPusherAppToken() == pusherAppToken) {
                    authSuccess = true;
                }
                if (!authSuccess) {
                    failedUpgrade(res, "400 Bad Request pusherAppId or pusherAppToken check failed for role pusher");
                    return;
                }

                auto connId = wsg::util::UUIDUtil::genUUID();
                res->template upgrade<WsgSocketData>({
                    .role = wsg::Role_Pusher,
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
            WsgSocketData* perSocketData = ws->getUserData();
            perSocketData->connectTime = pusherFinderService->clockTime;
            const std::string& connId = perSocketData->connId;
            if (perSocketData->role == wsg::Role_Client) {
                if (wsgDebug) {
                    std::cout << "client connect open " << connId << std::endl;
                }
                pusherFinderService->clientConnIdWsMap[connId] = ws;
            } else if (perSocketData->role == wsg::Role_Admin) { //online server
                if (wsgDebug) {
                    std::cout << "admin server connect open " << connId << std::endl;
                }
                pusherFinderService->serverConnIdWsMap[connId] = ws;
                auto it = configFinder->connIdServersMap.find(connId);
                if (it == configFinder->connIdServersMap.end()) {
                    ws->end(1000, "find none config server");
                    return;
                }
                auto handleClientAppIds = it->second.getHandleClientAppIds();
                for(auto clientAppId : handleClientAppIds) {
                auto findServerIt = pusherFinderService->appIdHandleServersMap.find(clientAppId);
                if (findServerIt == pusherFinderService->appIdHandleServersMap.end()) {
                    std::shared_ptr<std::vector<std::string>> handleServerConns = std::make_shared<std::vector<std::string>>();
                        handleServerConns->emplace_back(connId);
                        pusherFinderService->appIdHandleServersMap[clientAppId] = handleServerConns;
                    } else {
                        auto handleServerConns = findServerIt->second;
                        handleServerConns->emplace_back(connId);
                    }
                }
            } else if (perSocketData->role == wsg::Role_BusSlot) {
                if (wsgDebug) {
                    std::cout << "bus slot connect open " << connId << std::endl;
                }
                pusherFinderService->slotConnIdWsMap[connId] = ws;
                pusherFinderService->slotConnIds->emplace_back(connId);
            } else if (perSocketData->role == wsg::Role_Pusher) {
                if (wsgDebug) {
                    std::cout << "pusher connect open " << connId << std::endl;
                }
                pusherFinderService->pusherConnIdWsMap[connId] = ws;
            }

        }



        inline void* findServerWs(WsgSocketData* clientPerSocketData) {
            if (!clientPerSocketData->serverConnId.empty()) {
                auto serverWsIt = pusherFinderService->serverConnIdWsMap.find(clientPerSocketData->serverConnId);
                if (serverWsIt != pusherFinderService->serverConnIdWsMap.end()) {
                    return serverWsIt->second;
                }
            }

            const std::string& appId = clientPerSocketData->appId;
            auto findServerIt = pusherFinderService->appIdHandleServersMap.find(appId);
            if (findServerIt == pusherFinderService->appIdHandleServersMap.end()) {
                return nullptr;
            }
            auto handleServerConnIds = findServerIt->second;
            if (handleServerConnIds->empty()) {
                return nullptr;
            }
            //随机或者负载最小的
            auto index = std::abs((int)(std::rand()%handleServerConnIds->size()));
            if (index < 0) {
                index = 0 - index;
            }
            std::string handleServerConnId = "";
            int32_t currentLoad = INT32_MAX;
            for(auto serverConnId : *handleServerConnIds) {
                auto serverWsIt = pusherFinderService->serverConnIdWsMap.find(serverConnId); //已经失效
                if (serverWsIt == pusherFinderService->serverConnIdWsMap.end()) {
                    continue;
                }
                int32_t load = 0;
                auto loadIt = pusherFinderService->serverLoadsMap.find(serverConnId);
                if (loadIt != pusherFinderService->serverLoadsMap.end()) {
                    load = loadIt->second;
                }
                if (load < currentLoad) {
                    currentLoad = load;
                    handleServerConnId = serverConnId;
                }
                if (wsgDebug) {
                    std::cout << "server " << serverConnId << " load " << load << std::endl;
                }
            }
            if (handleServerConnId.empty()) {
                return nullptr;
            }
            auto serverWsIt = pusherFinderService->serverConnIdWsMap.find(handleServerConnId); //已经失效
            if (serverWsIt == pusherFinderService->serverConnIdWsMap.end()) {
                return nullptr;
            }
            pusherFinderService->serverLoadsMap[handleServerConnId] = currentLoad + 1;
            clientPerSocketData->serverConnId = handleServerConnId;
            return serverWsIt->second;
        }

        std::shared_ptr<std::queue<WsgMessage>> queueMessage(WsgSocketData* perSocketData,
            const std::string_view& message,
            const uWS::OpCode& opCode) {
            std::shared_ptr<std::queue<WsgMessage>> messageQueue = perSocketData->messageQueue;
            auto msg = std::make_shared<std::string>(message);
            wsg::WsgMessage wsgMessage = {msg, opCode};
            if (messageQueue == nullptr) {
                messageQueue = std::make_shared<std::queue<wsg::WsgMessage>>();
                perSocketData->messageQueue = messageQueue;
            }
            messageQueue->push(wsgMessage);
            return messageQueue;
        }

        template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                const std::string_view& message, const uWS::OpCode& opCode) {

            if(opCode == uWS::OpCode::TEXT) {
                if (message == "connInfo") { //help for debug
                    WsgSocketData* perSocketData = ws->getUserData();
                    perSocketData->inMessageCount++;
                    const std::string& connId = perSocketData->connId;
                    yyjson_mut_doc *clientDoc = yyjson_mut_doc_new(NULL);
                    yyjson_mut_val *clientDocRoot = yyjson_mut_obj(clientDoc);
                    yyjson_mut_doc_set_root(clientDoc, clientDocRoot);


                    yyjson_mut_obj_add_str(clientDoc, clientDocRoot, "action", "connInfo");
                    yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "wsgId", globalConfig->getWsgId().data(),
                                        globalConfig->getWsgId().size());
                    yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "connId", connId.data(),
                                        connId.size());

                    size_t len;
                    const char *packJson = yyjson_mut_write(clientDoc, 0, &len);
                    if (packJson) {
                        std::string_view packMessage(packJson, len);
                        auto status = ws->send(packMessage, uWS::OpCode::TEXT);
                        WsgSocketData* clientPerSocketData = ws->getUserData();
                        clientPerSocketData->outMessageCount++;
                        free((void *)packJson);
                    }

                    yyjson_mut_doc_free(clientDoc);
                    return true;
                } else if (message == "PING") { //help for debug
                    WsgSocketData* perSocketData = ws->getUserData();
                    perSocketData->inMessageCount++;
                    ws->send("PONG", uWS::OpCode::TEXT);
                    perSocketData->outMessageCount++;
                    return true;
                }
            }
            return false;
        }

        template <bool SSL, typename UserData> void forwardMessageToServer(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                const std::string_view& message, const uWS::OpCode& opCode) {
                WsgSocketData* perSocketData = ws->getUserData();
                const std::string& connId = perSocketData->connId;
                uWS::WebSocket<SSL, true, UserData> *serverWs = ( uWS::WebSocket<SSL, true, UserData> *)findServerWs(perSocketData);
                if (serverWs == nullptr) {//return will better.
                    if(wsgDebug) {
                        std::cout << "find none server for message, message lost " << std::endl;
                    }
                    return;
                }

                if(opCode == uWS::OpCode::TEXT) {
                    yyjson_mut_doc *serverDoc = yyjson_mut_doc_new(NULL);
                    yyjson_mut_val *serverDocRoot = yyjson_mut_obj(serverDoc);
                    yyjson_mut_doc_set_root(serverDoc, serverDocRoot);


                    yyjson_mut_obj_add_str(serverDoc, serverDocRoot, "action", "textMsg");
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "wsgId", globalConfig->getWsgId().data(),
                                        globalConfig->getWsgId().size());
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "connId", connId.data(),
                                        connId.size());
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "msg", message.data(),
                                        message.size());

                    size_t len;
                    const char *packJson = yyjson_mut_write(serverDoc, 0, &len);
                    if (packJson) {
                        const std::string_view packMessage(packJson, len);
                        //保证按client发送顺序，发送给服务端。消息有序性
                        WsgSocketData* serverPerSocketData = serverWs->getUserData();

                        //二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
                        auto messageQueue = queueMessage(serverPerSocketData, packMessage, uWS::OpCode::BINARY);
                        if(messageQueue->size() == 1) { //no send pressure
                            const WsgMessage&  frontMessage = messageQueue->front();
                            auto status = serverWs->send(*frontMessage.msg, frontMessage.opCode);
                            if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                messageQueue->pop();
                                serverPerSocketData->outMessageCount++;
                            }
                        }
                        free((void *)packJson);
                    }

                    yyjson_mut_doc_free(serverDoc);
                } else if(opCode == uWS::OpCode::BINARY) {
                    std::string buffer(message.size()*2, '\n');
                    unsigned char *in = (unsigned char *)message.data();
                    unsigned char *out = (unsigned char *)buffer.c_str();
                    size_t base64Len = tb64enc(in, message.size(), out);
                    buffer.resize(base64Len);

                    yyjson_mut_doc *serverDoc = yyjson_mut_doc_new(NULL);
                    yyjson_mut_val *serverDocRoot = yyjson_mut_obj(serverDoc);
                    yyjson_mut_doc_set_root(serverDoc, serverDocRoot);


                    yyjson_mut_obj_add_str(serverDoc, serverDocRoot, "action", "binaryMsg");
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "wsgId", globalConfig->getWsgId().data(),
                                        globalConfig->getWsgId().size());
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "connId", connId.data(),
                                        connId.size());
                    yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "msg", buffer.data(),
                                            buffer.size());

                    size_t len;
                    const char *packJson = yyjson_mut_write(serverDoc, 0, &len);
                    if (packJson) {
                        const std::string_view packMessage(packJson, len);
                        //保证按client发送顺序，发送给服务端。消息有序性
                        WsgSocketData* serverPerSocketData = serverWs->getUserData();
                        //二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
                        auto messageQueue = queueMessage(serverPerSocketData, packMessage, uWS::OpCode::BINARY);
                        if(messageQueue->size() == 1) { //no send pressure
                            const WsgMessage&  frontMessage = messageQueue->front();
                            auto status = serverWs->send(*frontMessage.msg, frontMessage.opCode);
                            if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                messageQueue->pop();
                                serverPerSocketData->outMessageCount++;
                            }
                        }
                        free((void *)packJson);
                    }

                    yyjson_mut_doc_free(serverDoc);
                }
        }


        template <bool SSL, typename UserData> void forwardMessageToBus(const std::string_view& message,
                                                                        const std::string_view& msgConnId,
                                                                        const uWS::OpCode& opCode) {
            if (pusherFinderService->slotConnIdWsMap.empty()
                || pusherFinderService->slotConnIds->empty()) {
                std::cout << "router find none slot, may be add a buffer will be better。" << std::endl;
                return;
            }
            //同一个connId发送到同一个router，避免同一个connId随机发送到多个router，网络时间不一定导致的消息无序性。
            // 保证的消息有序性，保证消息的有序性
            std::hash<std::string_view> hasher;
            size_t index = std::abs((int)(hasher(msgConnId)%pusherFinderService->slotConnIds->size()));
            const std::string& slotConnId = pusherFinderService->slotConnIds->at(index);
            auto it = pusherFinderService->slotConnIdWsMap.find(slotConnId);
            if (it == pusherFinderService->slotConnIdWsMap.end()) {
                return;
            }
            uWS::WebSocket<SSL, true, UserData>* slotWS = ( uWS::WebSocket<SSL, true, UserData> *)it->second;
            WsgSocketData*  slotPerSocketData = slotWS->getUserData();
            auto messageQueue = queueMessage(slotPerSocketData, message, uWS::OpCode::BINARY);
            if(messageQueue->size() == 1) {
                const WsgMessage&  frontMessage = messageQueue->front();
                //二进制和文本都行，用二进制兼容文本，提升效率
                auto status = slotWS->send(*frontMessage.msg, frontMessage.opCode);
                if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                    messageQueue->pop();
                    slotPerSocketData->outMessageCount++;
                }
            }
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
            if (message.size() == 0) {
                return; //ignore empty message
            }
            WsgSocketData* perSocketData = ws->getUserData();

            //统计发送速度
            if (perSocketData->inMessageCountClockTime != pusherFinderService->clockTime) {
                perSocketData->inMessageCountPerSeconds = 0;
                perSocketData->inMessageCountClockTime = pusherFinderService->clockTime;
            }
            perSocketData->inMessageCountPerSeconds += 1;

            //先判断client是否超过限制速度
            if (perSocketData->role == wsg::Role_Client) {
                auto it = configFinder->appIdClientsMap.find(perSocketData->appId);
                if (it != configFinder->appIdClientsMap.end()) {
                    if (it->second.getLimitRatePerSecond() > 0
                        && it->second.getLimitRatePerSecond() < perSocketData->inMessageCountPerSeconds) {
                        if (wsgDebug) {
                            std::cout << perSocketData->connId << " send over limit rate "
                            << perSocketData->inMessageCountPerSeconds << std::endl;
                        }
                        perSocketData->inMessageCount++;
                        //超过限制3-4倍，强制关闭连接
                        if (it->second.getLimitRatePerSecond()*4 < perSocketData->inMessageCountPerSeconds) {
                            ws->end(1000, "client send message over limit rate");
                        }
                        return;
                    }
                }
            }

            //看一下是否内置命令
            if (handleHelpCmd(ws, message, opCode)) {
                return;
            }

            perSocketData->inMessageCount++;
            if (perSocketData->role == wsg::Role_Client) {
                forwardMessageToServer(ws, message, opCode);
            } else if (perSocketData->role == wsg::Role_Admin
                    || perSocketData->role == wsg::Role_BusSlot
                    || perSocketData->role == wsg::Role_Pusher) {
                //数据是 JSON，但放到二进制字段中，减少编解码验证效率
                if(opCode == uWS::OpCode::TEXT
                    || opCode == uWS::OpCode::BINARY) {
                    yyjson_doc *doc = yyjson_read(message.data(), message.size(), 0);
                    if (doc == NULL) {
                        if (wsgDebug) {
                        std::cerr << perSocketData->appId << " send data not in json format" <<std::endl;
                        }
                        return;
                    }

                    yyjson_val *root = yyjson_doc_get_root(doc);
                    yyjson_val *wsgId = yyjson_obj_get(root, "wsgId");
                    yyjson_val *connId = yyjson_obj_get(root, "connId");
                    yyjson_val *action = yyjson_obj_get(root, "action");
                    yyjson_val *msg = yyjson_obj_get(root, "msg");
                    if (wsgId == nullptr
                        || connId == nullptr
                        || action == nullptr
                        || msg == nullptr) {
                        yyjson_doc_free(doc);
                        return;
                    }

                    std::string wsgIdStr = std::string(yyjson_get_str(wsgId), yyjson_get_len(wsgId));
                    if (perSocketData->role == wsg::Role_Admin) { //混合发送模式，支持路由？router和pusher一样，只接收消息。这个路由功能。可以禁用掉
                        if (globalConfig->getWsgId() != wsgIdStr) {
                            //need router message
                            std::string_view msgConnId(yyjson_get_str(connId), yyjson_get_len(connId));
                            forwardMessageToBus<SSL, UserData>(message, msgConnId, opCode);
                            yyjson_doc_free(doc);
                            return;
                        }
                    }
                    std::string connIdStr(yyjson_get_str(connId), yyjson_get_len(connId));
                    uWS::WebSocket<SSL, true, UserData> *clientWs = ( uWS::WebSocket<SSL, true, UserData> *)findClientWs(connIdStr);
                    WsgSocketData* clientPerSocketData = clientWs->getUserData();

                    if (clientWs == nullptr) {
                        yyjson_doc_free(doc);
                        return;
                    }
                    std::string actionStr(yyjson_get_str(action), yyjson_get_len(action));

                    if (actionStr == "textMsg") {
                        const std::string_view unpackMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                        auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::TEXT);
                        if(messageQueue->size() == 1) {
                            const WsgMessage& frontMessage = messageQueue->front();
                            auto status =clientWs->send(*frontMessage.msg, frontMessage.opCode);
                            if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                messageQueue->pop();
                                clientPerSocketData->outMessageCount++;
                            }
                        }
                    } else if (actionStr == "binaryMsg") {
                        const size_t msgSize = yyjson_get_len(msg);
                        std::string buffer(msgSize + 64, '\n');
                        unsigned char *in = (unsigned char *)yyjson_get_str(msg);
                        unsigned char *out = (unsigned char *)buffer.c_str();
                        size_t base64Len = tb64dec(in, msgSize, out);
                        if (base64Len == 0) {
                            std::cerr << perSocketData->appId << " send data invalid base64 binary" <<std::endl;
                            yyjson_doc_free(doc);
                            return;
                        }
                        buffer.resize(base64Len);
                        const std::string_view unpackMessage(buffer.data(), buffer.size());
                        auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::BINARY);
                        if(messageQueue->size() == 1) {
                            const WsgMessage&  frontMessage = messageQueue->front();
                            auto status = clientWs->send(*frontMessage.msg, frontMessage.opCode);
                            if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                messageQueue->pop();
                                clientPerSocketData->outMessageCount++;
                            }
                        }
                    } else if (actionStr == "close") {
                        std::string_view closeMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                        clientWs->end(1000, closeMessage);
                    }
                    yyjson_doc_free(doc);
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
            WsgSocketData* perSocketData = ws->getUserData();
            perSocketData->receivePingTime = pusherFinderService->clockTime;
        }


        template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
            WsgSocketData* perSocketData = ws->getUserData();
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
                    perSocketData->outMessageCount++;
                    messages->pop();
                    break;
                }else if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                    break;
                } else {
                    perSocketData->outMessageCount++;
                    messages->pop();
                }
            }
            if (wsgDebug) {
                std::cout << "queue size drop end " << messages->size() << std::endl;
            }
            if (messages->empty()) {
                perSocketData->messageQueue = nullptr;
            }
        }

        template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
            WsgSocketData* perSocketData = ws->getUserData();  //send close event. for client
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

            if (perSocketData->role == wsg::Role_Client) {
                pusherFinderService->clientConnIdWsMap.erase(connId);
                const std::string& serverConnId = perSocketData->serverConnId;
                const auto loadIt = pusherFinderService->serverLoadsMap.find(serverConnId);
                if (loadIt != pusherFinderService->serverLoadsMap.end()) {
                loadIt->second = loadIt->second - 1;
                }
            } else if (perSocketData->role == wsg::Role_Admin) {
                pusherFinderService->serverConnIdWsMap.erase(connId);
                pusherFinderService->serverLoadsMap.erase(connId);
                auto it = configFinder->connIdServersMap.find(connId);
                if (it == configFinder->connIdServersMap.end()) {
                    return;
                }
                auto handleClientAppIds = it->second.getHandleClientAppIds();
                for(auto clientAppId : handleClientAppIds) {
                    auto findServerIt = pusherFinderService->appIdHandleServersMap.find(clientAppId);
                    if (findServerIt != pusherFinderService->appIdHandleServersMap.end()) {
                        auto handleServerConns = findServerIt->second;
                        auto eraseIt = std::find(handleServerConns->begin(), handleServerConns->end(), connId);
                        if (eraseIt != handleServerConns->end()) {
                            handleServerConns->erase(eraseIt);
                        }
                        pusherFinderService->appIdHandleServersMap[clientAppId] = handleServerConns;
                    }
                }
                configFinder->connIdServersMap.erase(connId);
            } else if (perSocketData->role == wsg::Role_BusSlot) {
                pusherFinderService->slotConnIdWsMap.erase(connId);
                auto eraseIt = std::find(pusherFinderService->slotConnIds->begin(), pusherFinderService->slotConnIds->end(), connId);
                if (eraseIt != pusherFinderService->slotConnIds->end()) {
                    pusherFinderService->slotConnIds->erase(eraseIt);
                }
            } else if (perSocketData->role == wsg::Role_Pusher) {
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
                const std::string pusherAppToken(wsg::util::Uri::getParameter(queryParameters,"pusherAppToken"));
                if (role == "pusher") {
                    auto it = configFinder->appIdPushersMap.find(pusherAppId);
                    if (it == configFinder->appIdPushersMap.end()) {
                        res->writeHeader("Connection", "keep-alive");
                        res->end("{\"success\":false,\"code\":-2,\"msg\":\"Bad Request not exist pusherAppId for role pusher\"}");
                        return;
                    }
                    bool authSuccess = false;
                    if (it->second.getPusherAppId() == pusherAppId && it->second.getPusherAppToken() == pusherAppToken) {
                        authSuccess = true;
                    }
                    if (!authSuccess) {
                        res->writeHeader("Connection", "keep-alive");
                        res->end("{\"success\":false,\"code\":-3,\"msg\":\" pusherAppId pusherAppToken not match\"}");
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
                        const std::string& json = *body;
                        yyjson_doc *doc = yyjson_read(body->data(), body->size(), 0);
                        if (doc == NULL) {
                            if (wsgDebug) {
                            std::cerr << "restful api post data not in json format" <<std::endl;
                            }
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-11,\"msg\":\"restful api post data not in json format\"}");
                            return;
                        }

                        yyjson_val *root = yyjson_doc_get_root(doc);
                        yyjson_val *wsgId = yyjson_obj_get(root, "wsgId");
                        yyjson_val *connId = yyjson_obj_get(root, "connId");
                        yyjson_val *action = yyjson_obj_get(root, "action");
                        yyjson_val *msg = yyjson_obj_get(root, "msg");
                        if (wsgId == nullptr
                            || connId == nullptr
                            || action == nullptr
                            || msg == nullptr) {
                            yyjson_doc_free(doc);
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-11,\"msg\":\"restful api protocol format error\"}");
                            return;
                        }
                        std::string wsgIdStr = std::string(yyjson_get_str(wsgId), yyjson_get_len(wsgId));
                        if (role != "slot") { //混合发送模式，支持路由？router和pusher一样，只接收消息。这个路由功能。可以禁用掉
                            if (globalConfig->getWsgId() != wsgIdStr) {
                                //need router message
                                std::string_view msgConnId(yyjson_get_str(connId), yyjson_get_len(connId));
                                forwardMessageToBus<SSL, UserData>(json, msgConnId, uWS::OpCode::BINARY);
                                yyjson_doc_free(doc);
                                res->writeHeader("Connection", "keep-alive");
                                res->end("{\"success\":true,\"code\":0,\"msg\":\"router msg to wsgbus\"}");
                                return;
                            }
                        }

                        std::string connIdStr(yyjson_get_str(connId), yyjson_get_len(connId));
                        uWS::WebSocket<SSL, true, UserData> *clientWs = ( uWS::WebSocket<SSL, true, UserData> *)findClientWs(connIdStr);
                        WsgSocketData* clientPerSocketData = clientWs->getUserData();

                        if (clientWs == nullptr) {
                            yyjson_doc_free(doc);
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-12,\"msg\":\"find none connId, may be conn change or offline.\"}");
                            return;
                        }

                        std::string actionStr(yyjson_get_str(action), yyjson_get_len(action));

                        if (actionStr == "textMsg") {
                            const std::string_view unpackMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                            auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::TEXT);
                            if(messageQueue->size() == 1) {
                                const WsgMessage& frontMessage = messageQueue->front();
                                auto status =clientWs->send(*frontMessage.msg, frontMessage.opCode);
                                if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                    messageQueue->pop();
                                    clientPerSocketData->outMessageCount++;
                                }
                            }
                        } else if (actionStr == "binaryMsg") {
                            const size_t msgSize = yyjson_get_len(msg);
                            std::string buffer(msgSize + 64, '\n');
                            unsigned char *in = (unsigned char *)yyjson_get_str(msg);
                            unsigned char *out = (unsigned char *)buffer.c_str();
                            size_t base64Len = tb64dec(in, msgSize, out);
                            if (base64Len == 0) {
                                yyjson_doc_free(doc);
                                res->writeHeader("Connection", "keep-alive");
                                res->end("{\"success\":false,\"code\":-13,\"msg\":\"restfull api send msg data invalid base64 binary\"}");
                                return;
                            }
                            buffer.resize(base64Len);
                            const std::string_view unpackMessage(buffer.data(), buffer.size());
                            auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::BINARY);
                            if(messageQueue->size() == 1) {
                                const WsgMessage&  frontMessage = messageQueue->front();
                                auto status = clientWs->send(*frontMessage.msg, frontMessage.opCode);
                                if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                                    messageQueue->pop();
                                    clientPerSocketData->outMessageCount++;
                                }
                            }
                        } else if (actionStr == "close") {
                            std::string_view closeMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                            clientWs->end(1000, closeMessage);
                        } else {
                            //handle author
                            yyjson_doc_free(doc);
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-13,\"msg\":\"action not supported.\"}");
                            return;
                        }

                        //handle author
                        yyjson_doc_free(doc);

                        res->writeHeader("Connection", "keep-alive");
                        res->end("{\"success\":true,\"code\":0,\"msg\":\"send success\"}");
                    }
                });
                res->onAborted([]() {});
        }

        template <bool SSL, typename UserData> void handleQueryConn(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
            std::string connId = to_string(req->getQuery("connId"));
            std::string queryConnPwd = to_string(req->getQuery("queryConnPwd"));

            bool authSuccess = false;

            if(queryConnPwd == globalConfig->getQueryConnPwd()) {
                authSuccess = true;
            }

            //支持查询client等角色端连接信息
            uWS::WebSocket<SSL, true, wsg::gateway::WsgSocketData> *wsConn = nullptr;

            if (authSuccess) {
                auto clientIt = pusherFinderService->clientConnIdWsMap.find(connId);
                auto serverIt = pusherFinderService->serverConnIdWsMap.find(connId);
                auto pusherIt = pusherFinderService->pusherConnIdWsMap.find(connId);
                auto slotIt = pusherFinderService->slotConnIdWsMap.find(connId);

                if (clientIt != pusherFinderService->clientConnIdWsMap.end()) {
                    wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSocketData>*)clientIt->second;
                }

                if (serverIt != pusherFinderService->serverConnIdWsMap.end()) {
                    wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSocketData>*)serverIt->second;
                }

                if (pusherIt != pusherFinderService->pusherConnIdWsMap.end()) {
                    wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSocketData>*)pusherIt->second;
                }

                if (slotIt != pusherFinderService->slotConnIdWsMap.end()) {
                    wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgSocketData>*)slotIt->second;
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
                wsg::WsgSocketData* wsgData = (wsg::WsgSocketData*)wsConn->getUserData();
                os << "连接详细信息<br/>" << std::endl;
                os << "角色: " << role_to_string(wsgData->role) << "<br/>"<< std::endl;
                os << "appId: " << wsgData->appId << "<br/>"<< std::endl;
                os << "connId: " << wsgData->connId << "<br/>"<< std::endl;
                os << "发送数量: " << wsgData->inMessageCount << "<br/>"<< std::endl;
                os << "接收数量: " << wsgData->outMessageCount << "<br/>"<< std::endl;
                os << "连接时长: " << ((pusherFinderService->clockTime - wsgData->connectTime)/1000)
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
                os << "处理服务器: " << wsgData->serverConnId << "<br/>"<< std::endl;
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
                os << "clients连接数量: " << pusherFinderService->clientConnIdWsMap.size() << " <br/>" << std::endl;
                os << "server连接数量: " << pusherFinderService->serverConnIdWsMap.size() << " <br/>" << std::endl;
                os << "pusher连接数量: " << pusherFinderService->pusherConnIdWsMap.size() << " <br/>" << std::endl;
                os << "busslot连接数量: " << pusherFinderService->slotConnIdWsMap.size() << " <br/>" << std::endl;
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
        template <bool SSL, typename UserData> void startPingForBusSlotTimer() {
            struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
            struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
            us_timer_set(delayTimer, [](struct us_timer_t *t) {
                if (wsgDebug) {
                    if (!pusherFinderService->slotConnIdWsMap.empty()) {
                        std::cout << "ping keep alive for bus slots " << pusherFinderService->slotConnIdWsMap.size() << std::endl;
                    }
                }
                for (auto it = pusherFinderService->slotConnIdWsMap.begin(); it != pusherFinderService->slotConnIdWsMap.end(); it++) {
                    uWS::WebSocket<SSL, true, UserData>* slotWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                    slotWs->send("",  uWS::OpCode::PING);
                }
                startPingForBusSlotTimer<SSL, WsgSocketData>();
                us_timer_close(t);
            },
            (15 + std::rand()%15)*1000, 0);  //保活30s一次。
        }

        /**
        * @brief  更新timer信息
        * @tparam SSL
        * @tparam UserData
        */
        template <bool SSL, typename UserData> void startUpdateClockTimeTimer() {
            struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
            struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
            us_timer_set(delayTimer, [](struct us_timer_t *t) {
                pusherFinderService->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                if (wsgDebug) {
                    std::cout << "update system clock time " << pusherFinderService->clockTime  << std::endl;
                }
                startUpdateClockTimeTimer<SSL, UserData>();
                us_timer_close(t);
            },
            (1)*1000, 0);  //1s更新一次。
        }



        /**
        * @brief  trim native memory, 10秒一次
        * @tparam SSL
        * @tparam UserData
        */
        template <bool SSL, typename UserData> static void trimHeapMemoryTimeTimer() {
            struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
            struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
            us_timer_set(delayTimer, [](struct us_timer_t *t) {
                wsgTrimHeapMemory();
                us_timer_close(t);
            },
            (1)*10000, 0);  //10s秒钟trim一次。
        }

        /**
        * @brief  清理无效连接
        * @tparam SSL
        * @tparam UserData
        */
        template <bool SSL, typename UserData> void startCleanBadClientConnTimer() {
            struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
            struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
            us_timer_set(delayTimer, [](struct us_timer_t *t) {
                pusherFinderService->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                if (wsgDebug) {
                    std::cout << "cleanBadClientConnTimers at time " << pusherFinderService->clockTime  << std::endl;
                }
                cleanBadClientConn<SSL>();
                startCleanBadClientConnTimer<SSL, UserData>();
                us_timer_close(t);
            },
            (60)*1000, 0);  //1分钟清理一次。
        }

        // wss协议，ssl连接
        void runWssApp() {
            startPingForBusSlotTimer<true, WsgSocketData>();
            startUpdateClockTimeTimer<true, WsgSocketData>();
            trimHeapMemoryTimeTimer<true, WsgSocketData>();
            startCleanBadClientConnTimer<true,WsgSocketData>();
            auto app = uWS::SSLApp({
                .key_file_name = globalConfig->getKeyFileName().c_str(),
                .cert_file_name = globalConfig->getCertFileName().c_str(),
                .passphrase = globalConfig->getPassphrase().c_str()
            });
            app.any("/*", [](auto *res, auto */*req*/) {
                res->writeStatus("404 File Not Found");
                res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
            });
            app.get("/queryConn.htm", [](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                handleQueryConn<true, WsgSocketData>(res, req);
            });
            app.post("/sendMsg", [](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                handleRestfulSendMsg<true, WsgSocketData>(res, req);
            }).ws<WsgSocketData>("/wsg", {
                .compression = uWS::DISABLED,
                .idleTimeout = 60,
                .maxBackpressure = 1024 * 1024,
                .closeOnBackpressureLimit = false,
                .resetIdleTimeoutOnSend = true,
                .sendPingsAutomatically = true,
                /* Handlers */
                .upgrade = [](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
                    handleUpgrade<true>(res, req, context);
                },
                .open = [](auto *ws) {
                    handleOpen<true,WsgSocketData>(ws);
                },
                .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
                    handleMessage<true,WsgSocketData>(ws, message, opCode);
                },
                .drain = [](auto *ws) {
                    handleDrain<true,WsgSocketData>(ws);
                },
                .ping = [](auto *ws, std::string_view message){
                    handlePing<true,WsgSocketData>(ws, message);
                },
                
                .close = [](auto *ws, int code, std::string_view message) {
                    handleClose<true,WsgSocketData>(ws, code, message);
                }
            }).listen((int)globalConfig->getPort(), [](auto *listen_socket) {
                if (listen_socket) {
                    std::cout << "wsg Server Start Success, connect by url: wss:://127.0.0.1:"
                    << globalConfig->getPort() << "/wsg" << std::endl;
                } else {
                    std::cout << "wsg Server Start Failed On port " << globalConfig->getPort() << std::endl;
                }
            }).run();
        }

        //ws协议，非ssl连接
        void runWsApp() {
            startPingForBusSlotTimer<false, WsgSocketData>();
            startUpdateClockTimeTimer<false, WsgSocketData>();
            trimHeapMemoryTimeTimer<false, WsgSocketData>();
            startCleanBadClientConnTimer<false,WsgSocketData>();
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
            app.get("/queryConn.htm", [](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                handleQueryConn<false, WsgSocketData>(res, req);
            });
            app.post("/sendMsg", [](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                handleRestfulSendMsg<false, WsgSocketData>(res, req);
            }).ws<WsgSocketData>("/wsg", {
                /* Settings */
                .compression = uWS::DISABLED,
                .idleTimeout = 60,
                .maxBackpressure = 1024 * 1024,
                .closeOnBackpressureLimit = false,
                .resetIdleTimeoutOnSend = true,
                .sendPingsAutomatically = true,
                /* Handlers */
                .upgrade = [](uWS::HttpResponse<false> *res, uWS::HttpRequest* req, auto *context) {
                    handleUpgrade<false>(res, req, context);
                },
                .open = [](auto *ws) {
                    handleOpen<false,WsgSocketData>(ws);
                },
                .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
                    handleMessage<false,WsgSocketData>(ws, message, opCode);
                },
                .drain = [](auto *ws) {
                    handleDrain<false, WsgSocketData>(ws);
                },
                .ping = [](auto *ws, std::string_view message){
                    handlePing<false, WsgSocketData>(ws, message);
                },
                .close = [](auto *ws, int code, std::string_view message) {
                    handleClose<false, WsgSocketData>(ws, code, message);
                }
            }).listen((int)globalConfig->getPort(), [](auto *listen_socket) {
                if (listen_socket) {
                    std::cout << "wsg Server Start Success, connect by url: ws:://127.0.0.1:"
                    << globalConfig->getPort() << "/wsg" << std::endl;
                } else {
                    std::cout << "wsg Server Start Failed On port " << globalConfig->getPort() << std::endl;
                }
            }).run();
        }


    }
}


#endif