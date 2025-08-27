
#ifndef client_gateway_server_h
#define client_gateway_server_h

#include "gateway_common.h"
#include "string_view_in_block.h"

#ifdef __GLIBC__
 #include <malloc.h>
#endif



using namespace wsg::gateway;

namespace wsg {
    namespace gateway {

        //second clock time
        int64_t gatewayClientSecondClockTime; //will update by client gateway every second.

        struct WsgClientQueueMessage { //缓存的message。
            StringViewInBlock block;    //消息内容, 消息可能是块的一部分
            uWS::OpCode opCode; //消息格式
        };

        /**
         * custom socket data on per socket
         */
        struct WsgClientSocketData {
            uint8_t role;
            uint8_t proto_version; //通信协议版本
            int64_t inMessageCount = 0;
            int64_t outMessageCount = 0;
            int64_t connectTime = 0; //连接时间
            int32_t inMessageCountPerSeconds = 0; //每秒钟消息数量
            int64_t inMessageCountClockTime = 0; //每秒钟消息数量
            int64_t receivePingTime = 0;
            std::shared_ptr<std::string> appId;
            std::string connId;
            std::string uid;
            size_t connIdHash;
            std::shared_ptr<std::deque<WsgClientQueueMessage>> messageQueue = nullptr;
        };



         struct ClientFinderService {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;    
            //清理无效无消息的连接，仅针对appId和appToken能频繁创建连接，需要发消一个息认证的连接。
            // jwt指定conId方式通过服务端颁发jwtToken无需处理。
            std::queue<std::string> checkBadClientConnsQueue;
        };  

        class ClientGatewayServer {
            private:
                template <bool SSL> void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
                    if constexpr (wsgDebug) {
                        std::cout <<"failedUpgrade" << msg << std::endl;
                    }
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


                /**
                 * glic内存分配有缓存，程序释放了内存，但glibc缓存了，未归还给系统，
                 * 定期trim一次，5分钟一次，把缓存内存归还给系统。
                 **/
                void wsgTrimHeapMemory() {
                    #ifdef __GLIBC__
                        malloc_trim(0);
                    #endif
                }

                inline void* findClientWs(const std::string& connId) const {
                    auto clientWsIt = clientFinderService->clientConnIdWsMap.find(connId);
                    if (clientWsIt != clientFinderService->clientConnIdWsMap.end()) {
                        return clientWsIt->second;
                    }
                    return nullptr;
                }

                /**
                 * 仅清理通过appId和appToken连接的,  这种方式连接6分钟内要发送认证消息
                 * 通过jwt认证的无需处理。
                 */
                template <bool SSL> void cleanBadClientConn() {
                    while (!clientFinderService->checkBadClientConnsQueue.empty()) {
                        auto& connId = clientFinderService->checkBadClientConnsQueue.front();
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *)findClientWs(connId);

                        //连接已断开
                        if (clientWs == nullptr) {
                            clientFinderService->checkBadClientConnsQueue.pop();
                            continue;;
                        }

                        //已经发过消息认证过,无需再检查处理
                        WsgClientSocketData* perSocketData = clientWs->getUserData();
                        if (perSocketData->inMessageCount > 0) {
                            clientFinderService->checkBadClientConnsQueue.pop();
                            continue;
                        }

                        //连接数量少时,清理超过6分钟无任何消息的连接
                        if (clientFinderService->clientConnIdWsMap.size() < globalConfig->getClientGatewayMaxConnNum()) {
                            if (perSocketData->connectTime <= 0) {
                                break;
                            }
                            int64_t stayTime = gatewayClientSecondClockTime - perSocketData->connectTime;
                            if(stayTime >= 1000L*60*6) { //超过6分钟，无消息发送，自动关闭。
                            clientFinderService->checkBadClientConnsQueue.pop();
                            clientWs->end(1000, "close by bad conn check");
                            continue;
                            }
                            break;
                        }

                        //连接数量多时，清理最先创建的无效的连接
                        clientWs->end(1000, "close by bad conn check");
                        clientFinderService->checkBadClientConnsQueue.pop();
                    }

