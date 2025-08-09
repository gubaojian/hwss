#ifndef wsg_bus_pusher_server_h
#define wsg_bus_pusher_server_h
#include "../config/app_config.h"
#include "App.h"
#include "gateway_common.h"
#include "unpack_pack_protocol_parser.h"
#include "../wsgbus.h"

#ifndef _WIN32
   #include <sys/socket.h>
#endif

#ifdef __GLIBC__
 #include <malloc.h>
#endif



extern std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;
extern std::shared_ptr<wsg::bus::config::Config> globalConfig;



/**
 * @brief 向wsgbus推送消息，路由到wsg的节点。
 */
namespace wsg {
    namespace gateway {
         const std::shared_ptr<std::string> fromPusherSource = std::make_shared<std::string>("fromBusPusher");

            struct BusServiceFinder {
                //only pusher connId ws map
                std::unordered_map<std::string, void*> pusherConnIdWsMap;
                //clock time
                int64_t busGatewayClockTime;
            };

            struct WsgBusMessage { //缓存的message。
                std::shared_ptr<std::string> msg;    //消息内容
                uWS::OpCode opCode; //消息格式
            };

            /**
            * custom socket data on per socket
            */
            struct WsgBusSocketData {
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
                std::shared_ptr<std::deque<WsgBusMessage>> messageQueue = nullptr;
            };

