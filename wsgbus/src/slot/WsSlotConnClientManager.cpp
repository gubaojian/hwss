//
//  WsSlotConnClientManager.cpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#include "WsSlotConnClientManager.hpp"


namespace wsg {
    namespace bus {
        void WsSlotConnClientManager::run() {
            if (wsSlotConnConfigMap.empty()) {
                return;
            }
            clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            std::shared_ptr<plain_client> client = std::make_shared<plain_client>();
            plainClient = client;
            try {
                // Set logging to be pretty verbose (everything except message payloads)
                client->set_access_channels(websocketpp::log::alevel::none);
                client->clear_access_channels(websocketpp::log::alevel::none);
                client->set_error_channels(websocketpp::log::alevel::none);
                
                
                // Initialize ASIO
                client->init_asio();

                {   //设置初始化socket参数
                    client->set_tcp_init_handler([this](websocketpp::connection_hdl hdl) {
                        auto conn = this->plainClient->get_con_from_hdl(hdl);
                        if (!conn) {
                            std::cerr << "WsSlotConnClientManager client->get_con_from_hdl error" << std::endl;
                            return;
                         }
                        auto& socket = conn->get_socket();
                        boost::system::error_code ec;
                        boost::asio::ip::tcp::no_delay no_delay(true);
                        socket.set_option(no_delay, ec);
                        if (ec) {
                           std::cerr << "WsSlotConnClientManager socket set tcp::no_delay failed " << ec.message() << std::endl;
                        }

                        boost::asio::socket_base::keep_alive keep_alive(true);
                        socket.set_option(keep_alive, ec);
                        if (ec) {
                           std::cerr << "WsSlotConnClientManager socket set tcp keep_alive failed " << ec.message() << std::endl;
                        }

                        boost::asio::socket_base::receive_buffer_size recv_size(512*1024);
                        socket.set_option(recv_size, ec);
                        if (ec) {
                           std::cerr << "WsSlotConnClientManager socket set tcp receive_buffer_size failed " << ec.message() << std::endl;
                        }

                        boost::asio::socket_base::send_buffer_size send_size(512*1024);
                        socket.set_option(send_size);
                        if (ec) {
                           std::cerr << "WsSlotConnClientManager socket set tcp send_buffer_size failed " << ec.message() << std::endl;
                        }
                        if (wsgDebug) {
                            std::cout << "WsSlotConnClientManager done config tcp parameter success " << std::endl;
                        }
                    });
                }
               
                for(auto wsIt = wsSlotConnConfigMap.begin(); wsIt != wsSlotConnConfigMap.end(); wsIt++) {
                    wsConnMap[wsIt->first] = std::make_shared<ws_connection_info>();
                    connectGatewaySlot(std::make_shared<std::string>(wsIt->first));
                }
                
                pingGatewaySlotTimer();
                clockTimeUpdateTimer();
                
                m_frame_encode_thread = std::make_shared<std::thread>(&WsSlotConnClientManager::runFrameEncodeIoContext, this);
                
                client->run();
            } catch (websocketpp::exception const & e) {
                std::cout << "WsSlotConnClientManager connect websocket exception " << e.what()
                << e.code() << std::endl;
            }
            m_frame_encode_io_context.stop();
            plainClient = nullptr;
            
        }
    
        void WsSlotConnClientManager::stop() {
            m_frame_encode_io_context.stop();
            if (plainClient) {
                plainClient->stop();
            }
            if (m_frame_encode_thread) {
                if (m_frame_encode_thread->joinable()) {
                    m_frame_encode_thread->join();
                }
            }
        }
        
