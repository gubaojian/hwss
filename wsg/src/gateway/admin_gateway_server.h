

#ifndef admin_gateway_server_h
#define admin_gateway_server_h

#include "gateway_common.h"


using namespace wsg::gateway;

namespace wsg {
     namespace gateway {

        //second clock time
        int64_t gatewayAdminSecondClockTime; //will update by client gateway every second.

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
                        messageQueue->push_back(wsgMessage);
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
                    messageQueue->push_back(wsgMessage);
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
                            auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgId());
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
                    std::shared_ptr<std::deque<WsgMessage>> messages = perSocketData->messageQueue;
                    if (messages == nullptr) {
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
                        for (int i=0; i<batchSize; i++) {
                            auto sourceMessage = messages->at(i);
                            uWS::uWSMessage uMessage{*sourceMessage.msg, sourceMessage.opCode};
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
                        std::cout << "admin queue size drain " << messages->size() << std::endl;
                    }
                    if (messages->empty()) {
                        messages->shrink_to_fit();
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

               
                template <bool SSL, typename UserData> void handleQueryConn(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    std::string connId = to_string(req->getQuery("connId"));
                    std::string queryConnPwd = to_string(req->getQuery("queryConnPwd"));

                    bool authSuccess = false;

                    if(queryConnPwd == globalConfig->getDiagnosticToolPwd()){
                        authSuccess = true;
                    }

                    //支持查询client等角色端连接信息
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData> *wsConn = nullptr;

                    if (authSuccess) {
                        auto serverIt = adminFinderService->serverConnIdWsMap.find(connId);

                        if (serverIt != adminFinderService->serverConnIdWsMap.end()) {
                            wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgAdminSocketData>*)serverIt->second;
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
                        wsg::gateway::WsgAdminSocketData* wsgData = (wsg::gateway::WsgAdminSocketData*)wsConn->getUserData();
                        os << "连接详细信息<br/>" << std::endl;
                        os << "角色: " << role_to_string(wsgData->role) << "<br/>"<< std::endl;
                        os << "appId: " << wsgData->appId << "<br/>"<< std::endl;
                        os << "connId: " << wsgData->connId << "<br/>"<< std::endl;
                        os << "发送数量: " << wsgData->inMessageCount << "<br/>"<< std::endl;
                        os << "接收数量: " << wsgData->outMessageCount << "<br/>"<< std::endl;
                        os << "连接时长: " << ((wsg::gateway::gatewayAdminSecondClockTime - wsgData->connectTime)/1000)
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
                        //os << "处理服务器: " << wsgData->serverConnId << "<br/>"<< std::endl;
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
                        os << "server连接数量: " << adminFinderService->serverConnIdWsMap.size() << " <br/>" << std::endl;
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
                        if (wsgDebug) {
                            std::cout << "update admin gateway system clock time " << clockTime << std::endl;
                        }
                        wsg::gateway::gatewayAdminSecondClockTime =  clockTime;
                    },
                    50 + std::rand()%950, 1*1000);  //1s更新一次。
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
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticAdminConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConn<true, WsgAdminSocketData>(res, req);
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

                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });

#ifndef _WIN32
                    //admin 连接数量不会太多，主要追求吞吐量，大buffer适合高频率消息。
                    app.preOpen([](struct us_socket_context_t *context, LIBUS_SOCKET_DESCRIPTOR fd) -> LIBUS_SOCKET_DESCRIPTOR {
                        int send_buf_size = 2*1024*1024;
                        int recv_buf_size = 2*1024*1024;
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

                    app.get("/diagnosticAdminConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConn<false, WsgAdminSocketData>(res, req);
                    });
                    app.ws<WsgAdminSocketData>("/admin", {
                        /* Settings */
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxPayloadLength = 32 * 1024,
                        .maxBackpressure = 4*1024 * 1024,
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
               template <bool SSL, typename UserData> void handlePostMessage(const std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                    auto& appId = *(forwardToAdminMessage->appId);
                    auto findServerIt = adminFinderService->appIdHandleServersMap.find(appId);
                    if (findServerIt == adminFinderService->appIdHandleServersMap.end()) {
                        return;
                    }
                    auto& handleServerConnIds = findServerIt->second;
                    if (handleServerConnIds->empty()) {
                        return;
                    }
                    //暂时按取模来处理。
                    size_t index = forwardToAdminMessage->connIdHash % handleServerConnIds->size();
                    const std::string& adminConnId = handleServerConnIds->at(index);
                    const auto it = adminFinderService->serverConnIdWsMap.find(adminConnId);
                    if (it == adminFinderService->serverConnIdWsMap.end()) {
                        return;
                    }
                    auto* adminWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                    sendMessageByQueue(adminWs, forwardToAdminMessage->message, uWS::OpCode::BINARY);
               }
            public:
               void postMessage(const std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                   if (runWssProtocol) {
                      if (loop) {
                        loop->defer([this, forwardToAdminMessage] {
                            handlePostMessage<true, WsgAdminSocketData>(forwardToAdminMessage);
                        });
                      }
                   } else {
                      if (loop) {
                        loop->defer([this, forwardToAdminMessage] {
                            handlePostMessage<false, WsgAdminSocketData>(forwardToAdminMessage);
                        });
                      }
                   }
               }
            private:
               bool runWssProtocol = false;
               std::hash<std::string> stringHash;
               std::shared_ptr<wsg::gateway::AdminFinderService> adminFinderService;
               uWS::Loop *loop = nullptr;
        };

  }
}

#endif