            class BusGatewayServer {
                private:
                    template <bool SSL> void failedUpgrade(uWS::HttpResponse<SSL> *res, const std::string& msg){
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

                /**
                 * glic内存分配有缓存，程序释放了内存，但glibc缓存了，未归还给系统，
                 * 定期trim一次，把缓存内存归还给系统。
                 **/
                void wsgTrimHeapMemory() {
#ifdef __GLIBC__
                        malloc_trim(0);
#endif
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

                            if (wsgBusIpWhitelist.hasWhiteList()) {
                                auto ip = getRemoteIp(res, req);
                                if (!wsgBusIpWhitelist.inWhiteList(ip)) {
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
                            res->template upgrade<WsgBusSocketData>({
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
                        WsgBusSocketData* perSocketData = ws->getUserData();
                        perSocketData->connectTime = serviceFinder->busGatewayClockTime;
                        const std::string& connId = perSocketData->connId;
                        if (perSocketData->role == Role_Pusher) {
                            if (wsgBusDebug) {
                                std::cout << "pusher connect open " << connId << std::endl;
                            }
                            serviceFinder->pusherConnIdWsMap[connId] = ws;
                        }

                    }

                    std::shared_ptr<std::deque<WsgBusMessage>> static queueMessage(WsgBusSocketData* perSocketData,
                        const std::string_view& message,
                        const uWS::OpCode& opCode) {
                        std::shared_ptr<std::deque<WsgBusMessage>> messageQueue = perSocketData->messageQueue;
                        WsgBusMessage wsgMessage = {std::make_shared<std::string>(message), opCode};
                        if (messageQueue == nullptr) {
                             messageQueue = std::make_shared<std::deque<WsgBusMessage>>();
                             perSocketData->messageQueue = messageQueue;
                        }
                        messageQueue->push_back(wsgMessage);
                        return messageQueue;
                    }

                    template <bool SSL, typename UserData> bool handleHelpCmd(uWS::WebSocket<SSL, true, UserData> *ws,
                                                                              const std::string_view& message, const uWS::OpCode& opCode) {

                        if(opCode == uWS::OpCode::TEXT) {
                            if (message == "cmdQueryConnInfo") { //help for debug
                                WsgBusSocketData* perSocketData = ws->getUserData();
                                ++perSocketData->inMessageCount;
                                const std::string& connId = perSocketData->connId;
                                auto packMessage = PackProtocol::jsonPackCmdQueryConn(connId, globalConfig->getWsgBusId());
                                auto status = ws->send(*packMessage, uWS::OpCode::TEXT);
                                ++perSocketData->outMessageCount;
                                return true;
                            } else if (message == "PING") { //help for debug
                                WsgBusSocketData* perSocketData = ws->getUserData();
                                ++perSocketData->inMessageCount;
                                ws->send("PONG", uWS::OpCode::TEXT);
                                ++perSocketData->outMessageCount;
                                return true;
                            }
                            if (message == "connInfo") { //help for debug
                                WsgBusSocketData* perSocketData = ws->getUserData();
                                perSocketData->inMessageCount++;
                                const std::string& connId = perSocketData->connId;
                                yyjson_mut_doc *clientDoc = yyjson_mut_doc_new(NULL);
                                yyjson_mut_val *clientDocRoot = yyjson_mut_obj(clientDoc);
                                yyjson_mut_doc_set_root(clientDoc, clientDocRoot);
                                 yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "busId", globalConfig->getWsgBusId().data(),
                                                       globalConfig->getWsgBusId().size());
                                yyjson_mut_obj_add_strn(clientDoc, clientDocRoot, "connId", connId.data(),
                                                       connId.size());
                                yyjson_mut_obj_add_str(clientDoc, clientDocRoot, "action", "connInfo");

                                size_t len;
                                const char *packJson = yyjson_mut_write(clientDoc, 0, &len);
                                if (packJson) {
                                    std::string_view packMessage(packJson, len);
                                    auto status = ws->send(packMessage, uWS::OpCode::TEXT);
                                    WsgBusSocketData* clientPerSocketData = ws->getUserData();
                                    clientPerSocketData->outMessageCount++;
                                    free((void *)packJson);
                                }
                                yyjson_mut_doc_free(clientDoc);
                                return true;
                            } else if (message == "PING") { //help for debug
                                WsgBusSocketData* perSocketData = ws->getUserData();
                                perSocketData->inMessageCount++;
                                ws->send("PONG", uWS::OpCode::TEXT);
                                perSocketData->outMessageCount++;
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
                        WsgBusSocketData* perSocketData = ws->getUserData();

                        //统计发送速度
                        if (perSocketData->inMessageCountClockTime != serviceFinder->busGatewayClockTime) {
                            perSocketData->inMessageCountPerSeconds = 0;
                            perSocketData->inMessageCountClockTime = serviceFinder->busGatewayClockTime;
                        }
                        perSocketData->inMessageCountPerSeconds += 1;
                        //看一下是否内置命令
                        if (handleHelpCmd(ws, message, opCode)) {
                            return;
                        }

                        ++perSocketData->inMessageCount;


                        if (perSocketData->role == Role_Pusher) {
                            //数据是 JSON，但放到二进制字段中，减少编解码验证效率
                            if(opCode == uWS::OpCode::TEXT
                                  || opCode == uWS::OpCode::BINARY) {
                                std::shared_ptr<std::string> forwardMessage = std::make_shared<std::string>(message);
                                wsg::gateway::forward::forwardMessageToWsgGateway(forwardMessage, unpackProtocolParser, fromPusherSource);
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
                        WsgBusSocketData* perSocketData = ws->getUserData();
                        perSocketData->receivePingTime = serviceFinder->busGatewayClockTime;
                    }

                    template <bool SSL, typename UserData> void handleDrain(uWS::WebSocket<SSL, true, UserData> *ws) {
                        WsgBusSocketData* perSocketData = ws->getUserData();
                        std::shared_ptr<std::deque<WsgBusMessage>> messages = perSocketData->messageQueue;
                        if (messages == nullptr) {
                            return;
                        }
                        if (wsgDebug) {
                            std::cout << "bus gateway queue size " << messages->size() << " connId " << perSocketData->connId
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
                            std::cout << "bus gateway queue size drain " << messages->size() << std::endl;
                        }
                        if (messages->empty()) {
                            perSocketData->messageQueue = nullptr;
                        }
                    }


                    template <bool SSL, typename UserData> void handleClose(uWS::WebSocket<SSL, true, UserData> *ws, const int code, const std::string_view& reason) {
                        WsgBusSocketData* perSocketData = ws->getUserData();  //send close event. for client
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


                    template <bool SSL, typename UserData> void handleRestfulSendMsg(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                            const std::string contentType(req->getHeader("content-type"));
                        if (contentType.empty() || contentType.find("application/json") < 0) {
                            res->writeHeader("Connection", "keep-alive");
                            res->end("{\"success\":false,\"code\":-1,\"msg\":\"please pass content-type with application/json\"}");
                            return;
                        }
                        if (wsgBusIpWhitelist.hasWhiteList()) {
                            auto ip = getRemoteIp(res, req);
                            if (!wsgBusIpWhitelist.inWhiteList(ip)) {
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
                        res->onData([body, res, this](std::string_view buffer, bool isLast) {
                            body->append(buffer);
                            if(isLast) {
                                wsg::gateway::forward::forwardMessageToWsgGateway(body, unpackProtocolParser, fromPusherSource);
                                res->writeHeader("Connection", "keep-alive");
                                res->end(R"({"success":true,"code":0,"msg":"send success"})");
                            }
                        });
                        res->onAborted([]() {});
                    }

                 template <bool SSL, typename UserData> void handleQueryAllConnJson(uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    auto serverIt = serviceFinder->pusherConnIdWsMap.begin();
                    nlohmann::ordered_json array;
                    size_t maxCount = 32;
                    for (; serverIt != serviceFinder->pusherConnIdWsMap.end(); ++serverIt) {
                        if (maxCount <= 0) {
                            nlohmann::ordered_json json;
                            json["tip"] = "over max query count. max query count is 32";
                            array.push_back(json);
                            break;
                        }
                        --maxCount;
                        uWS::WebSocket<SSL, true, WsgBusSocketData> *wsConn = nullptr;
                        wsConn = (uWS::WebSocket<SSL, true, WsgBusSocketData>*)serverIt->second;
                       WsgBusSocketData* wsgData = (WsgBusSocketData*)wsConn->getUserData();
                        {
                            nlohmann::ordered_json json;
                            json["connId"] = wsgData->connId;
                            json["connIdHash"] = stringHash(wsgData->connId);
                            json["role"] = role_to_string(wsgData->role);
                            json["appId"] = (wsgData->appId);
                            json["inMessageCount"] = wsgData->inMessageCount;
                            json["outMessageCount"] = wsgData->outMessageCount;
                            json["connectionDurationSec"] =  ((serviceFinder->busGatewayClockTime - wsgData->connectTime)/1000);
                            json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                            json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                            json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                            json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                            if (wsgData->messageQueue) {
                                json["messageQueueSize"] = wsgData->messageQueue->size();
                            } else {
                                json["messageQueueSize"] = 0;
                            }
                            json["totalConn"] = serviceFinder->pusherConnIdWsMap.size();
                            json["receivePingTime"] = formatDateTime(wsgData->receivePingTime);
                            json["connIp"] = wsConn->getRemoteAddressAsText();
                            json["bufferedAmount"] = wsConn->getBufferedAmount();
                            array.push_back(json);
                        }
                    }
                    if (serviceFinder->pusherConnIdWsMap.empty()) {
                        nlohmann::ordered_json json;
                        json["msg"] = "none pusher connect";
                        array.push_back(json);
                    }
                    std::string response = array.dump(0);
                    res->writeHeader("content-type", "application/json; charset=utf-8");
                    res->end(response);
                }

               template <bool SSL, typename UserData> void handleQueryOneConnJson(const std::string& connId, uWS::HttpResponse<SSL> *res, uWS::HttpRequest* req) {
                    uWS::WebSocket<SSL, true, WsgBusSocketData> *wsConn = nullptr;
                    auto serverIt = serviceFinder->pusherConnIdWsMap.find(connId);

                    if (serverIt != serviceFinder->pusherConnIdWsMap.end()) {
                        wsConn = (uWS::WebSocket<SSL, true, WsgBusSocketData>*)serverIt->second;
                    }

                    if (wsConn == nullptr) {
                        res->writeHeader("content-type", "application/json; charset=utf-8");
                        res->end("{\"success\":false,\"code\":-10,\"msg\":\"conn not found\"}");
                        return;
                    }
                    WsgBusSocketData* wsgData = (WsgBusSocketData*)wsConn->getUserData();
                    nlohmann::ordered_json json;
                    json["connId"] = connId;
                    json["connIdHash"] = stringHash(wsgData->connId);
                    json["role"] = role_to_string(wsgData->role);
                    json["appId"] = (wsgData->appId);
                    json["inMessageCount"] = wsgData->inMessageCount;
                    json["outMessageCount"] = wsgData->outMessageCount;
                    json["connectionDurationSec"] =  ((serviceFinder->busGatewayClockTime - wsgData->connectTime)/1000);
                    json["connectTimeSinceEpoch"] =  wsgData->connectTime;
                    json["formatConnectTime"] =  formatDateTime(wsgData->connectTime);
                    json["inMessageCountPerSeconds"] = wsgData->inMessageCountPerSeconds;
                    json["inMessageCountClockTime"] =  formatDateTime(wsgData->inMessageCountClockTime);

                    if (wsgData->messageQueue) {
                        json["messageQueueSize"] = wsgData->messageQueue->size();
                    } else {
                        json["messageQueueSize"] = 0;
                    }
                    json["totalConn"] = serviceFinder->pusherConnIdWsMap.size();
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
                        auto& html = wsg::html::busQueryConnPageHtml();
                        res->end({html.data(), html.size()});
                 }


                /**
                * @brief  bus 连接，数据大时，pong响应不及时。 会有时会自动断开，增加ping机制进行保活。 建议小于30秒
                * @tparam SSL
                * @tparam UserData
                */
                template <bool SSL, typename UserData> void startPingPongForBusConnTimer() {
                        struct us_loop_t *loop = (struct us_loop_t *) uWS::Loop::get();
                        struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(BusGatewayServer*));
                        BusGatewayServer* outerTarget  = (BusGatewayServer*)us_timer_ext(delayTimer);
                        outerTarget = this;
                        memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(BusGatewayServer*));

                        us_timer_set(delayTimer, [](struct us_timer_t *t) {
                            BusGatewayServer* target;
                            memcpy(&target, us_timer_ext(t), sizeof(BusGatewayServer*));
                            auto&  pusherConnIdWsMap = target->serviceFinder->pusherConnIdWsMap;
                            if (wsgDebug) {
                                if (!pusherConnIdWsMap.empty()) {
                                    std::cout << "ping keep alive for wsg bus pusher connection " << pusherConnIdWsMap.size() << std::endl;
                                }
                            }
                            for (auto it = pusherConnIdWsMap.begin(); it != pusherConnIdWsMap.end(); ++it) {
                                uWS::WebSocket<SSL, true, UserData>* busWs = (uWS::WebSocket<SSL, true, UserData> *)it->second;
                                busWs->send("",  uWS::OpCode::PING);
                                busWs->send("",  uWS::OpCode::PONG);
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
                        struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof(BusGatewayServer*));
                        BusGatewayServer* outerTarget  = (BusGatewayServer* )us_timer_ext(delayTimer);
                        outerTarget = this;
                        memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(BusGatewayServer*));
                        us_timer_set(delayTimer, [](struct us_timer_t *t) {
                            BusGatewayServer* target;
                            memcpy(&target, us_timer_ext(t), sizeof(BusGatewayServer*));
                            auto clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                            if (wsgSystemClockDebug) {
                                std::cout << "bus gateway server update system clock time " << clockTime  << std::endl;
                            }
                            auto serviceFinder = target->serviceFinder;
                            if (serviceFinder) {
                                serviceFinder->busGatewayClockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                            }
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
                        struct us_timer_t *delayTimer = us_create_timer(loop, 0, sizeof( BusGatewayServer*));
                         BusGatewayServer* outerTarget  = this;
                        memcpy(us_timer_ext(delayTimer), &outerTarget, sizeof(BusGatewayServer*));
                        us_timer_set(delayTimer, [](struct us_timer_t *t) {
                             BusGatewayServer* target;
                            memcpy(&target, us_timer_ext(t), sizeof( BusGatewayServer*));
                            target->wsgTrimHeapMemory();
                        },
                        5*60*1000, 5*60*1000);  //5分钟清理一次。
                    }


                    // wss协议，ssl连接
                    void runWssApp() {
                        startPingPongForBusConnTimer<true, WsgBusSocketData>();
                        startUpdateClockTimeTimer<true, WsgBusSocketData>();
                        trimHeapMemoryTimeTimer<true, WsgBusSocketData>();

                        auto app = uWS::SSLApp({
                            .key_file_name = globalConfig->getWsgBusGatewayKeyFileName().c_str(),
                            .cert_file_name = globalConfig->getWsgBusGatewayCertFileName().c_str(),
                            .passphrase = globalConfig->getWsgBusGatewayPassphrase().c_str()
                        });

#ifndef _WIN32
                        //bus 连接数量不会太多，主要追求吞吐量，大buffer适合高频率消息。
                        app.preOpen([](struct us_socket_context_t *context, LIBUS_SOCKET_DESCRIPTOR fd) -> LIBUS_SOCKET_DESCRIPTOR {
                            int send_buf_size = 2*1024*1024;
                            int recv_buf_size = 2*1024*1024;
                            if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_buf_size, sizeof(send_buf_size)) == -1) {
                                std::cout << fd << "bus gateway send_buf_size error " << send_buf_size << std::endl;
                            }
                            // 设置接收缓冲区
                            if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recv_buf_size, sizeof(recv_buf_size)) == -1) {
                                std::cout << fd << "bus gateway receive_buf_size error " << send_buf_size << std::endl;
                            }
                            return fd;
                        });
#endif
                        app.any("/*", [](auto *res, auto */*req*/) {
                            res->writeStatus("404 File Not Found");
                            res->end("<html><body><h1>File Not Found</h1><hr><i> wsgbus/0.0.1 Server</i></body></html>");
                        });
                        app.get("/diagnosticBusConn.json", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                            handleQueryConnJson<true, WsgBusSocketData>(res, req);
                        });

                        app.get("/diagnosticBusConn.htm", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                            handleQueryConnHtml<true, WsgBusSocketData>(res, req);
                        });

                        app.post("/sendMsg", [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req) {
                            handleRestfulSendMsg<true, WsgBusSocketData>(res, req);
                        }).ws<WsgBusSocketData>("/wsgbus", {
                            .compression = uWS::DISABLED,
                            .idleTimeout = 60,
                            .maxPayloadLength = 32 * 1024,
                            .maxBackpressure = 4*1024* 1024,
                            .closeOnBackpressureLimit = false,
                            .resetIdleTimeoutOnSend = true,
                            .sendPingsAutomatically = true,
                            /* Handlers */
                            .upgrade = [this](uWS::HttpResponse<true> *res, uWS::HttpRequest* req, auto *context) {
                                handleUpgrade<true>(res, req, context);
                            },
                            .open = [this](auto *ws) {
                                handleOpen<true,WsgBusSocketData>(ws);
                            },
                            .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                                handleMessage<true,WsgBusSocketData>(ws, message, opCode);
                            },
                            .drain = [this](auto *ws) {
                                handleDrain<true,WsgBusSocketData>(ws);
                            },
                            .ping = [this](auto *ws, std::string_view message){
                                handlePing<true,WsgBusSocketData>(ws, message);
                             },
                            .close = [this](auto *ws, int code, std::string_view message) {
                                handleClose<true,WsgBusSocketData>(ws, code, message);
                            }
                        }).listen((int)globalConfig->getWsgBusGatewayPort(), [this](auto *listen_socket) {
                            loop = uWS::Loop::get();
                            if (listen_socket) {
                               std::cout << "bus gateway server Start Success" << std::endl;
                            } else {
                                std::cout << "bus gateway server Start Failed" << std::endl;
                            }
                        }).run();
                    }

                    //ws协议，非ssl连接
                    void runWsApp() {
                        startPingPongForBusConnTimer<false, WsgBusSocketData>();
                        startUpdateClockTimeTimer<false, WsgBusSocketData>();
                        trimHeapMemoryTimeTimer<false, WsgBusSocketData>();
                        auto app = uWS::App({
                            /* There are example certificates in uWebSockets.js repo */
                            .key_file_name = "",
                            .cert_file_name = "",
                            .passphrase = ""
                        });

#ifndef _WIN32
                        //bus 连接数量不会太多，主要追求吞吐量，大buffer适合高频率消息。
                        app.preOpen([](struct us_socket_context_t *context, LIBUS_SOCKET_DESCRIPTOR fd) -> LIBUS_SOCKET_DESCRIPTOR {
                            int send_buf_size = 2*1024*1024;
                            int recv_buf_size = 2*1024*1024;
                            if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_buf_size, sizeof(send_buf_size)) == -1) {
                                std::cout << fd << "bus gateway send_buf_size error " << send_buf_size << std::endl;
                            }
                            // 设置接收缓冲区
                            if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recv_buf_size, sizeof(recv_buf_size)) == -1) {
                                std::cout << fd << "bus gateway receive_buf_size error " << send_buf_size << std::endl;
                            }
                            return fd;
                        });
#endif
                        app.any("/*", [](auto *res, auto */*req*/) {
                            res->writeStatus("404 File Not Found");
                            res->end("<html><body><h1>File Not Found</h1><hr><i> wsgbus/0.0.1 Server</i></body></html>");
                        });
                        app.get("/diagnosticBusConn.json", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                            handleQueryConnJson<false, WsgBusSocketData>(res, req);
                        });
                        app.get("/diagnosticBusConn.htm", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                            handleQueryConnHtml<false, WsgBusSocketData>(res, req);
                        });
                        app.post("/sendMsg", [this](uWS::HttpResponse<false> *res, uWS::HttpRequest* req) {
                            handleRestfulSendMsg<false, WsgBusSocketData>(res, req);
                        }).ws<WsgBusSocketData>("/wsgbus", {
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
                                handleOpen<false,WsgBusSocketData>(ws);
                            },
                            .message = [this](auto *ws, std::string_view message, uWS::OpCode opCode) {
                                handleMessage<false,WsgBusSocketData>(ws, message, opCode);
                            },
                            .drain = [this](auto *ws) {
                                handleDrain<false, WsgBusSocketData>(ws);
                            },
                            .ping = [this](auto *ws, std::string_view message){
                                handlePing<false, WsgBusSocketData>(ws, message);
                             },
                            .close = [this](auto *ws, int code, std::string_view message) {
                                handleClose<false, WsgBusSocketData>(ws, code, message);
                            }
                        }).listen((int)globalConfig->getWsgBusGatewayPort(), [this](auto *listen_socket) {
                             loop = uWS::Loop::get();
                             if (listen_socket) {
                                std::cout << "bus gateway server Start Success" << std::endl;
                             } else {
                                 std::cout << "bus gateway server Start Failed" << std::endl;
                             }
                        }).run();
                     }
                 public:
                     void runApp() {
                         serviceFinder = std::make_shared<BusServiceFinder>();
                         serviceFinder->busGatewayClockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

                         if (!globalConfig->getWsgBusGatewayIpWhitelist().empty()) {
                             auto&  patterns = globalConfig->getWsgBusGatewayIpWhitelist();
                             for (auto pattern : patterns) {
                                 wsgBusIpWhitelist.addPattern(pattern);
                             }
                             wsgBusIpWhitelist.addPattern("127.0.0.*");
                         }
                         if (!globalConfig->getDiagnosticToolIpWhitelist().empty()) {
                             auto&  patterns = globalConfig->getDiagnosticToolIpWhitelist();
                             for (auto pattern : patterns) {
                                 diagnosticToolIpWhitelist.addPattern(pattern);
                             }
                             diagnosticToolIpWhitelist.addPattern("127.0.0.*");
                         }

                         std::cout << "pusher gateway server use protocol "
                             << globalConfig->getWsgBusGatewayProtocol()
                             << " at port " << globalConfig->getWsgBusGatewayPort() << std::endl;

                         if (globalConfig->getWsgBusGatewayProtocol() == "wss") {
                             runWssProtocol = true;
                             std::cout << "you can connect by path: wss://127.0.0.1:"
                                    << globalConfig->getWsgBusGatewayPort() << "/wsgbus" << std::endl;
                             std::cout << "you can query pusher conn info by url" << std::endl;
                             std::cout << "https://127.0.0.1:"
                             <<  globalConfig->getWsgBusGatewayPort()
                             << "/diagnosticBusConn.htm" << std::endl;
                             runWssApp();
                         } else {
                             runWssProtocol = false;
                             std::cout << "you can connect by path: ws://127.0.0.1:"
                                   << globalConfig->getWsgBusGatewayPort()   << "/wsgbus" << std::endl;
                             std::cout << "you can query pusher conn info by url" << std::endl;
                             std::cout << "http://127.0.0.1:"
                             <<  globalConfig->getWsgBusGatewayPort()
                             << "/diagnosticBusConn.htm" << std::endl;
                             runWsApp();
                         }
                     }
                private:
                  bool runWssProtocol = false;
                  uWS::Loop *loop = nullptr;
                  std::shared_ptr<BusServiceFinder> serviceFinder;
                  wsg::gateway::UnPackProtocolParser unpackProtocolParser;
                  std::hash<std::string> stringHash;
                  IpMatcherPcre2 wsgBusIpWhitelist;
                  IpMatcherPcre2 diagnosticToolIpWhitelist;
            };
    }

}


#endif /* bus_pusher_server.h */