                    //队列数量多时，针对异常中间连接频繁创建断开，强制清理最先创建的无效的连接
                    while (clientFinderService->checkBadClientConnsQueue.size() > globalConfig->getClientGatewayMaxConnNum()) {
                        auto& connId = clientFinderService->checkBadClientConnsQueue.front();
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *)findClientWs(connId);

                        //连接已断开
                        if (clientWs == nullptr) {
                            clientFinderService->checkBadClientConnsQueue.pop();
                            continue;;
                        }

                        WsgClientSocketData* perSocketData = clientWs->getUserData();
                        if (perSocketData->inMessageCount > 0) {
                            clientFinderService->checkBadClientConnsQueue.pop();
                            continue;
                        }

                        clientWs->end(1000, "close by bad conn check");
                        clientFinderService->checkBadClientConnsQueue.pop();
                    }
                }


                template <bool SSL> void handleUpgrade(uWS::HttpResponse<SSL> *res,
                                                        uWS::HttpRequest* req,
                                                        auto *context) {
                    auto role = req->getQuery("role");
                    if (role == "client") {
                        auto appId = to_string(req->getQuery("appId"));
                        auto appSecret = to_string(req->getQuery("appSecret"));
                        auto jwtToken = to_string(req->getQuery("jwtToken"));

                        if (clientIpWhitelist.hasWhiteList()) {
                            auto ip = getRemoteIp(res, req);
                            if (!clientIpWhitelist.inWhiteList(ip)) {
                                failedUpgrade(res, "400 Bad Request ip not in whitelist");
                                return;
                            }
                        }

                        if (appId.empty()) {
                            failedUpgrade(res, "400 Bad Request missing appId or appSecret for client role");
                            return;
                        }

                        if (appSecret.empty()) {
                            failedUpgrade(res, "400 Bad Request missing appId or appSecret for client role");
                            return;
                        }

                        if (jwtToken.empty()) {
                            failedUpgrade(res, "400 Bad Request missing appId or appSecret or jwtToken for client role");
                            return;
                        }

                       auto it = configFinder->appIdClientsMap.find(appId);
                        if (it == configFinder->appIdClientsMap.end()) {
                            failedUpgrade(res, "400 Bad Request not exist appId or appSecret for client role");
                            return;
                        }
                        bool authAppSecretSuccess = false;
                        if (it->second.getAppId() == appId && it->second.getAppSecret() == appSecret) {
                            authAppSecretSuccess = true;
                        }
                        if (!authAppSecretSuccess) {
                            failedUpgrade(res, "400 Bad Request appId or appToken check failed for client role");
                            return;
                        }

                        bool authJwtSuccess = false;
                        std::string connId;
                        std::string uid;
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
                                for(auto it = playload.begin(); it != playload.end(); ++it) {
                                    if (it->first == "exp" || it->first == "iat") {
                                        continue;
                                    }
                                    if (it->first == "connId") {
                                        connId = it->second.to_str();
                                    }
                                    if (it->first == "uid") {
                                        uid = it->second.to_str();
                                    }
                                    verifier = verifier.with_claim(it->first, jwt::claim(it->second));
                                }
                                std::error_code ec;
                                verifier.verify(decoded, ec);
                                if (!ec) {
                                    authJwtSuccess = true;
                                }
                            }
                        }
                        if (!authJwtSuccess) {
                            failedUpgrade(res, "400 Bad Request jwt check failed for client role");
                            return;
                        }
                        if (connId.empty()) {
                            failedUpgrade(res, "400 Bad Request jwt connId missing for client role");
                            return;
                        }
                        if (connId.find('"') != std::string::npos || connId.size() > 96) {
                            failedUpgrade(res, "connId is illegal, should only contain number or letters");
                            return;
                        }
                        uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *clientWs = ( uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *)findClientWs(connId);
                        if (clientWs != nullptr) {
                            clientWs->end(1000, "close same connId when upgrade");
                        }

                        //超过连接数量时，先清理无效连接
                        if (globalConfig->getMutableClientGatewayMaxConnNum() < clientFinderService->clientConnIdWsMap.size()) {
                            cleanBadClientConn<SSL>();
                        }

                        //限制client端最大连接数量
                        if (globalConfig->getMutableClientGatewayMaxConnNum() < clientFinderService->clientConnIdWsMap.size()) {
                            failedUpgrade(res, "conn over max conn num limit");
                            return;
                        }