        void  WsSlotConnClientManager::connectGatewaySlot(const std::shared_ptr<std::string>& connWsgId) {
            if (connWsgId->empty()) {
                std::cout << "WsSlotConnClientManager illegal wsgId, is empty " << *connWsgId << std::endl;
                return;
            }
            auto findIt = wsSlotConnConfigMap.find(*connWsgId);
            if (findIt == wsSlotConnConfigMap.end()) {
                return;
            }
          
            const config::ConnectWsgSlot& server = findIt->second;
            std::shared_ptr<plain_client> client = plainClient;
            websocketpp::lib::error_code ec;
            plain_client::connection_ptr conn =  client->get_connection(server.getConnectSlotServerUrl(), ec);
            plain_client::connection_weak_ptr weakConn = conn;
            if (ec) {
                std::cout << "WsSlotConnClientManager could not get_connection because: " << ec.message() << std::endl;
                tryConnectGatewaySlotLater(connWsgId);
                return;
            }
            if (!server.getConnectSlotServerIp().empty()) {
                conn->set_conn_server_ip(server.getConnectSlotServerIp());
            }
            conn->set_open_handshake_timeout(60*1000);
            conn->set_close_handshake_timeout(120*1000);
            conn->set_pong_timeout(60*1000);
            conn->set_ping_handler([connWsgId](websocketpp::connection_hdl hdl, const std::string msg){
                if (wsgBusSlotDebug) {
                    std::cout << "WsSlotConnClientManager ping handler ws " << *connWsgId << std::endl;
                }
                return true; //send pong response
            });
            
            conn->set_pong_timeout_handler([connWsgId](websocketpp::connection_hdl hdl, const std::string msg){
                std::cout << "WsSlotConnClientManager ws ping timeout " << *connWsgId << std::endl;
            });

            conn->set_pong_handler([connWsgId](websocketpp::connection_hdl hdl, std::string msg){
                if (wsgBusSlotDebug) {
                   std::cout << "WsSlotConnClientManager pong handler " << *connWsgId << std::endl;
                }
            });
            
            conn->set_open_handler([this, weakConn, connWsgId](websocketpp::connection_hdl hdl){
                std::cout << "WsSlotConnClientManager connect success " << *connWsgId << std::endl;
                if (auto conn = weakConn.lock()) {
                    wsConnMap[*connWsgId]->conn = conn;
                }
                wsConnMap[*connWsgId]->retryConnectTimes = 0;
                flushMessageQueue(connWsgId);
                flushFrameMessageQueue(connWsgId);
            });
            
            conn->set_message_handler([this, connWsgId](websocketpp::connection_hdl hdl, message_ptr msg) {
                //router current only handle json text
                if(msg->get_opcode() == websocketpp::frame::opcode::value::TEXT
                   || msg->get_opcode() == websocketpp::frame::opcode::value::BINARY) {
                    auto itMsg = std::make_shared<std::string>(msg->get_payload());
                    handleMessage(itMsg, connWsgId, true);
                }
                
            });
            conn->set_fail_handler([this, weakConn, connWsgId](websocketpp::connection_hdl hdl) {
                //connect will be free in inner
                std::cout << "WsSlotConnClientManager failed ws connect try reconnect " << *connWsgId << std::endl;
                auto it = wsConnMap.find(*connWsgId);
                if (it != wsConnMap.end()) {
                    if (it->second->conn) {
                        it->second->conn = nullptr;
                    }
                }
                //shutdown不会关闭socket，手动关闭socket，
                if (auto conn = weakConn.lock()) {
                    if (conn->get_socket().is_open()) {
                        boost::system::error_code close_ec;
                        conn->get_socket().close(close_ec);
                    }
                }
                tryConnectGatewaySlotLater(connWsgId);
               
            });
            
            conn->set_close_handler([this, weakConn, connWsgId](websocketpp::connection_hdl hdl){
                //connect will be free in inner
                std::cout << "WsSlotConnClientManager closed ws connect, try reconnect " << *connWsgId << std::endl;
                auto it = wsConnMap.find(*connWsgId);
                if (it != wsConnMap.end()) {
                    if (it->second->conn) {
                        it->second->conn = nullptr;
                    }
                }
                //shutdown不会关闭socket，手动关闭socket，
                if (auto conn = weakConn.lock()) {
                    if (conn->get_socket().is_open()) {
                        boost::system::error_code close_ec;
                        conn->get_socket().close(close_ec);
                    }
                }
                tryConnectGatewaySlotLater(connWsgId);
                
            });
            client->connect(conn);

        }
    
        void WsSlotConnClientManager::postRouteMessage(const std::shared_ptr<std::string> &msg,
                                        const std::shared_ptr<std::string>& toWsgId,
                                        const std::shared_ptr<std::string>& fromWsgId) {
            if (wsSlotConnConfigMap.empty()) {
                return;
            }
            
            boost::asio::post(plainClient->get_io_service(), [this, msg, toWsgId, fromWsgId] {
                handleRouteMessage(msg, toWsgId, fromWsgId);
            });
        }

        


