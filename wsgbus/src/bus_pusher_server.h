#ifndef wsg_bus_pusher_server_h
#define wsg_bus_pusher_server_h

#include "App.h"
#include "wsgbus.h"

extern std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;
extern std::shared_ptr<wsg::bus::config::Config> globalConfig;

/**
 * @brief 向wsgbus推送消息，路由到wsg的节点。
 */
namespace wsg {
    namespace bus {
        namespace pusher {
            namespace server {

                
    struct ServiceFinder {
        //only pusher connId ws map
        std::unordered_map<std::string, void*> pusherConnIdWsMap;
        //clock time
        int64_t clockTime;
    };
    
    std::shared_ptr<ServiceFinder> serviceFinder;   
    simdjson::ondemand::parser jsonParser; 
    const std::shared_ptr<std::string> fromPusherSource = std::make_shared<std::string>("fromBusPusher");
    
    struct WsgMessage { //缓存的message。
        std::string msg;    //消息内容
        uWS::OpCode opCode; //消息格式
    };
    /**
     * custom socket data on per socket
     */
    struct WsgSocketData {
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
        std::string serverConnId;
        std::shared_ptr<std::queue<WsgMessage>> messageQueue = nullptr;
    };

 

template <bool SSL> static void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
    res->writeStatus(msg);
    res->end(msg, true);
}

static inline std::string to_string(const std::string_view& str) {
    return std::string(str.data(), str.size());
}

static std::string formatDateTime(int64_t timeSinceEpo) {
    auto timePoint = std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>(std::chrono::milliseconds(timeSinceEpo + 28800000L));
    auto time =  std::chrono::system_clock::to_time_t(timePoint);
    std::tm tm = *std::localtime(&time);
    auto formatTime = std::put_time(&tm, "%Y-%m-%d %H:%M:%S %Z");
    std::stringstream ss;
    ss << formatTime;
    return ss.str();
}



template <bool SSL> static void handleUpgrade(uWS::HttpResponse<SSL> *res,
                                        uWS::HttpRequest* req,
                                        auto *context) {
    auto role = req->getQuery("role");
    if (role == "pusher") {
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
            .role = Role_Pusher,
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




template <bool SSL, typename UserData> static void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
    WsgSocketData* perSocketData = ws->getUserData();
    perSocketData->connectTime = serviceFinder->clockTime;
    const std::string& connId = perSocketData->connId;
    if (perSocketData->role == Role_Pusher) {
        if (wsgBusDebug) {
            std::cout << "pusher connect open " << connId << std::endl; 
        }
        serviceFinder->pusherConnIdWsMap[connId] = ws;
    }

}

std::shared_ptr<std::queue<WsgMessage>> static queueMessage(WsgSocketData* perSocketData,
    const std::string_view& message,
    const uWS::OpCode& opCode) {
    std::shared_ptr<std::queue<WsgMessage>> messageQueue = perSocketData->messageQueue;
    WsgMessage WsgMessage = {std::string(message.data(), message.size()), opCode};
    if (messageQueue == nullptr) {
         messageQueue = std::make_shared<std::queue<wsg::bus::pusher::server::WsgMessage>>();
         perSocketData->messageQueue = messageQueue;
    }
    messageQueue->push(WsgMessage);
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
            yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "busId", globalConfig->getBusId().data(),
                                   globalConfig->getBusId().size());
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

template <bool SSL, typename UserData> static void handleMessage(uWS::WebSocket<SSL, true, UserData> *ws,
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
    if (perSocketData->inMessageCountClockTime != serviceFinder->clockTime) {
        perSocketData->inMessageCountPerSeconds = 0;
        perSocketData->inMessageCountClockTime = serviceFinder->clockTime;
    }
    perSocketData->inMessageCountPerSeconds += 1;
    perSocketData->inMessageCount++;


    //看一下是否内置命令
    if (handleHelpCmd(ws, message, opCode)) {
        return;
    }

    if (perSocketData->role == Role_Pusher) {
        //数据是 JSON，但放到二进制字段中，减少编解码验证效率
        if(opCode == uWS::OpCode::TEXT
              || opCode == uWS::OpCode::BINARY) {
            simdjson::ondemand::document  doc;
            simdjson::padded_string paddedJson = simdjson::padded_string(message);
            auto error = jsonParser.iterate(paddedJson).get(doc);
            if (error) {
                if (wsgBusDebug) {
                   std::cout << perSocketData->appId << "pusher send wrong format message" << std::endl;
                }
                return;
            }
            auto wsgId = doc["wsgId"].get_string();
            if (wsgId.error()) {
                std::cout << perSocketData->appId << "pusher send wrong format message, missing wsgId" << std::endl;
                return;
            }
            
            std::shared_ptr<std::string> toWsgId = std::make_shared<std::string>(wsgId.value().data(), wsgId.value().size());
            auto findIt = configFinder->wsgIdSlotsMap.find(*toWsgId);
            if (findIt == configFinder->wsgIdSlotsMap.end()) {
                return;
            }
            std::shared_ptr<std::string> routeMessage = std::make_shared<std::string>(message);
            if (findIt->second.getIsWssProtocol()) {
                routeMessageToWssGatewayManager(routeMessage, toWsgId, fromPusherSource);
            } else {
                routeMessageToWsGatewayManager(routeMessage, toWsgId, fromPusherSource);
            }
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
template <bool SSL, typename UserData> static void handlePing(uWS::WebSocket<SSL, true, UserData> *ws,
                                                          const std::string_view& message){
    WsgSocketData* perSocketData = ws->getUserData();
    perSocketData->receivePingTime = serviceFinder->clockTime;
}

template <bool SSL, typename UserData> static void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
    WsgSocketData* perSocketData = ws->getUserData();
    std::shared_ptr<std::queue<WsgMessage>> messages = perSocketData->messageQueue;
    if (messages == nullptr) {
        return;
    }
    if (wsgBusDebug) {
        std::cout << "queue size " << messages->size() << " connId " << perSocketData->connId
        << " role " << role_to_string(perSocketData->role) << std::endl;
    }

    while (!messages->empty()) {
        const WsgMessage&  message = messages->front();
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
    if (wsgBusDebug) {
        std::cout << "queue size drop end " << messages->size() << std::endl;
    }
    if (messages->empty()) {
        perSocketData->messageQueue = nullptr;
    }
}


template <bool SSL, typename UserData> static void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
    WsgSocketData* perSocketData = ws->getUserData();  //send close event. for client
    const std::string& connId = perSocketData->connId;
    if (wsgBusDebug) {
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
    
    if (perSocketData->role == Role_Pusher) {
        serviceFinder->pusherConnIdWsMap.erase(connId);
    }
}


template <bool SSL, typename UserData> static void handleRestfulSendMsg(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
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
                simdjson::ondemand::document  doc;
                simdjson::padded_string paddedJson = simdjson::padded_string(json);
                auto error = jsonParser.iterate(paddedJson).get(doc);
                if (error) {
                    res->writeHeader("Connection", "keep-alive");
                    res->end("{\"success\":false,\"code\":-11,\"msg\":\"restful api post data not in json format\"}");
                    return;
                }
                auto wsgId = doc["wsgId"].get_string();
                if (wsgId.error()) {
                    res->writeHeader("Connection", "keep-alive");
                    res->end("{\"success\":false,\"code\":-11,\"msg\":\"restful api send wrong format message, missing wsgId\"}");
                    return;
                }
                    
                std::shared_ptr<std::string> toWsgId = std::make_shared<std::string>(wsgId.value().data(), wsgId.value().size());
                auto findIt = configFinder->wsgIdSlotsMap.find(*toWsgId);
                if (findIt == configFinder->wsgIdSlotsMap.end()) {
                    return;
                }
                std::shared_ptr<std::string> routeMessage = body;
                if (findIt->second.getConnectUrl().starts_with("wss")) {
                    routeMessageToWssGatewayManager(routeMessage, toWsgId, fromPusherSource);
                } else {
                    routeMessageToWsGatewayManager(routeMessage, toWsgId, fromPusherSource);
                }
                res->writeHeader("Connection", "keep-alive");
                res->end("{\"success\":true,\"code\":0,\"msg\":\"send success\"}");
            }
        });
        res->onAborted([]() {});
}

template <bool SSL, typename UserData> static void handleQueryConn(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
    std::string connId = to_string(req->getQuery("connId"));
    std::string queryConnPwd = to_string(req->getQuery("queryConnPwd"));
    
    bool authSuccess = false;
    
    if(queryConnPwd == globalConfig->getQueryConnPwd()) {
        authSuccess = true;
    }
   
    //支持查询client等角色端连接信息
    uWS::WebSocket<SSL, true, wsg::bus::pusher::server::WsgSocketData> *wsConn = nullptr;
    
    if (authSuccess) {
        auto pusherIt = serviceFinder->pusherConnIdWsMap.find(connId);
        
        if (pusherIt != serviceFinder->pusherConnIdWsMap.end()) {
            wsConn = (uWS::WebSocket<SSL, true, wsg::bus::pusher::server::WsgSocketData>*)pusherIt->second;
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
        wsg::bus::pusher::server::WsgSocketData* wsgData = (wsg::bus::pusher::server::WsgSocketData*)wsConn->getUserData();
        os << "连接详细信息<br/>" << std::endl;
        os << "角色: " << role_to_string(wsgData->role) << "<br/>"<< std::endl;
        os << "appId: " << wsgData->appId << "<br/>"<< std::endl;
        os << "connId: " << wsgData->connId << "<br/>"<< std::endl;
        os << "发送数量: " << wsgData->inMessageCount << "<br/>"<< std::endl;
        os << "接收数量: " << wsgData->outMessageCount << "<br/>"<< std::endl;
        os << "连接时长: " << ((serviceFinder->clockTime - wsgData->connectTime)/1000)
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
        os << "pusher连接数量: " << serviceFinder->pusherConnIdWsMap.size() << " <br/>" << std::endl;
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
 * @brief  router 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
 * @tparam SSL 
 * @tparam UserData 
 */
template <bool SSL, typename UserData> static void startPingForPusherTimer() {
    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
    struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
    us_timer_set(delayTimer, [](struct us_timer_t *t) {
        if (wsgBusDebug) {
            if (!serviceFinder->pusherConnIdWsMap.empty()) {
                std::cout << "ping keep alive for bus pushers " << serviceFinder->pusherConnIdWsMap.size() << std::endl;
            }
        }
        for (auto it = serviceFinder->pusherConnIdWsMap.begin(); it != serviceFinder->pusherConnIdWsMap.end(); it++) {
            uWS::WebSocket<SSL, true, UserData> *pusherWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
            pusherWs->send("",  uWS::OpCode::PING);
        }
        startPingForPusherTimer<SSL, WsgSocketData>();
        us_timer_close(t);
    },
    (15 + std::rand()%15)*1000, 0);  //保活30s一次。          
}



/**
 * @brief  更新timer信息
 * @tparam SSL
 * @tparam UserData
 */
template <bool SSL, typename UserData> static void startUpdateClockTimeTimer() {
    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
    struct us_timer_t *delayTimer = us_create_timer(loop, 0, 0);
    us_timer_set(delayTimer, [](struct us_timer_t *t) {
        serviceFinder->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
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


// wss协议，ssl连接
void runWssApp() {
    serviceFinder = std::make_shared<wsg::bus::pusher::server::ServiceFinder>();
    startPingForPusherTimer<true, WsgSocketData>();
    startUpdateClockTimeTimer<true, WsgSocketData>();
    trimHeapMemoryTimeTimer<true, WsgSocketData>();
    serviceFinder->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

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
    }).ws<WsgSocketData>("/wsgbus", {
        .compression = uWS::DISABLED,
        .idleTimeout = 60,
        .maxBackpressure = 512 * 1024,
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
            std::cout << "WsgBus Server Start Success, bus pusher can connect by url: wss:://127.0.0.1:"
            << globalConfig->getPort() << "/wsgbus" << std::endl;
        } else {
            std::cout << "WsgBus Server Start Failed On port " << globalConfig->getPort() << std::endl;
        }
    }).run();
}

//ws协议，非ssl连接
void runWsApp() {
    serviceFinder = std::make_shared<wsg::bus::pusher::server::ServiceFinder>();
    startPingForPusherTimer<false, WsgSocketData>();
    startUpdateClockTimeTimer<false, WsgSocketData>();
    trimHeapMemoryTimeTimer<false, WsgSocketData>();
    serviceFinder->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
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
    }).ws<WsgSocketData>("/wsgbus", {
        /* Settings */
        .compression = uWS::DISABLED,
        .idleTimeout = 60,
        .maxBackpressure = 512 * 1024,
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
            std::cout << "WsgBus Server Start Success, bus pusher can connect by url: ws:://127.0.0.1:"
            << globalConfig->getPort() << "/wsgbus" << std::endl;
        } else {
            std::cout << "WsgBus Server Start Failed On port " << globalConfig->getPort() << std::endl;
        }
    }).run();
}


            }
        } 
    }
}


#endif /* bus_pusher_server.h */