                        res->template upgrade<WsgClientSocketData>({
                            .role = wsg::gateway::Role_Client,
                            .proto_version = 0,
                            .appId = it->second.getShareAppId(),
                            .connId = connId,
                            .uid = uid,
                            .connIdHash = stringHash(connId)
                        },  req->getHeader("sec-websocket-key"),
                            req->getHeader("sec-websocket-protocol"),
                            req->getHeader("sec-websocket-extensions"),
                            context
                        );
                    } else {
                        failedUpgrade(res, "400 Bad Request missing role query parameter, or not support connect role for client gateway server");
                    }
                }


                template <bool SSL, typename UserData> void handleOpen(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgClientSocketData* perSocketData = ws->getUserData();
                    perSocketData->connectTime = gatewayClientSecondClockTime;
                    const std::string& connId = perSocketData->connId;
                    if (perSocketData->role == wsg::gateway::Role_Client) {
                        if (wsgDebug) {
                            std::cout << "client connect open " << connId << std::endl;
                        }
                        clientFinderService->clientConnIdWsMap[connId] = ws;
                        forwardOpenToAdmin(ws);
                    } else {
                        if (wsgDebug) {
                            std::cout << "client connect open unkown role " << connId << std::endl;
                        }
                    }

                }


                 template <bool SSL, typename UserData> void sendMessageByQueue(uWS::WebSocket<SSL, true, UserData> *clientWs,
                    const std::shared_ptr<std::string>& message,
                    const uWS::OpCode& opCode) {
                    WsgClientSocketData*  clientPerSocketData = clientWs->getUserData();
                    std::shared_ptr<std::deque<WsgClientQueueMessage>> messageQueue = clientPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列, 减少内存分配
                    if (messageQueue != nullptr && !messageQueue->empty()) {  //backpressure
                        wsg::gateway::WsgClientQueueMessage wsgMessage = {StringViewInBlock(message), opCode};
                        messageQueue->push_back(wsgMessage);
                        return;
                    }
                    //队列为空，直接发送
                    auto status = clientWs->send(*message, opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        ++clientPerSocketData->outMessageCount;
                        return;
                    }

                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgClientQueueMessage>>();
                        clientPerSocketData->messageQueue = messageQueue;
                    }
                    wsg::gateway::WsgClientQueueMessage wsgMessage = {StringViewInBlock(message), opCode};
                    messageQueue->push_back(wsgMessage);
                }

                template <bool SSL, typename UserData> void sendStringViewMessageByQueue(uWS::WebSocket<SSL, true, UserData> *clientWs,
                    const StringViewInBlock& stringViewMessage,
                    const uWS::OpCode& opCode) {
                    WsgClientSocketData*  clientPerSocketData = clientWs->getUserData();
                    std::shared_ptr<std::deque<WsgClientQueueMessage>> messageQueue = clientPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列
                    if (messageQueue != nullptr && !messageQueue->empty()) { //in backpressure
                        wsg::gateway::WsgClientQueueMessage wsgMessage = {stringViewMessage, opCode};
                        messageQueue->push_back(wsgMessage);
                        return;
                    }
                    //队列为空，直接发送
                    auto status = clientWs->send(stringViewMessage.messageView, opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        ++clientPerSocketData->outMessageCount;
                        return;
                    }

                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgClientQueueMessage>>();
                        clientPerSocketData->messageQueue = messageQueue;
                    }
                    wsg::gateway::WsgClientQueueMessage wsgMessage = {stringViewMessage, opCode};
                    messageQueue->push_back(wsgMessage);
                }

            template <bool SSL, typename UserData> void sendJsonStringViewMessageByQueue(uWS::WebSocket<SSL, true, UserData> *clientWs,
                    const std::string_view& stringViewMessage,
                    const uWS::OpCode& opCode) {
                    WsgClientSocketData*  clientPerSocketData = clientWs->getUserData();
                    std::shared_ptr<std::deque<WsgClientQueueMessage>> messageQueue = clientPerSocketData->messageQueue;

                    //队列是否已有消息。没消息直接发送，发送失败再如队列
                    if (messageQueue != nullptr && !messageQueue->empty()) { //in backpressure
                        wsg::gateway::WsgClientQueueMessage wsgMessage = {
                            StringViewInBlock(std::make_shared<std::string>(stringViewMessage)),
                            opCode
                        };
                        messageQueue->push_back(wsgMessage);
                        return;
                    }
                    //队列为空，直接发送
                    auto status = clientWs->send(stringViewMessage, opCode);
                    if (status !=  uWS::WebSocket<SSL, true, UserData>::SendStatus::DROPPED) {
                        ++clientPerSocketData->outMessageCount;
                        return;
                    }

                    //发送失败，进入队列
                    if (messageQueue == nullptr) {
                        messageQueue = std::make_shared<std::deque<wsg::gateway::WsgClientQueueMessage>>();
                        clientPerSocketData->messageQueue = messageQueue;
                    }
                    wsg::gateway::WsgClientQueueMessage wsgMessage = {
                        StringViewInBlock(std::make_shared<std::string>(stringViewMessage)),
                        opCode
                    };
                    messageQueue->push_back(wsgMessage);
                }

                template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {

                    if(opCode == uWS::OpCode::TEXT) {
                        if (message == "cmdQueryConnInfo") { //help for debug
                            WsgClientSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            const std::string& connId = perSocketData->connId;
                            auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId,
                                globalConfig->getWsgId(), clientGatewayPort);
                            auto status = ws->send(*packMessage, uWS::OpCode::TEXT);
                            WsgClientSocketData* clientPerSocketData = ws->getUserData();
                            ++clientPerSocketData->outMessageCount;
                            return true;
                        } else if (message == "PING") { //help for debug
                            WsgClientSocketData* perSocketData = ws->getUserData();
                            ++perSocketData->inMessageCount;
                            ws->send("PONG", uWS::OpCode::TEXT);
                            ++perSocketData->outMessageCount;
                            return true;
                        }
                    }
                    return false;
                }

                template <bool SSL, typename UserData> void forwardMessageToAdmin(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                        const std::string_view& message, const uWS::OpCode& opCode) {
                        WsgClientSocketData* perSocketData = ws->getUserData();
                        const std::string& connId = perSocketData->connId;
                        auto forwardMessage = std::make_shared<wsg::gateway::ForwardToAdminMessage>();
                        if(opCode == uWS::OpCode::TEXT) {
                            forwardMessage->message = jsonProtocolPacker.autoPackText(
                                    message,
                                    connId,
                                    globalConfig->getWsgId(),
                                    clientGatewayPort,
                                    perSocketData->uid
                                );
                        } else if(opCode == uWS::OpCode::BINARY) {
                            forwardMessage->message = jsonProtocolPacker.autoPackBinary(
                                 message,
                                 connId,
                                 globalConfig->getWsgId(),
                                 clientGatewayPort,
                                 perSocketData->uid
                            );
                        }
                        forwardMessage->appId = perSocketData->appId;
                        forwardMessage->connIdHash = perSocketData->connIdHash;
                        wsg::gateway::forward::forwardMessageToAdmin(forwardMessage);
                }

                template <bool SSL, typename UserData> void forwardOpenToAdmin(uWS::WebSocket<SSL, true, UserData> *ws) {
                        WsgClientSocketData* perSocketData = ws->getUserData();
                        const std::string& connId = perSocketData->connId;
                        auto forwardMessage = std::make_shared<wsg::gateway::ForwardToAdminMessage>();
                        forwardMessage->message = jsonProtocolPacker.jsonPackOnOpenEvent(connId,
                                globalConfig->getWsgId(),
                                clientGatewayPort,
                                perSocketData->uid
                            );
                        forwardMessage->appId = perSocketData->appId;
                        wsg::gateway::forward::forwardMessageToAdmin(forwardMessage);
                }

                template <bool SSL, typename UserData> void forwardCloseToAdmin(uWS::WebSocket<SSL, true, UserData> *ws) {
                        WsgClientSocketData* perSocketData = ws->getUserData();
                        const std::string& connId = perSocketData->connId;
                        auto forwardMessage = std::make_shared<wsg::gateway::ForwardToAdminMessage>();
                        forwardMessage->message = jsonProtocolPacker.jsonPackOnCloseEvent(connId,
                                globalConfig->getWsgId(),
                                clientGatewayPort,
                                perSocketData->uid
                            );
                        forwardMessage->appId = perSocketData->appId;
                        wsg::gateway::forward::forwardMessageToAdmin(forwardMessage);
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
                    WsgClientSocketData* perSocketData = ws->getUserData();

                    //统计发送速度
                    if (perSocketData->inMessageCountClockTime != gatewayClientSecondClockTime) {
                        perSocketData->inMessageCountPerSeconds = 0;
                        perSocketData->inMessageCountClockTime = gatewayClientSecondClockTime;
                    }
                    perSocketData->inMessageCountPerSeconds += 1;

                    //先判断client是否超过限制速度
                    if constexpr (enableClientRateLimitCheck) {
                        if (perSocketData->role == wsg::gateway::Role_Client) {
                            auto appIt = configFinder->appIdClientsMap.find(*(perSocketData->appId));
                            if (appIt != configFinder->appIdClientsMap.end()) {
                                if (appIt->second.getLimitRatePerSecond() > 0
                                    && appIt->second.getLimitRatePerSecond() < perSocketData->inMessageCountPerSeconds) {
                                        if (wsgDebug) {
                                            std::cout << perSocketData->connId << " send over limit rate "
                                            << perSocketData->inMessageCountPerSeconds << std::endl;
                                        }
                                        ++perSocketData->inMessageCount;
                                        //超过限制3-4倍，强制关闭连接
                                        if (appIt->second.getLimitRatePerSecond()*4 < perSocketData->inMessageCountPerSeconds) {
                                            ws->end(1000, "client send message over limit rate");
                                        }
                                        return;
                                    }
                            }
                        }
                    }

                    //看一下是否内置命令
                    if (handleHelpCmd(ws, message, opCode)) {
                        return;
                    }

                    ++perSocketData->inMessageCount;
                    if (perSocketData->role == wsg::gateway::Role_Client) {
                        forwardMessageToAdmin(ws, message, opCode);
                    }
                    /**
                    if (message.at(0) == '#') {
                        auto now = std::chrono::system_clock::now();
                        std::cout <<"time ms " << now.time_since_epoch().count() << std::endl;
                        std::cout <<"time " << std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() << std::endl;
                    } */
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
                    WsgClientSocketData* perSocketData = ws->getUserData();
                    perSocketData->receivePingTime = gatewayClientSecondClockTime;
                }


                template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
                    WsgClientSocketData* perSocketData = ws->getUserData();
                    const std::shared_ptr<std::deque<WsgClientQueueMessage>>& messages = perSocketData->messageQueue;
                    if (messages == nullptr) {
                        return;
                    }
                    if (wsgDebug) {
                        std::cout << "start drain queue size " << messages->size() << " connId " << perSocketData->connId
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
                            uWS::uWSMessage uMessage{messages->at(i).block.messageView, messages->at(i).opCode};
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
                        std::cout << "client queue size end drain " << messages->size() << std::endl;
                    }
                    if (messages->empty()) {
                        perSocketData->messageQueue = nullptr;
                    }
                }

                template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
                    WsgClientSocketData* perSocketData = ws->getUserData();  //send close event. for client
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
                    if (perSocketData->role == wsg::gateway::Role_Client) {
                        clientFinderService->clientConnIdWsMap.erase(connId);
                        forwardCloseToAdmin(ws);
                    } else {
                        if (wsgDebug) {
                            std::cout << "client gateway server unknown role handleClose" << connId << std::endl;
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
                    auto& html = wsg::html::clientQueryConnPageHtml();
                    res->end({html.data(), html.size()});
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

                    std::string connId = to_string(req->getQuery("connId"));
                    std::string diagnosticToolPwd = to_string(req->getQuery("diagnosticToolPwd"));

                    if(diagnosticToolPwd != globalConfig->getDiagnosticToolPwd()) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"diagnosticToolPwd not right\"}");
                        return;
                    }


                    //支持查询client等角色端连接信息
                    uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData> *wsConn = nullptr;
                    auto clientIt = clientFinderService->clientConnIdWsMap.find(connId);
                    if (clientIt != clientFinderService->clientConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, wsg::gateway::WsgClientSocketData>*)clientIt->second;
                    }

                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"conn not found\"}");
                        return;
                    }
                    wsg::gateway::WsgClientSocketData* wsgData = (wsg::gateway::WsgClientSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = *(wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((gatewayClientSecondClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = clientFinderService->clientConnIdWsMap.size();
                    json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                    json["connIp"] = wsConn->getRemoteAddressAsText();
                    json["bufferedAmount"] = wsConn->getBufferedAmount();
                     std::string response = json.dump(0);
                     res->writeHeader("content-type", "application/json; charset=utf-8");
                     res->end(response);
                }


                /**
                * @brief  更新timer信息
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void startUpdateClockTimeTimer() {
                    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(ClientGatewayServer*));
                    ClientGatewayServer* outerTarget  = (ClientGatewayServer* )us_timer_ext(delayTimer);
                    outerTarget = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(ClientGatewayServer*));
                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        ClientGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(ClientGatewayServer*));
                        auto clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                        if (wsgSystemClockDebug) {
                            std::cout << "client gateway update system clock time " << clockTime  << std::endl;
                        }
                        wsg::gateway::gatewayClientSecondClockTime = clockTime;
                    },
                    1000, 1*1000);  //1s更新一次。
                }



                /**
                * @brief  trim native memory, 10秒一次
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void trimHeapMemoryTimeTimer() {
                    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(ClientGatewayServer*));
                    ClientGatewayServer* outerTarget  = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(ClientGatewayServer*));
                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        ClientGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(ClientGatewayServer*));
                        target->wsgTrimHeapMemory();
                    },
                    5*60*1000, 5*60*1000);  //5分钟清理一次。
                }

                /**
                * @brief  清理无效连接
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void startCleanBadClientConnTimer() {
                    struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                    struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(ClientGatewayServer*));
                    ClientGatewayServer* outerTarget  = this;
                    memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(ClientGatewayServer*));
                    us_timer_set(delayTimer, [](struct us_timer_t *t) {
                        ClientGatewayServer* target;
                        memcpy(&target, us_timer_ext(t), sizeof(ClientGatewayServer*));
                        target->cleanBadClientConn<SSL>();
                    },
                    60*1000, 60*1000);  //1分钟清理一次。
                }

            private:
                    // wss协议，ssl连接
                void runWssApp() {
                    clientFinderService = std::make_shared<wsg::gateway::ClientFinderService>();
                    startUpdateClockTimeTimer<true, wsg::gateway::WsgClientSocketData>();
                    trimHeapMemoryTimeTimer<true, wsg::gateway::WsgClientSocketData>();
                    startCleanBadClientConnTimer<true, wsg::gateway::WsgClientSocketData>();
                    auto app = uWS::SSLApp({
                        .key_file_name = globalConfig->getClientGatewayKeyFileName().c_str(),
                        .cert_file_name = globalConfig->getClientGatewayCertFileName().c_str(),
                        .passphrase = globalConfig->getClientGatewayPassphrase().c_str(),
                    });
                    sslApp = &app;
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> wsg/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticClientConn.json", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConnJson<true, WsgClientSocketData>(res, req);
                    });
                    app.get("/diagnosticClientConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<true, WsgClientSocketData>(res, req);
                    });
                    app.ws<WsgClientSocketData>("/client", {
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxBackpressure = 1024 * 1024,
                        .maxPayloadLength = 16 * 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<true>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<true,WsgClientSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<true,WsgClientSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<true,WsgClientSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<true,WsgClientSocketData>(ws, message);
                        },
                        
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<true,WsgClientSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getClientGatewayPort(), [this](auto *listen_socket) {
                        loop = uWS::Loop::get();
                        if (listen_socket) {
                            std::cout << "client gateway server Start Success, connect by url: wss:://127.0.0.1:"
                            << globalConfig->getClientGatewayPort() << "/wsg" << std::endl;
                        } else {
                            std::cout << "client gateway server Start Failed On port " << globalConfig->getClientGatewayPort() << std::endl;
                        }
                    }).run();
                }

                //ws协议，非ssl连接
                void runWsApp() {
                    clientFinderService = std::make_shared<wsg::gateway::ClientFinderService>();
                    startUpdateClockTimeTimer<false,  wsg::gateway::WsgClientSocketData>();
                    trimHeapMemoryTimeTimer<false,     wsg::gateway::WsgClientSocketData>();
                    startCleanBadClientConnTimer<false,wsg::gateway::WsgClientSocketData>();
                    auto app = uWS::App({
                        /* There are example certificates in uWebSockets.js repo */
                        .key_file_name = "",
                        .cert_file_name = "",
                        .passphrase = ""
                    });
                    this->app = &app;
                    app.any("/*", [](auto *res, auto */*req*/) {
                        res->writeStatus("404 File Not Found");
                        res->end("<html><body><h1>File Not Found</h1><hr><i> client_gateway/0.0.1 Server</i></body></html>");
                    });
                    app.get("/diagnosticClientConn.json", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                       handleQueryConnJson<false, WsgClientSocketData>(res, req);
                   });
                    app.get("/diagnosticClientConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                        handleQueryConnHtml<false, WsgClientSocketData>(res, req);
                    });
                    app.ws<WsgClientSocketData>("/client", {
                        /* Settings */
                        .compression = uWS::DISABLED,
                        .idleTimeout = 60,
                        .maxPayloadLength = 16 * 1024,
                        .maxBackpressure = 1024 * 1024,
                        .closeOnBackpressureLimit = false,
                        .resetIdleTimeoutOnSend = true,
                        .sendPingsAutomatically = true,
                        /* Handlers */
                        .upgrade = [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req, auto *context) {
                            handleUpgrade<false>(res, req, context);
                        },
                        .open = [this](auto *ws) {
                            handleOpen<false,WsgClientSocketData>(ws);
                        },
                        .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                            handleMessage<false,WsgClientSocketData>(ws, message, opCode);
                        },
                        .drain = [this](auto *ws) {
                            handleDrain<false, WsgClientSocketData>(ws);
                        },
                        .ping = [this](auto *ws, std::string_view message){
                            handlePing<false, WsgClientSocketData>(ws, message);
                        },
                        .close = [this](auto *ws, int code, std::string_view message) {
                            handleClose<false, WsgClientSocketData>(ws, code, message);
                        }
                    }).listen((int)globalConfig->getClientGatewayPort(), [this](auto *listen_socket) {
                        loop = uWS::Loop::get();
                        if (listen_socket) {
                            std::cout << "client gateway server Start Success" << std::endl;
                        } else {
                            std::cout << "client gateway server Start Failed On port " << globalConfig->getClientGatewayPort() << std::endl;
                        }
                    }).run();
                }

            public:
                void runApp() {
                    wsg::gateway::gatewayClientSecondClockTime =  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                    clientGatewayPort = std::to_string(globalConfig->getClientGatewayPort());
                    if (!globalConfig->getClientGatewayIpWhitelist().empty()) {
                        auto&  patterns = globalConfig->getClientGatewayIpWhitelist();
                        for (auto pattern : patterns) {
                            clientIpWhitelist.addPattern(pattern);
                        }
                        clientIpWhitelist.addPattern("127.0.0.*");
                    }
                    if (!globalConfig->getDiagnosticToolIpWhitelist().empty()) {
                        auto&  patterns = globalConfig->getDiagnosticToolIpWhitelist();
                        for (auto pattern : patterns) {
                            diagnosticToolIpWhitelist.addPattern(pattern);
                        }
                        diagnosticToolIpWhitelist.addPattern("127.0.0.*");
                    }
                    std::cout << "client gateway server use protocol " 
                        << globalConfig->getClientGatewayProtocol() 
                        << " at port " << globalConfig->getClientGatewayPort() << std::endl;
                    if (globalConfig->getClientGatewayProtocol() == "wss") {
                        runWssProtocol = true;
                        std::cout << "you can connect by path: wss://127.0.0.1:"
                            << globalConfig->getClientGatewayPort() << "/client" << std::endl;
                        std::cout << "you can query client conn info by url" << std::endl;
                        std::cout << "https://127.0.0.1:" 
                        << globalConfig->getClientGatewayPort()
                        << "/diagnosticClientConn.htm" << std::endl;
                        runWssApp();
                    } else {
                        runWssProtocol = false;
                        std::cout << "you can connect by path: ws://127.0.0.1:"
                            << globalConfig->getClientGatewayPort() << "/client" << std::endl;
                        std::cout << "you can query client conn info by url" << std::endl;
                        std::cout << "http://127.0.0.1:" 
                        << globalConfig->getClientGatewayPort()
                        << "/diagnosticClientConn.htm" << std::endl;
                        runWsApp();
                    }
                    sslApp = nullptr;
                    app = nullptr;
                    loop = nullptr;
                }
            private:
               template <bool SSL, typename UserData> void handlePostMessage(const std::shared_ptr<wsg::gateway::ForwardToClientMessage>& forwardToClientMessage) {
                     UnPackProtocol unPacker(*(forwardToClientMessage->message));
                     if (unPacker.connId.empty()) {
                         //广播消息
                         if (unPacker.action == "publish") {
                             std::string_view message = unPacker.message;
                             std::string_view topic = unPacker.topic;
                             auto code = uWS::OpCode::TEXT;
                             if (unPacker.publishMsgType == "binary") {
                                 code = uWS::OpCode::BINARY;
                             }
                             if (runWssProtocol) {
                                 if (sslApp != nullptr) {
                                     sslApp->publish(topic, message, code,false);
                                 }
                             }  else {
                                 if (app != nullptr) {
                                     app->publish(topic, message, code,false);
                                 }
                             }
                         }
                         return;
                     }
                     //TODO use string pool to improve 
                     std::string connId(unPacker.connId);
                     auto *clientWs = (uWS::WebSocket<SSL, true, UserData> *)findClientWs(connId);
                     if (clientWs == nullptr) {
                        return;
                     }
                     if (unPacker.action == "text") {
                         if (enableBinaryKV) {
                             //use string_view in packed message block to reduce memory alloc
                             StringViewInBlock messageInBlock(forwardToClientMessage->message, unPacker.message);
                             sendStringViewMessageByQueue(clientWs, messageInBlock, uWS::OpCode::TEXT);
                         } else { //json转义字符，不确定message指向哪儿
                             sendJsonStringViewMessageByQueue(clientWs, unPacker.message, uWS::OpCode::TEXT);
                         }
                     } else if (unPacker.action == "binary") {
                         if (enableBinaryKV) {
                             //use string_view in packed message block to reduce memory alloc
                             StringViewInBlock messageInBlock(forwardToClientMessage->message, unPacker.message);
                             sendStringViewMessageByQueue(clientWs, messageInBlock, uWS::OpCode::BINARY);
                         } else { //json转义字符，不确定message指向哪儿
                             sendJsonStringViewMessageByQueue(clientWs, unPacker.message, uWS::OpCode::BINARY);
                         }
                     } else if (unPacker.action == "subscribe") {
                         std::string_view topic = unPacker.topic;
                         if (!topic.empty()) {
                             clientWs->subscribe(topic);
                         }
                     } else if (unPacker.action == "unsubscribe") {
                         std::string_view topic = unPacker.topic;
                         if (!topic.empty()) {
                             clientWs->unsubscribe(topic);
                         }
                     } else if (unPacker.action == "close") {
                        clientWs->end(1000, unPacker.message);
                     }
               }
            public:
               void postMessage(std::shared_ptr<wsg::gateway::ForwardToClientMessage>& forwardToClientMessage) {
                   if (runWssProtocol) {
                      if (loop) {
                        loop->defer([this, forwardToClientMessage] {
                            handlePostMessage<true, WsgClientSocketData>(forwardToClientMessage);
                        });
                      }
                   } else {
                      if (loop) {
                        loop->defer([this, forwardToClientMessage] {
                            handlePostMessage<false, WsgClientSocketData>(forwardToClientMessage);
                        });
                      }
                   }
               }
            private:
               std::string clientGatewayPort;
               bool runWssProtocol = false;
               PackProtocol jsonProtocolPacker;
               std::hash<std::string> stringHash;
               std::shared_ptr<wsg::gateway::ClientFinderService> clientFinderService;
               uWS::Loop *loop = nullptr;
               uWS::SSLApp* sslApp = nullptr;
               uWS::App* app = nullptr;
               IpMatcherPcre2 clientIpWhitelist;
               IpMatcherPcre2 diagnosticToolIpWhitelist;
        };
    }
    
}


#endif