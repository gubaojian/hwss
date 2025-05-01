#include "hwss.h"
#include "turbob64.h"

/* We simply call the root header file "App.h", giving you uWS::App and uWS::SSLApp */

#include "hwss_manager.cc"





/** move header */
/* This is a simple WebSocket echo server example.
 * You may compile it with "WITH_OPENSSL=1 make" or with "make" */
static const std::string groupClient = "client";
static const std::string groupAdmin = "admin";
static const char *HTTP_400_OK = "400 OK";

#define hwssIsDebug   true


hwss::config::Config* config; //move to shareptr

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
            .kbInSeconds = 0,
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
            failedUpgrade(res, "400 Bad Request missing adminAppId or adminAppToken for server role");
            return;
        }
        auto it = configFinder->appIdServersMap.find(serverAppId.data());
        if (it == configFinder->appIdServersMap.end()) {
            failedUpgrade(res, "400 Bad Request not exist adminAppId for admin role");
            return;
        }
        bool authSuccess = false;
        if (it->second.getServerAppId() == serverAppId && it->second.getServerAppToken() == serverAppToken) {
            authSuccess = true;
        }
        if (!authSuccess) {
            failedUpgrade(res, "400 Bad Request appId or appToken check failed for client role");
            return;
        }
        
        auto connId = hwss::util::UUIDUtil::genUUID();
        configFinder->connIdServersMap[connId] = it->second;
        res->template upgrade<HwssSocketData>({
            .role = hwss::Role_Admin,
            .proto_version = 0,
            .countInSeconds = 0,
            .kbInSeconds = 0,
            .appId = serverAppId,
            .connId = connId,
        },  req->getHeader("sec-websocket-key"),
            req->getHeader("sec-websocket-protocol"),
            req->getHeader("sec-websocket-extensions"),
            context
        );
    } else if (role == "router") {
        
    } else {
        failedUpgrade(res, "400 Bad Request missing role query parameter, please pass connect role");
    }
}




template <bool SSL, typename UserData> void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
    const HwssSocketData* perSocketData = ws->getUserData();
    const std::string& connId = perSocketData->connId;
    serviceFinder->connIdWsMap[connId] = ws;
        
    if (perSocketData->role == hwss::Role_Admin) { //online server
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
                serviceFinder->appIdHandleServersMap[clientAppId] = handleServerConns;
            }
        }
    }

}

inline void* findClientWs(const std::string& connId) {
    auto serverWsIt = serviceFinder->connIdWsMap.find(connId);
    if (serverWsIt != serviceFinder->connIdWsMap.end()) {
        return serverWsIt->second;
    }
    return nullptr;
}

inline void* findServerWs(HwssSocketData* perSocketData) {
    if (!perSocketData->serverConnId.empty()) {
        auto serverWsIt = serviceFinder->connIdWsMap.find(perSocketData->serverConnId);
        if (serverWsIt != serviceFinder->connIdWsMap.end()) {
            return serverWsIt->second;
        }
    }
    
    const std::string& appId = perSocketData->appId;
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
        auto serverWsIt = serviceFinder->connIdWsMap.find(serverConnId); //已经失效
        if (serverWsIt == serviceFinder->connIdWsMap.end()) {
            continue;
        }
        int32_t load = 0;
        auto loadIt = serviceFinder->serverLoadsMap.find(serverConnId);
        if (loadIt != serviceFinder->serverLoadsMap.end()) {
            load = loadIt->second;
        } else {
            serviceFinder->serverLoadsMap[serverConnId] = 0;
        }
        if (load < currentLoad) {
            currentLoad = load;
            handleServerConnId = serverConnId;
        }
        
    }
    if (handleServerConnId.empty()) {
        return nullptr;
    }
    auto serverWsIt = serviceFinder->connIdWsMap.find(handleServerConnId); //已经失效
    if (serverWsIt == serviceFinder->connIdWsMap.end()) {
        return nullptr;
    }
    serviceFinder->serverLoadsMap[handleServerConnId] = currentLoad + 1;
    perSocketData->serverConnId = handleServerConnId;
    return serverWsIt->second;
}