        void WsSlotConnClientManager::postRouteMessageToEncodeFrameThread(const std::shared_ptr<RouteMessage>& routeMessage) {
            if (wsSlotConnConfigMap.empty()) {
                return;
            } 
            if (*(routeMessage->fromWsgId) == *(routeMessage->toWsgId)) {
                return;
            }
            boost::asio::post(m_frame_encode_io_context, [this, routeMessage] {
                 handleRouteMessageOnEncodeThread(routeMessage);
            });
        }

        void WsSlotConnClientManager::handleRouteMessageOnEncodeThread(const std::shared_ptr<RouteMessage>& routeMessage) {
            message_ptr frameMessage = websocketpp::processor::prepare_data_frame_fast(routeMessage->msg);
            auto encodeFrame = std::make_shared<EncodedFrameMessage>();
            encodeFrame->encodedFrameMessage = frameMessage;
            encodeFrame->toWsgId = routeMessage->toWsgId;
            batchPostMessages.add(encodeFrame);
            startFlushBatchPostMessageTimer();
        }

      
        void WsSlotConnClientManager::handleFrameMessage(const std::shared_ptr<EncodedFrameMessage>& frameMessage) {
            if (!frameMessage->encodedFrameMessage->get_prepared()) {
                return;
            }
        
            auto connIt = wsConnMap.find(*(frameMessage->toWsgId));
            if (connIt != wsConnMap.end()) {
                queueFrameMessage(connIt->second, frameMessage->encodedFrameMessage);
                flushFrameMessageQueue(frameMessage->toWsgId);
            }
        }

        void WsSlotConnClientManager::queueFrameMessage(const std::shared_ptr<ws_connection_info>& conn, const message_ptr& encodeFrameMessage) {
             if (!conn->encodeFrameMessageQueue) {
                conn->encodeFrameMessageQueue = std::make_shared<std::queue<message_ptr>>();
            }
            conn->encodeFrameMessageQueue->push(encodeFrameMessage);
            conn->inMessageCount++;
        }

        void WsSlotConnClientManager::flushFrameMessageQueue(const std::shared_ptr<std::string>& wsgId) {
            auto connIt = wsConnMap.find(*wsgId);
            if (connIt == wsConnMap.end()) {
                return;
            }
            auto& connInfo = connIt->second;
            auto& conn = connInfo->conn;
            auto& encodeFrameMessageQueue = connInfo->encodeFrameMessageQueue;
            if (!encodeFrameMessageQueue) {
                return;
            }

            while (encodeFrameMessageQueue->size() >= 8*1024*1024) {
                encodeFrameMessageQueue->pop();
            }

             //如果节点一直连接不上，只缓存小部分消息。
            if (connInfo->retryConnectTimes >= 16) {
                while (encodeFrameMessageQueue->size() >= 256*1024) {
                    encodeFrameMessageQueue->pop();
                }
            }
            
            //如果节点一直连接不上，只缓存小部分消息。
            if (connInfo->retryConnectTimes >= 32) {
                while (encodeFrameMessageQueue->size() >= 128*1024) {
                    encodeFrameMessageQueue->pop();
                }
            }

            if (!conn) {
                return;
            }
            
            if (conn->get_state() != websocketpp::session::state::value::open) {
                return;
            }

            //统计速度
            if (connInfo->outRateClockTime != clockTime) {
                connInfo->outRateClockTime = clockTime;
                connInfo->outRate = 0;
            }

            //已经编码好数据，纯网络IO,无需限制速度，有数据有发送。
            while (!encodeFrameMessageQueue->empty())
            {
                auto& encodedFrameMessage = encodeFrameMessageQueue->front();
                conn->send_prepared_fast(encodedFrameMessage);
                encodeFrameMessageQueue->pop();
                connInfo->outMessageCount++;
                connInfo->outRate++;
                
            }
        }

    
        void WsSlotConnClientManager::handleRouteMessage(const std::shared_ptr<std::string>& msg,
                                const std::shared_ptr<std::string>& toWsgId,
                                const std::shared_ptr<std::string>& fromWsgId) {
            if(msg->empty()) { //only handle valid json
                return ;
            }
            if ((*toWsgId) == (*fromWsgId)) {
                return;
            }
            auto connIt = wsConnMap.find(*toWsgId);
            if (connIt != wsConnMap.end()) {
                queueMessage(connIt->second, msg);
                flushMessageQueue(toWsgId);
                return;
            }
        }
       
