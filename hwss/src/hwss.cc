#include "hwss.h"
#include "turbob64.h"






std::shared_ptr<hwss::config::Config> globalConfig;
std::shared_ptr<hwss::config::ConfigFinder> configFinder;
std::shared_ptr<hwss::ServiceFinder> serviceFinder;


template <bool SSL> void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
    res->writeStatus(msg);
    res->end(msg, true);
}

inline std::string to_string(const std::string_view& str) {
    return std::string(str.data(), str.size());
}

inline std::string role_to_string(uint8_t role) {
    if (role == hwss::Role_Client) {
        return "client";
    }else if (role == hwss::Role_Admin) {
        return "server";
    }if (role == hwss::Role_Router) {
        return "router";
    }
    return "unknown";
}


template <bool SSL> void handleUpgrade(uWS::HttpResponse<SSL> *res,
                                        uWS::HttpRequest* req,
                                        auto *context) {
    auto role = req->getQuery("role");
    if (role == "client") {
        auto appId = to_string(req->getQuery("appId"));
        auto appToken = to_string(req->getQuery("appToken"));
        if (appId.empty() || appToken.empty()) {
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
        auto connId = hwss::util::UUIDUtil::genUUID();
        res->template upgrade<HwssSocketData>({
            .role = hwss::Role_Client,
            .proto_version = 0,
            .countInSeconds = 0,
            .appId = appId,
            .connId = connId,
        },  req->getHeader("sec-websocket-key"),
            req->getHeader("sec-websocket-protocol"),
            req->getHeader("sec-websocket-extensions"),
            context
        );
    } else if (role == "admin" || role == "server") {
        auto serverAppId = to_string(req->getQuery("serverAppId"));
        auto serverAppToken = to_string(req->getQuery("serverAppToken"));
        if (serverAppId.empty() || serverAppToken.empty()) {
            failedUpgrade(res, "400 Bad Request missing serverAppId or serverAppToken for server role");
            return;
        }
        auto it = configFinder->appIdServersMap.find(serverAppId);
        if (it == configFinder->appIdServersMap.end()) {
            failedUpgrade(res, "400 Bad Request not exist serverAppId for server role");
            return;
        }
        bool authSuccess = false;
        if (it->second.getServerAppId() == serverAppId && it->second.getServerAppToken() == serverAppToken) {
            authSuccess = true;
        }
        if (!authSuccess) {
            failedUpgrade(res, "400 Bad Request serverAppId or serverAppToken check failed for server role");
            return;
        }
        
        auto connId = hwss::util::UUIDUtil::genUUID();
        configFinder->connIdServersMap[connId] = it->second;
        res->template upgrade<HwssSocketData>({
            .role = hwss::Role_Admin,
            .proto_version = 0,
            .countInSeconds = 0,
            .appId = serverAppId,
            .connId = connId,
        },  req->getHeader("sec-websocket-key"),
            req->getHeader("sec-websocket-protocol"),
            req->getHeader("sec-websocket-extensions"),
            context
        );
    } else if (role == "router") {
        auto routerAppId = to_string(req->getQuery("routerAppId"));
        auto routerAppToken = to_string(req->getQuery("routerAppToken"));
        if (routerAppId.empty() || routerAppToken.empty()) {
            failedUpgrade(res, "400 Bad Request missing routerAppId or routerAppToken for server role");
            return;
        }
        auto it = configFinder->appIdRoutersMap.find(routerAppId);
        if (it == configFinder->appIdRoutersMap.end()) {
            failedUpgrade(res, "400 Bad Request not exist routerAppId for admin role");
            return;
        }
        bool authSuccess = false;
        if (it->second.getRouterAppId() == routerAppId && it->second.getRouterAppToken() == routerAppToken) {
            authSuccess = true;
        }
        if (!authSuccess) {
            failedUpgrade(res, "400 Bad Request routerAppId or routerAppToken check failed for router role");
            return;
        }
        
        auto connId = hwss::util::UUIDUtil::genUUID();
        res->template upgrade<HwssSocketData>({
            .role = hwss::Role_Router,
            .proto_version = 0,
            .countInSeconds = 0,
            .appId = routerAppId,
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
    const HwssSocketData* perSocketData = ws->getUserData();
    const std::string& connId = perSocketData->connId;
    if (perSocketData->role == hwss::Role_Client) {
        serviceFinder->clientConnIdWsMap[connId] = ws;
    } else if (perSocketData->role == hwss::Role_Admin) { //online server
        serviceFinder->serverConnIdWsMap[connId] = ws;
        auto it = configFinder->connIdServersMap.find(connId);
        if (it == configFinder->connIdServersMap.end()) {
            ws->end(1000, "find none config server");
            return;
        }
        auto handleClientAppIds = it->second.getHandleClientAppIds();
        for(auto clientAppId : handleClientAppIds) {
           auto findServerIt = serviceFinder->appIdHandleServersMap.find(clientAppId);
           if (findServerIt == serviceFinder->appIdHandleServersMap.end()) {
               std::shared_ptr<std::vector<std::string>> handleServerConns = std::make_shared<std::vector<std::string>>();
                  handleServerConns->emplace_back(connId);
                 serviceFinder->appIdHandleServersMap[clientAppId] = handleServerConns;
            } else {
                auto handleServerConns = findServerIt->second;
                handleServerConns->emplace_back(connId);
            }
        }
    } else if (perSocketData->role == hwss::Role_Router) {
        serviceFinder->routerConnIdWsMap[connId] = ws;
        serviceFinder->routerConnIds->emplace_back(connId);
    }

}

inline void* findClientWs(const std::string& connId) {
    auto clientWsIt = serviceFinder->clientConnIdWsMap.find(connId);
    if (clientWsIt != serviceFinder->clientConnIdWsMap.end()) {
        return clientWsIt->second;
    }
    return nullptr;
}

inline void* findServerWs(HwssSocketData* clientPerSocketData) {
    if (!clientPerSocketData->serverConnId.empty()) {
        auto serverWsIt = serviceFinder->serverConnIdWsMap.find(clientPerSocketData->serverConnId);
        if (serverWsIt != serviceFinder->serverConnIdWsMap.end()) {
            return serverWsIt->second;
        }
    }
    
    const std::string& appId = clientPerSocketData->appId;
    auto findServerIt = serviceFinder->appIdHandleServersMap.find(appId);
    if (findServerIt == serviceFinder->appIdHandleServersMap.end()) {
        return nullptr;
    }
    auto handleServerConnIds = findServerIt->second;
    if (handleServerConnIds->empty()) {
        return nullptr;
    }
    //随机或者负载最小的
    auto index = std::rand()%handleServerConnIds->size();
    if (index < 0) {
        index = 0 - index;
    }
    std::string handleServerConnId = "";
    int32_t currentLoad = INT32_MAX;
    for(auto serverConnId : *handleServerConnIds) {
        auto serverWsIt = serviceFinder->serverConnIdWsMap.find(serverConnId); //已经失效
        if (serverWsIt == serviceFinder->serverConnIdWsMap.end()) {
            continue;
        }
        int32_t load = 0;
        auto loadIt = serviceFinder->serverLoadsMap.find(serverConnId);
        if (loadIt != serviceFinder->serverLoadsMap.end()) {
            load = loadIt->second;
        }
        if (load < currentLoad) {
            currentLoad = load;
            handleServerConnId = serverConnId;
        }
        if (hwssDebug) {
            std::cout << "server " << serverConnId << " load " << load << std::endl;
        }
    }
    if (handleServerConnId.empty()) {
        return nullptr;
    }
    auto serverWsIt = serviceFinder->serverConnIdWsMap.find(handleServerConnId); //已经失效
    if (serverWsIt == serviceFinder->serverConnIdWsMap.end()) {
        return nullptr;
    }
    serviceFinder->serverLoadsMap[handleServerConnId] = currentLoad + 1;
    clientPerSocketData->serverConnId = handleServerConnId;
    return serverWsIt->second;
}

std::shared_ptr<std::queue<HwssMessage>> queueMessage(HwssSocketData* perSocketData, 
    const std::string_view& message,
    const uWS::OpCode& opCode) {
    std::shared_ptr<std::queue<HwssMessage>> messageQueue = perSocketData->messageQueue;
    HwssMessage hwssMessage = {std::string(message.data(), message.size()), opCode};
    if (messageQueue == nullptr) {
         messageQueue = std::make_shared<std::queue<HwssMessage>>();
         perSocketData->messageQueue = messageQueue;
    }
    messageQueue->push(hwssMessage);
    return messageQueue;
}

template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                          const std::string_view& message, const uWS::OpCode& opCode) {
    
    if(opCode == uWS::OpCode::TEXT) {
        if (message == "connInfo") { //help for debug
            HwssSocketData* perSocketData = ws->getUserData();
            perSocketData->inMessageCount++;
            const std::string& connId = perSocketData->connId;
            yyjson_mut_doc *clientDoc = yyjson_mut_doc_new(NULL);
            yyjson_mut_val *clientDocRoot = yyjson_mut_obj(clientDoc);
            yyjson_mut_doc_set_root(clientDoc, clientDocRoot);
            
    
            yyjson_mut_obj_add_str(clientDoc, clientDocRoot, "action", "connInfo");
            yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "hwssId", globalConfig->getHwssId().data(),
                                   globalConfig->getHwssId().size());
            yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "connId", connId.data(),
                                   connId.size());
            
            size_t len;
            const char *packJson = yyjson_mut_write(clientDoc, 0, &len);
            if (packJson) {
                std::string_view packMessage(packJson, len);
                auto status = ws->send(packMessage, uWS::OpCode::TEXT);
                HwssSocketData* clientPerSocketData = ws->getUserData();
                clientPerSocketData->outMessageCount++;
                free((void *)packJson);
            }
            
            yyjson_mut_doc_free(clientDoc);
            return true;
        } else if (message == "PING") { //help for debug
            HwssSocketData* perSocketData = ws->getUserData();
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
          HwssSocketData* perSocketData = ws->getUserData();
         const std::string& connId = perSocketData->connId;
         uWS::WebSocket<SSL, true, UserData> *serverWs = ( uWS::WebSocket<SSL, true, UserData> *)findServerWs(perSocketData);
        if (serverWs == nullptr) {//return will better.
            if(hwssDebug) {
                std::cout << "find none server for message, message lost " << std::endl;
            }      
            return;
        }
        
        if(opCode == uWS::OpCode::TEXT) {
            yyjson_mut_doc *serverDoc = yyjson_mut_doc_new(NULL);
            yyjson_mut_val *serverDocRoot = yyjson_mut_obj(serverDoc);
            yyjson_mut_doc_set_root(serverDoc, serverDocRoot);
            
    
            yyjson_mut_obj_add_str(serverDoc, serverDocRoot, "action", "textMsg");
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "hwssId", globalConfig->getHwssId().data(),
                                   globalConfig->getHwssId().size());
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "connId", connId.data(),
                                   connId.size());
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "msg", message.data(),
                                   message.size());
            
            size_t len;
            const char *packJson = yyjson_mut_write(serverDoc, 0, &len);
            if (packJson) {
                const std::string_view packMessage(packJson, len);
                //保证按client发送顺序，发送给服务端。消息有序性
                 HwssSocketData* serverPerSocketData = serverWs->getUserData();

                 //二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
                auto messageQueue = queueMessage(serverPerSocketData, packMessage, uWS::OpCode::BINARY);
                 if(!messageQueue->empty()) {
                    const HwssMessage&  frontMessage = messageQueue->front();
                    auto status = serverWs->send(frontMessage.msg, frontMessage.opCode);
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
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "hwssId", globalConfig->getHwssId().data(),
                                   globalConfig->getHwssId().size());
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "connId", connId.data(),
                                   connId.size());
            yyjson_mut_obj_add_strn(serverDoc, serverDocRoot, "msg", buffer.data(),
                                    buffer.size());
            
            size_t len;
            const char *packJson = yyjson_mut_write(serverDoc, 0, &len);
            if (packJson) {
                const std::string_view packMessage(packJson, len);
                //保证按client发送顺序，发送给服务端。消息有序性
                HwssSocketData* serverPerSocketData = serverWs->getUserData();
                //二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
                auto messageQueue = queueMessage(serverPerSocketData, packMessage, uWS::OpCode::BINARY);
                if(!messageQueue->empty()) {
                    const HwssMessage&  frontMessage = messageQueue->front();
                    auto status = serverWs->send(frontMessage.msg, frontMessage.opCode); 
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


template <bool SSL, typename UserData> void forwardMessageToRouter(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                   const std::string_view& message,
                                                                   const std::string& msgConnId,
                                                                   const uWS::OpCode& opCode) {
    HwssSocketData* perSocketData = ws->getUserData();
    if (serviceFinder->routerConnIdWsMap.empty()
        || serviceFinder->routerConnIds->empty()) {
        return;
    }
    //同一个connId发送到同一个router，避免随机发送到router，网络时间不一定导致的消息无序性。
    // 保证的消息有序性，保证消息的有序性
    std::hash<std::string> hasher;
    size_t index = (hasher(msgConnId)%serviceFinder->routerConnIds->size());
    const std::string& routerConnId = serviceFinder->routerConnIds->at(index);
    auto it = serviceFinder->routerConnIdWsMap.find(routerConnId);
    if (it == serviceFinder->routerConnIdWsMap.end()) {
        return;
    }
    uWS::WebSocket<SSL, true, UserData>* routerWS = ( uWS::WebSocket<SSL, true, UserData> *)it->second;
    HwssSocketData*  routerPerSocketData = routerWS->getUserData();
    auto messageQueue = queueMessage(routerPerSocketData, message, uWS::OpCode::BINARY);
    if(!messageQueue->empty()) {
        const HwssMessage&  frontMessage = messageQueue->front();
        //二进制和文本都行，用二进制兼容文本，提升效率
        auto status = routerWS->send(frontMessage.msg, frontMessage.opCode); 
        if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
            messageQueue->pop();
            routerPerSocketData->outMessageCount++;
        }
    }
}

template <bool SSL, typename UserData> void handleMessage(uWS::WebSocket<SSL, true, UserData> *ws,
                                                          const std::string_view& message, const uWS::OpCode& opCode) {
    
    if (handleHelpCmd(ws, message, opCode)) {
        return;
    }
    HwssSocketData* perSocketData = ws->getUserData();
    perSocketData->inMessageCount++;
    if (perSocketData->role == hwss::Role_Client) {
        forwardMessageToServer(ws, message, opCode);
    } else if (perSocketData->role == hwss::Role_Admin
               || perSocketData->role == hwss::Role_Router) {
        if(opCode == uWS::OpCode::TEXT 
              || opCode == uWS::OpCode::BINARY) { //数据是 JSON，但放到二进制字段中，减少编解码验证效率
            yyjson_doc *doc = yyjson_read(message.data(), message.size(), 0);
            if (doc == NULL) {
                std::cerr << perSocketData->appId << " send data not in json format" <<std::endl;
                return;
            }
        
            yyjson_val *root = yyjson_doc_get_root(doc);
            yyjson_val *hwssId = yyjson_obj_get(root, "hwssId");
            yyjson_val *connId = yyjson_obj_get(root, "connId");
            yyjson_val *action = yyjson_obj_get(root, "action");
            yyjson_val *msg = yyjson_obj_get(root, "msg");
            if (hwssId == nullptr
                || connId == nullptr
                || action == nullptr
                || msg == nullptr) {
                yyjson_doc_free(doc);
                return;
            }
            
            std::string hwssIdStr = std::string(yyjson_get_str(hwssId), yyjson_get_len(hwssId));
            if (perSocketData->role == hwss::Role_Admin) {
                if (globalConfig->getHwssId() != hwssIdStr) {
                    //need router message
                    std::string connIdStr = std::string(yyjson_get_str(connId), yyjson_get_len(connId));
                    forwardMessageToRouter(ws, message, opCode);
                    yyjson_doc_free(doc);
                    return;
                }
            }
            std::string connIdStr = std::string(yyjson_get_str(connId), yyjson_get_len(connId));
            uWS::WebSocket<SSL, true, UserData> *clientWs = ( uWS::WebSocket<SSL, true, UserData> *)findClientWs(connIdStr);
            HwssSocketData* clientPerSocketData = clientWs->getUserData();
           
            if (clientWs == nullptr) {
                yyjson_doc_free(doc);
                return;
            }
            std::string actionStr = std::string(yyjson_get_str(action), yyjson_get_len(action));
           
            if (actionStr == "textMsg") {
                const std::string_view unpackMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::TEXT);
                if(!messageQueue->empty()) {
                    const HwssMessage& frontMessage = messageQueue->front();
                    auto status =clientWs->send(frontMessage.msg, frontMessage.opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        messageQueue->pop();
                        clientPerSocketData->outMessageCount++;
                    }
                }
            } else if (actionStr == "binaryMsg") {
                std::string buffer(message.size() + 64, '\n');
                unsigned char *in = (unsigned char *)message.data();
                unsigned char *out = (unsigned char *)buffer.c_str();
                size_t base64Len = tb64dec(in, message.size(), out);
                if (base64Len == 0) {
                    std::cerr << perSocketData->appId << " send data invalid base64 binary" <<std::endl;
                    yyjson_doc_free(doc);
                    return;
                }
                buffer.resize(base64Len);
                const std::string_view unpackMessage(buffer.data(), buffer.size());
                auto messageQueue = queueMessage(clientPerSocketData, unpackMessage, uWS::OpCode::BINARY);
                if(!messageQueue->empty()) {
                     const HwssMessage&  frontMessage = messageQueue->front();
                    auto status = clientWs->send(frontMessage.msg, frontMessage.opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        messageQueue->pop();
                        clientPerSocketData->outMessageCount++;
                    }
                }
            } else if (actionStr == "close") {
                std::string_view closeMessage(yyjson_get_str(msg), yyjson_get_len(msg));
                clientWs->end(1000, closeMessage);
            }

            //handle author
            yyjson_doc_free(doc);
        }
    }
}

template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
    HwssSocketData* perSocketData = ws->getUserData();
    std::shared_ptr<std::queue<HwssMessage>> messages = perSocketData->messageQueue;
    if (messages == nullptr) {
        return;
    }
    if (hwssDebug) {
        std::cout << "queue size " << messages->size() << " connId " << perSocketData->connId << std::endl;
    }

    while (!messages->empty()) {
         const HwssMessage&  message = messages->front();
        auto status = ws->send(message.msg, message.opCode);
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
    if (hwssDebug) {
        std::cout << "queue size drop end " << messages->size() << std::endl;
    }
    if (messages->empty()) {
        perSocketData->messageQueue = nullptr;
    }
}

template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws) {
    HwssSocketData* perSocketData = ws->getUserData();  //send close event. for client
    const std::string& connId = perSocketData->connId;
    if (hwssDebug) {
        std::string role = role_to_string(perSocketData->role);
        size_t queueSize = 0;
        if (perSocketData->messageQueue != nullptr) {
            queueSize = perSocketData->messageQueue->size();
        }
        std::cout << perSocketData->connId << " role " << role
            << " ip " <<  ws->getRemoteAddressAsText()
            << " in " << perSocketData->inMessageCount << " out " << perSocketData->outMessageCount 
            << " queue " << queueSize << std::endl;
    }
    perSocketData->messageQueue = nullptr;
    
    
    if (perSocketData->role == hwss::Role_Client) {
        serviceFinder->clientConnIdWsMap.erase(connId);
        const std::string& serverConnId = perSocketData->serverConnId;
        const auto loadIt = serviceFinder->serverLoadsMap.find(serverConnId);
        if (loadIt != serviceFinder->serverLoadsMap.end()) {
           loadIt->second = loadIt->second - 1;
        }
    } else if (perSocketData->role == hwss::Role_Admin) {
        serviceFinder->serverConnIdWsMap.erase(connId);
        serviceFinder->serverLoadsMap.erase(connId);
        auto it = configFinder->connIdServersMap.find(connId);
        if (it == configFinder->connIdServersMap.end()) {
            return;
        }
        auto handleClientAppIds = it->second.getHandleClientAppIds();
        for(auto clientAppId : handleClientAppIds) {
            auto findServerIt = serviceFinder->appIdHandleServersMap.find(clientAppId);
            if (findServerIt != serviceFinder->appIdHandleServersMap.end()) {
                auto handleServerConns = findServerIt->second;
                auto eraseIt = std::find(handleServerConns->begin(), handleServerConns->end(), connId);
                if (eraseIt != handleServerConns->end()) {
                    handleServerConns->erase(eraseIt);
                }
                serviceFinder->appIdHandleServersMap[clientAppId] = handleServerConns;
            }
        }
        configFinder->connIdServersMap.erase(connId);
    }else if (perSocketData->role == hwss::Role_Router) {
        serviceFinder->routerConnIdWsMap.erase(connId);
        auto eraseIt = std::find(serviceFinder->routerConnIds->begin(), serviceFinder->routerConnIds->end(), connId);
        if (eraseIt != serviceFinder->routerConnIds->end()) {
            serviceFinder->routerConnIds->erase(eraseIt);
        }
    }
}


// wss协议，ssl连接
void runWssApp() {
    auto app = uWS::SSLApp({
        .key_file_name = globalConfig->getKeyFileName().c_str(),
        .cert_file_name = globalConfig->getCertFileName().c_str(),
        .passphrase = globalConfig->getPassphrase().c_str()
    });
    app.ws<HwssSocketData>("/wsg", {
        .compression = uWS::CompressOptions(uWS::SHARED_COMPRESSOR | uWS::SHARED_DECOMPRESSOR),
        .idleTimeout = 240,
        .maxBackpressure = 512 * 1024,
        .closeOnBackpressureLimit = false,
        .resetIdleTimeoutOnSend = false,
        .sendPingsAutomatically = true,
        /* Handlers */
        .upgrade = [](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
            handleUpgrade<true>(res, req, context);
        },
        .open = [](auto *ws) {
            handleOpen<true,HwssSocketData>(ws);
        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
            handleMessage<true,HwssSocketData>(ws, message, opCode);
        },
        .drain = [](auto *ws) {
            handleDrain<true,HwssSocketData>(ws);
        },
        .close = [](auto *ws, int /*code*/, std::string_view /*message*/) {
            handleClose<true,HwssSocketData>(ws);
        }
    }).listen((int)globalConfig->getPort(), [](auto *listen_socket) {
        if (listen_socket) {
            std::cout << "Server Start Success On port " << globalConfig->getPort() << std::endl;
        } else {
            std::cout << "Server Start Failed On port " << globalConfig->getPort() << std::endl;
        }
    }).run();
}

//ws协议，非ssl连接
void runWsApp() {
    auto app = uWS::App({
        /* There are example certificates in uWebSockets.js repo */
        .key_file_name = "",
        .cert_file_name = "",
        .passphrase = ""
    });
    app.ws<HwssSocketData>("/wsg", {
        /* Settings */
        .compression = uWS::CompressOptions(uWS::SHARED_COMPRESSOR | uWS::SHARED_DECOMPRESSOR),
        .maxBackpressure = 512 * 1024,
        .idleTimeout = 240,
        .closeOnBackpressureLimit = false,
        .resetIdleTimeoutOnSend = false,
        .sendPingsAutomatically = true,
        /* Handlers */
        .upgrade = [](uWS::HttpResponse<false> *res, uWS::HttpRequest* req, auto *context) {
            handleUpgrade<false>(res, req, context);
        },
        .open = [](auto *ws) {
            handleOpen<false,HwssSocketData>(ws);
        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
            handleMessage<false,HwssSocketData>(ws, message, opCode);
        },
        .drain = [](auto *ws) {
            handleDrain<false, HwssSocketData>(ws);
        },
        .close = [](auto *ws, int /*code*/, std::string_view /*message*/) {
            handleClose<false, HwssSocketData>(ws);
        }
    }).listen((int)globalConfig->getPort(), [](auto *listen_socket) {
        if (listen_socket) {
            std::cout << "Server Start Success On port " << globalConfig->getPort() << std::endl;
        } else {
            std::cout << "Server Start Failed On port " << globalConfig->getPort() << std::endl;
        }
    }).run();
}


int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("hwss server usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    std::srand((int)time(NULL));
    
    if(!usePassConfig) {
        FLAGS_config_file = "/Users/efurture/hwssgit/hwss/hwss_config.json";
    }
    
    std::cout << "default config file: " << FLAGS_config_file << std::endl;
    auto configFileName = FLAGS_config_file;
    auto configFileJson = hwss::util::FileUtil::readFile(configFileName);
    if (configFileJson->empty()) {
        std::cout << "file: " + configFileName << " not exist " << std::endl;
        return 0;
    }
    configFinder = std::make_shared<hwss::config::ConfigFinder>();
    serviceFinder =std::make_shared<hwss::ServiceFinder>();
    serviceFinder->routerConnIds = std::make_shared<std::vector<std::string>>();
    globalConfig = std::make_shared<hwss::config::Config>();
    
    try {
        nlohmann::json configJson = nlohmann::json::parse(*configFileJson, nullptr, true);
        if (!hwssParseConfig(configJson, globalConfig, configFinder)) {
            std::cout << "parse " + configFileName + " failed" << std::endl;
            return 0;
        }
        auto config = globalConfig.get();
        std::cout << globalConfig->getHwssId() << " use protocol " << globalConfig->getProtocol() << " at port " << globalConfig->getPort() << std::endl;
    } catch(nlohmann::json::type_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    } catch(nlohmann::json::parse_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    }
    
    if (globalConfig->getProtocol() == "wss") {
        runWssApp();
    } else {
        runWsApp();
    }
   
    gflags::ShutDownCommandLineFlags();
    return 0;
}