void queueDropedMessage(const std::string& connId, const std::string_view message) {
    auto messageIt = serviceFinder->serverQueueMessagesMap.find(connId);
    std::string messageStr(message.data(), message.size());
    if (messageIt == serviceFinder->serverQueueMessagesMap.end()) {
        std::shared_ptr<std::queue<std::string>> messages = std::make_shared<std::queue<std::string>>();
        messages->push(messageStr);
        serviceFinder->serverQueueMessagesMap[connId] = messages;
    } else {
        std::shared_ptr<std::queue<std::string>> messages = messageIt->second;
        messages->push(messageStr);
        serviceFinder->serverQueueMessagesMap[connId] = messages;
    }
}


template <bool SSL, typename UserData> void handleMessage(uWS::WebSocket<SSL, true, UserData> *ws, std::string_view message, uWS::OpCode opCode) {
    HwssSocketData* perSocketData = ws->getUserData();
    const std::string& connId = perSocketData->connId;
    if (perSocketData->role == hwss::Role_Client) {
        uWS::WebSocket<SSL, true, UserData> *serverWs = ( uWS::WebSocket<SSL, true, UserData> *)findServerWs(perSocketData);
        if (serverWs == nullptr) {
            ws->end(1013, "find none handle server for app, retry later");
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
                std::string_view packMessage(packJson, len);
                auto status = serverWs->send(packMessage, uWS::OpCode::TEXT);
                if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                    HwssSocketData* serverPerSocketData = serverWs->getUserData();
                    const std::string& connId = serverPerSocketData->connId;
                    queueDropedMessage(connId, packMessage);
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
                std::string_view packMessage(packJson, len);
                auto status = serverWs->send(packMessage, uWS::OpCode::TEXT);
                if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                    HwssSocketData* serverPerSocketData = serverWs->getUserData();
                    const std::string& connId = serverPerSocketData->connId;
                    queueDropedMessage(connId, packMessage);
                }
                free((void *)packJson);
            }
            
            yyjson_mut_doc_free(serverDoc);
        }
    } else if (perSocketData->role == hwss::Role_Admin) {
        if(opCode == uWS::OpCode::TEXT) {
            if (message == "PING") {
                ws->send("PONG", uWS::OpCode::TEXT);
                return;
            }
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
            
            std::string connIdStr = std::string(yyjson_get_str(connId), yyjson_get_len(connId));
            std::string actionStr = std::string(yyjson_get_str(action), yyjson_get_len(action));
            uWS::WebSocket<SSL, true, UserData> *clientWs = ( uWS::WebSocket<SSL, true, UserData> *)findClientWs(connIdStr);
            if (clientWs == nullptr) {
                yyjson_doc_free(doc);
                return;
            }
            
            if (actionStr == "textMsg") {
                std::string_view message(yyjson_get_str(msg), yyjson_get_len(msg));
                clientWs->send(message, uWS::OpCode::TEXT);
            } else if (actionStr == "binaryMsg") {
                std::string buffer(message.size() + 64, '\n');
                unsigned char *in = (unsigned char *)message.data();
                unsigned char *out = (unsigned char *)buffer.c_str();
                size_t base64Len = tb64dec(in, message.size(), out);
                if (base64Len == 0) {
                    std::cerr << perSocketData->appId << " send data invalid base64 binary" <<std::endl;
                    return;
                }
                buffer.resize(base64Len);
                std::string_view message(message.data(), message.size());
                clientWs->send(message, uWS::OpCode::BINARY);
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
    const std::string& connId = perSocketData->connId;
    auto queueMessagesIt = serviceFinder->serverQueueMessagesMap.find(connId);
    if (queueMessagesIt == serviceFinder->serverQueueMessagesMap.end()) {
        return;
    }
    std::shared_ptr<std::queue<std::string>> messages = queueMessagesIt->second;
    while (!messages->empty()) {
        const std::string&  message = messages->front();
        auto status = ws->send(message, uWS::OpCode::TEXT);
        if (status ==  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
            break;
        }
        messages->pop();
    }
}

template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws) {
    const HwssSocketData* perSocketData = ws->getUserData();
    const std::string& connId = perSocketData->connId;

    serviceFinder->connIdWsMap.erase(connId);
    if (perSocketData->role == hwss::Role_Admin) {
        serviceFinder->serverQueueMessagesMap.erase(connId);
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
    }
}


// wss协议，ssl连接
void runWssApp() {
    auto app = uWS::SSLApp({
        .key_file_name = config->getKeyFileName().c_str(),
        .cert_file_name = config->getCertFileName().c_str(),
        .passphrase = config->getPassphrase().c_str()
    });
    app.ws<HwssSocketData>("/wsg", {
        .compression = uWS::CompressOptions(uWS::SHARED_COMPRESSOR | uWS::SHARED_DECOMPRESSOR),
        .idleTimeout = 120,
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

// 两个不同的入口，处理逻辑相同，通过模板抽取相同处理逻辑。
void runWsApp() {
    auto app = uWS::App({
        /* There are example certificates in uWebSockets.js repo */
        .key_file_name = "",
        .cert_file_name = "",
        .passphrase = ""
    });
    app.ws<HwssSocketData>("/st", {
        /* Settings */
        .compression = uWS::CompressOptions(uWS::DEDICATED_COMPRESSOR_4KB | uWS::DEDICATED_DECOMPRESSOR),
        .maxBackpressure = 1024 * 1024,
        .idleTimeout = 120,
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

template <const bool SSL> void runApp() {
    
    auto app = uWS::CachingApp<true>({
        .key_file_name = config->getKeyFileName().c_str(),
        .cert_file_name = config->getCertFileName().c_str(),
        .passphrase = config->getPassphrase().c_str()
    });
    app.ws<HwssSocketData>("/*", {
        /* Settings */
        .compression = uWS::CompressOptions(uWS::DEDICATED_COMPRESSOR_4KB | uWS::DEDICATED_DECOMPRESSOR),
        .maxPayloadLength = 100 * 1024 * 1024,
        .idleTimeout = 16,
        .maxBackpressure = 100 * 1024 * 1024,
        .closeOnBackpressureLimit = false,
        .resetIdleTimeoutOnSend = false,
        .sendPingsAutomatically = true,
        /* Handlers */
        .upgrade = nullptr,
        .open = [](auto */*ws*/) {
            /* Open event here, you may access ws->getUserData() which points to a PerSocketData struct */

        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
            /* This is the opposite of what you probably want; compress if message is LARGER than 16 kb
             * the reason we do the opposite here; compress if SMALLER than 16 kb is to allow for
             * benchmarking of large message sending without compression */
            ws->send(message, opCode, message.length() < 16 * 1024);
        },
        .dropped = [](auto */*ws*/, std::string_view /*message*/, uWS::OpCode /*opCode*/) {
            /* A message was dropped due to set maxBackpressure and closeOnBackpressureLimit limit */
        },
        .drain = [](auto */*ws*/) {
            /* Check ws->getBufferedAmount() here */
        },
        .ping = [](auto */*ws*/, std::string_view) {
            /* Not implemented yet */
        },
        .pong = [](auto */*ws*/, std::string_view) {
            /* Not implemented yet */
        },
        .close = [](auto */*ws*/, int /*code*/, std::string_view /*message*/) {
            /* You may access ws->getUserData() here */
        }
    }).listen(9001, [](auto *listen_socket) {
        if (listen_socket) {
            std::cout << "Listening on port " << 9001 << std::endl;
        }
    }).run();
    
}




int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("hwss server usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    
    std::srand((int)time(NULL));
    
    std::vector<std::string> love;

    FLAGS_config_file = "/Users/efurture/hwssgit/hwss/hwss_config.json";

    std::cout << "config file: " << FLAGS_config_file << std::endl;
    auto configFileName = FLAGS_config_file;
    auto configFileJson = hwss::util::FileUtil::readFile(configFileName);
    if (configFileJson->empty()) {
        std::cout << "file: " + configFileName << " not exist " << std::endl;
        return 0;
    }
    configFinder = std::make_shared<hwss::config::ConfigFinder>();
    serviceFinder =std::make_shared<hwss::ServiceFinder>();
    globalConfig = std::make_shared<hwss::config::Config>();
    try {
        nlohmann::json configJson = nlohmann::json::parse(*configFileJson, nullptr, true);
        if (!hwssParseConfig(configJson, globalConfig, configFinder)) {
            std::cout << "parse " + configFileName + " failed" << std::endl;
            return 0;
        }
        config = globalConfig.get();
        std::cout << globalConfig->getHwssId() << " use protocol " << globalConfig->getProtocol() << " at port " << globalConfig->getPort() << std::endl;
    } catch(nlohmann::json::type_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    } catch(nlohmann::json::parse_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    }
    std::cout << hwss::util::UUIDUtil::genUUID() << std::endl;
    std::cout << hwss::util::UUIDUtil::genUUID() << std::endl;

    
    if (globalConfig->getProtocol() == "wss") {
        runWssApp();
    } else {
        runWsApp();
    }
   
    gflags::ShutDownCommandLineFlags();
    return 0;
}