        void WsSlotConnClientManager::handleMessage(const std::shared_ptr<std::string> &msg, const std::shared_ptr<std::string> &fromWsgId, const bool needRoute) {
            if(msg->empty()) { //only handle valid json
                return ;
            }
            wsg::gateway::forward::forwardMessageToWsgGateway(msg, unPackProtocolParser, fromWsgId);
        }
    
       
        void WsSlotConnClientManager::queueMessage(const std::shared_ptr<ws_connection_info>& conn, const std::shared_ptr<std::string>& msg){
            if (!conn->messageQueue) {
                conn->messageQueue = std::make_shared<std::queue<std::shared_ptr<std::string>>>();
            }
            conn->messageQueue->push(msg);
            conn->inMessageCount++;
        }
        
    
        void WsSlotConnClientManager::flushMessageQueue(const std::shared_ptr<std::string> &toWsgId) {
            auto connIt = wsConnMap.find(*toWsgId);
            if (connIt == wsConnMap.end()) {
                return;
            }
            
            auto& connInfo = connIt->second;
            auto& messageQueue = connInfo->messageQueue;
            auto& conn = connInfo->conn;
            //没有消息
            if (!messageQueue) {
                return;
            }
        
            //8gb缓存，防止消息丢失。
            while (messageQueue->size() >= 8*1024*1024) {
                messageQueue->pop();
            }

            //如果节点一直连接不上，只缓存小部分消息。
            if (connInfo->retryConnectTimes >= 16) {
                while (messageQueue->size() >= 256*1024) {
                    messageQueue->pop();
                }
            }
            
            //如果节点一直连接不上，只缓存小部分消息。
            if (connInfo->retryConnectTimes >= 32) {
                while (messageQueue->size() >= 128*1024) {
                    messageQueue->pop();
                }
            }

            if (!conn) {
                return;
            }
            
            if (conn->get_state() != websocketpp::session::state::value::open) {
                return;
            }
            
            if (connInfo->outRateClockTime != clockTime) {
                connInfo->outRateClockTime = clockTime;
                connInfo->outRate = 0;
            }
            
            //暂时限制512MB每秒。
            if(connInfo->outRate >= 512*1024 || conn->get_queue_size() > (2*1024*1024)) {
                if (flushQueueTimer) {
                    return;
                }
                
                std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(plainClient->get_io_service());
                timer->expires_after(std::chrono::milliseconds(50));
                timer->async_wait([this, timer, toWsgId] (const boost::system::error_code& error_code){
                    if (error_code) {
                        std::cout << "WsSlotConnClientManager flushMessageQueue timer error code " << error_code.message() << std::endl;
                        return;
                    }

                    if (wsgBusSlotDebug) {
                        auto connIt2 = wsConnMap.find(*toWsgId);
                        if (connIt2->second->conn) {
                            std::cout << "WsSlotConnClientManager flushMessageQueue "<< *toWsgId
                            << " RATE " << connIt2->second->outRate
                            << " Buffer " << (connIt2->second->conn->get_buffered_amount())
                            << " Size " << connIt2->second->messageQueue->size()
                            << std::endl;
                        }
                    }
        
                    flushQueueTimer = nullptr;
                    flushMessageQueue(toWsgId);
                });
                flushQueueTimer = timer;
                return;
            }
            
            
            // 共用sendMessage，减少内存创建及释放开销。
            // 已经修改message类实现，和connection解耦。
            if (!sendMessage) {
                sendMessage = conn->get_message(websocketpp::frame::opcode::value::BINARY, 0);
            }
            //disable compress
            sendMessage->set_compressed(false);   

            //一次batch提交个数，共用sendMessage，减少内存创建及释放开销。
            for (int i=0; i<512; i++) {
                if (messageQueue->empty()) {
                    break;
                }
                auto& frontMessage = messageQueue->front();
                sendMessage->set_payload(std::move(*frontMessage));
                websocketpp::lib::error_code send_error = conn->send(sendMessage);
                if (send_error) {
                     *frontMessage = std::move(sendMessage->get_payload());
                    std::cout << "WsSlotConnClientManager wsgId " << *toWsgId << " send error "<< send_error
                     << " state "<< connIt->second->conn->get_state() << std::endl;
                    break;
                } else {
                    messageQueue->pop();
                    connInfo->outMessageCount++;
                    connInfo->outRate++;
                }
            }

            if (connInfo->outMessageCount == 1000*1000*4*2) {
               auto start = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
               std::cout << "send bench  inner send all end " << start << std::endl;
            }
            
            //队列非空的话，再次发送
            if (!messageQueue->empty()) {
                if (conn->get_state() == websocketpp::session::state::value::open) {
                    boost::asio::post(plainClient->get_io_service(), [this, toWsgId] {
                        flushMessageQueue(toWsgId);
                    });
                }
            }
            
        }
    
        void WsSlotConnClientManager::pingGatewaySlotTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(plainClient->get_io_service());
            //router核心应用，ping保持连接,防止连接假死。可以多ping，保持连接。最好不超过30秒
            timer->expires_after(std::chrono::seconds(15 + std::rand()%15));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << "WsSlotConnClientManager ping_connect_tls error code " << error_code.message() << std::endl;
                    return ;
                }
                for(auto wsIt = wsSlotConnConfigMap.begin(); wsIt != wsSlotConnConfigMap.end(); wsIt++) {
                   const auto& wsgId = wsIt->first;
                    auto connIt = wsConnMap.find(wsgId);
                    if (connIt != wsConnMap.end()) {
                        if (connIt->second->conn
                            && connIt->second->conn->get_state() == websocketpp::session::state::value::open) {
                            connIt->second->conn->ping("");
                            if (wsgBusSlotDebug) {
                                std::cout << "WsSlotConnClientManager ping_plain_connect keep alive " << connIt->first
                                << " in " << connIt->second->inMessageCount
                                << " out" << connIt->second->outMessageCount
                                << " outRate " << connIt->second->outRate << std::endl;
                            }
                        }
                    }
                }
                pingGatewaySlotTimer();
            });
        }
    
        void WsSlotConnClientManager::clockTimeUpdateTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(plainClient->get_io_service());
            timer->expires_after(std::chrono::milliseconds(1000));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << "WsSlotConnClientManager clock time update timer error code " << error_code.message() << std::endl;
                    return;
                }
                clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                clockTimeUpdateTimer();
            });
        }

        void WsSlotConnClientManager::frameEncodeThreadKeepRunningTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(m_frame_encode_io_context);
            timer->expires_after(std::chrono::milliseconds(6000));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    return;
                }
                frameEncodeThreadKeepRunningTimer();
            });
        }

        void WsSlotConnClientManager::startFlushBatchPostMessageTimer() {
            if (flushBatchMessageTimer != nullptr && flushBatchMessageTimer) {
                return;
            }
            flushBatchMessageTimer = std::make_shared<boost::asio::steady_timer>(m_frame_encode_io_context);
            flushBatchMessageTimer->expires_after(std::chrono::milliseconds(3)); //最大延迟3ms
            flushBatchMessageTimer->async_wait([this] (const boost::system::error_code& error_code){
                if (error_code) {
                    return;
                }
                batchPostMessages.flush();
                flushBatchMessageTimer = nullptr;
            });
        }


        void WsSlotConnClientManager::runFrameEncodeIoContext() {
            flushBatchMessageTimer = nullptr;
            batchPostMessages.setOnBatchMessageAction([this](std::shared_ptr<std::vector<std::shared_ptr<EncodedFrameMessage>>>& messages) {
                if (plainClient) {
                    boost::asio::post(plainClient->get_io_service(), [this, messages]() {
                        for(auto& encodeFrame : *messages) {
                            handleFrameMessage(encodeFrame);
                        }
                    });
                }
            });
            frameEncodeThreadKeepRunningTimer();
            m_frame_encode_io_context.run();
        } 
    
        void WsSlotConnClientManager::tryConnectGatewaySlotLater(const std::shared_ptr<std::string>& wsgId) {
            wsConnMap[*wsgId]->retryConnectTimes++;
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(plainClient->get_io_service());
            timer->expires_after(std::chrono::milliseconds(1000 + std::rand()%3000));
            timer->async_wait([this, timer, wsgId] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << wsgId << " WsSlotConnClientManager reconnect error code " << error_code.message() << std::endl;
                    return ;
                }
                connectGatewaySlot(wsgId);
            });
        }
        
    }
}
