//
//  WssSlotConnClientManager.cpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#include "WssSlotConnClientManager.hpp"

namespace wsg {
    namespace bus {


            std::string customSupportedCipherSuites(const std::string& supportedCipherSuites) {
                std::vector<std::string> supportedCipherSuitesList;
                size_t pos = 0;
                do {
                    auto end = supportedCipherSuites.find(':', pos);
                    if (end == std::string::npos) end = supportedCipherSuites.size();
                    auto cliper = supportedCipherSuites.substr(pos, end - pos);
                    supportedCipherSuitesList.push_back(cliper);
                    pos = end + 1;
                } while (pos < supportedCipherSuites.size());

                //优先的算法
                std::vector<std::string> preferSuitesList;
                preferSuitesList.emplace_back("TLS_AES_128_GCM_SHA256");

                std::vector<std::string> orderedSupportedCipherSuites;
                for (auto preferSuite : preferSuitesList) {
                    auto findIt = std::find(supportedCipherSuitesList.begin(), supportedCipherSuitesList.end(), preferSuite);
                    if (findIt != supportedCipherSuitesList.end()) {
                        orderedSupportedCipherSuites.push_back(preferSuite);
                    }
                }

                for (auto remainSuite : supportedCipherSuitesList) {
                    auto findIt = std::find(orderedSupportedCipherSuites.begin(), orderedSupportedCipherSuites.end(), remainSuite);
                    if (findIt == orderedSupportedCipherSuites.end()) {
                        orderedSupportedCipherSuites.push_back(remainSuite);
                    }
                }

                std::string customSupportedCipherSuites;
                for (auto orderedCipherSuite : orderedSupportedCipherSuites) {
                    customSupportedCipherSuites.append(orderedCipherSuite);
                    customSupportedCipherSuites.append(":");
                }
                customSupportedCipherSuites.resize(customSupportedCipherSuites.size() - 1);

                return  customSupportedCipherSuites;
            }

            void WssSlotConnClientManager::run() {
                if (wssSlotConnConfigMap.empty()) {
                    return;
                }
                clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                std::shared_ptr<tls_client> client = std::make_shared<tls_client>();
                websocketpp::lib::shared_ptr<boost::asio::ssl::context> ctx;
                tlsClient = client;
                try {
                    // Set logging to be pretty verbose (everything except message payloads)
                    client->set_access_channels(websocketpp::log::alevel::none);
                    client->clear_access_channels(websocketpp::log::alevel::none);
                    client->set_error_channels(websocketpp::log::alevel::none);
                    
                    // Initialize ASIO
                    client->init_asio();
                    
                    ctx = websocketpp::lib::make_shared<boost::asio::ssl::context>(boost::asio::ssl::context::tlsv13_client);
                    ctx->set_options(boost::asio::ssl::context::default_workarounds |
                                             boost::asio::ssl::context::no_sslv2 |
                                             boost::asio::ssl::context::no_sslv3 |
                                             boost::asio::ssl::context::no_compression |
                                             boost::asio::ssl::context::verify_peer);



                    //加载默认证书
                    ctx->set_default_verify_paths();
                    {//加载自定义证书
                        std::set<std::string> certFiles;
                        for(auto wssIt = wssSlotConnConfigMap.begin(); wssIt != wssSlotConnConfigMap.end(); wssIt++) {
                             auto certFile = wssIt->second.getConnectSlotServerCertFileName();
                             if (certFiles.find(certFile) != certFiles.end()) {
                                 continue;
                             }
                             if (!certFile.empty()) {
                                 boost::system::error_code ec;
                                 ctx->load_verify_file(certFile, ec);
                                 certFiles.insert(certFile);
                                 if (ec) {
                                     std::cout << "WssSlotConnClientManager error load certFile "
                                     << certFile
                                     << " error: " << ec.message()
                                     << std::endl;
                                 }
                             }
                        }
                    }

                    { //
                        //TLS1.3 套件
                        std::string customCliperSuites = customSupportedCipherSuites(OSSL_default_ciphersuites());
                        if (wsgBusSlotDebug) {
                            std::cout << "SSL_CTX_set_ciphersuites customCliperSuites " << customCliperSuites << std::endl;
                        }
                        if (SSL_CTX_set_ciphersuites(ctx->native_handle(), customCliperSuites.data()) != 1) {
                            std::cerr << "SSL_CTX_set_ciphersuites error " << std::endl;
                         }
                    }


                    client->set_tls_init_handler([=](websocketpp::connection_hdl hdl) {
                         return ctx;
                    });

                    client->set_tcp_init_handler([&client](websocketpp::connection_hdl hdl) {
                            auto conn = client->get_con_from_hdl(hdl);
                            if (!conn) {
                                std::cerr << "WssSlotConnClientManager client->get_con_from_hdl error" << std::endl;
                                return;
                            }
                            // 2. 获取底层 TCP socket（关键步骤）
                            auto& socket = conn->get_socket().next_layer();
                            // 3. 设置 socket 参数（带错误检查）
                            boost::system::error_code ec;
                            // 禁用 Nagle 算法
                            socket.set_option(websocketpp::lib::asio::ip::tcp::no_delay(true), ec);
                            if (ec) {
                                std::cerr << "WssSlotConnClientManager socket set tcp::no_delay failed " << ec.message() << std::endl;
                            }

                            // 启用 keep-alive
                            socket.set_option(websocketpp::lib::asio::socket_base::keep_alive(true), ec);
                            if (ec) {
                                std::cerr << "WssSlotConnClientManager socket set  keep-alive failed " << ec.message() << std::endl;
                            }

                            // 设置接收缓冲区
                            websocketpp::lib::asio::socket_base::receive_buffer_size recv_size(512 * 1024);
                            socket.set_option(recv_size, ec);
                            if (ec) {
                                std::cerr << "WssSlotConnClientManager socket set receive_buffer_size failed " << ec.message() << std::endl;
                            }

                            // 设置发送缓冲区
                            websocketpp::lib::asio::socket_base::send_buffer_size send_size(512 * 1024);
                            socket.set_option(send_size, ec);
                            if (ec) {
                                std::cerr << "WssSlotConnClientManager socket set send_buffer_size failed " << ec.message() << std::endl;
                            }
                            if (wsgDebug) {
                               std::cout << "WssSlotConnClientManager done config tcp parameter success " << std::endl;
                           }
                    });



                    for(auto wssIt = wssSlotConnConfigMap.begin(); wssIt != wssSlotConnConfigMap.end(); wssIt++) {
                        wssConnMap[wssIt->first] = std::make_shared<wss_connection_info>();
                        connectGatewaySlot(std::make_shared<std::string>(wssIt->first));
                    }
                    
                    pingGatewaySlotTimer();
                    clockTimeUpdateTimer();
                    
                    m_frame_encode_thread = std::make_shared<std::thread>(&WssSlotConnClientManager::runFrameEncodeIoContext, this);
                 
                    client->run();
                } catch (websocketpp::exception const & e) {
                    std::cout << "WssSlotConnClientManager connect websocket exception " << e.what()
                    << e.code() << std::endl;
                } catch (std::exception const & e) {
                    std::cout << "WssSlotConnClientManager connect websocket exception " << e.what() << std::endl;
                }
                m_frame_encode_io_context.stop();
                tlsClient = nullptr;
            }

            void WssSlotConnClientManager::stop() {
                m_frame_encode_io_context.stop();
                if (tlsClient) {
                   tlsClient->stop();
                }
                if (m_frame_encode_thread) {
                    if (m_frame_encode_thread->joinable()) {
                        m_frame_encode_thread->join();
                    }
                }
            }
            

        
            void WssSlotConnClientManager::connectGatewaySlot(const std::shared_ptr<std::string>& connWsgId) {
                auto findIt = wssSlotConnConfigMap.find(*connWsgId);
                if (findIt == wssSlotConnConfigMap.end()) {
                    return;
                }
                const config::ConnectWsgSlot& server = findIt->second;
                std::shared_ptr<tls_client> client = tlsClient;
                websocketpp::lib::error_code ec;
                tls_client::connection_ptr conn =  client->get_connection(server.getConnectSlotServerUrl(), ec);
                if (ec) {
                    std::cout << "WssSlotConnManager could not get_connection because: " << ec.message() << std::endl;
                    tryConnectGatewaySlotLater(connWsgId);
                    return;
                }
                tls_client::connection_weak_ptr weakConn = conn;

                if (!server.getConnectSlotServerIp().empty()) {
                    conn->set_conn_server_ip(server.getConnectSlotServerIp());
                }
                conn->set_open_handshake_timeout(60*1000);
                conn->set_close_handshake_timeout(120*1000);
                conn->set_pong_timeout(60*1000);
                conn->set_ping_handler([connWsgId](websocketpp::connection_hdl hdl, const std::string msg){
                    if (wsgBusSlotDebug) {
                      std::cout << "WssSlotConnClientManager ping handler " << *connWsgId << std::endl;
                    }
                    return true; //send pong response
                });
                
                conn->set_pong_timeout_handler([connWsgId](websocketpp::connection_hdl hdl, const std::string msg){
                    std::cout << "WssSlotConnClientManager wss ping timeout " << *connWsgId << std::endl;
                });

                
                conn->set_pong_handler([connWsgId](websocketpp::connection_hdl hdl, std::string msg){
                    if (wsgBusSlotDebug) {
                       std::cout << "WssSlotConnClientManager pong handler " << *connWsgId << std::endl;
                    }
                });
                
                conn->set_open_handler([this, weakConn, connWsgId](websocketpp::connection_hdl hdl){
                    std::cout << "WssSlotConnClientManager connect success " << *connWsgId << std::endl;
                    if (auto conn = weakConn.lock()) {
                        wssConnMap[*connWsgId]->conn = conn;
                        {
                            auto& tls_stream = conn->get_socket();
                            const SSL* ssl_ptr = tls_stream.native_handle(); // 获取 OpenSSL 原生 SSL 指针
                            const char* cipher_short = SSL_get_cipher(ssl_ptr);
                            const char* cipher_long = SSL_get_cipher_name(ssl_ptr);
                            std::cout << "WssSlotConnClientManager connection use TLS cliper name : " << cipher_short << " " << cipher_long << std::endl;
                            if (wsgBusSlotDebug && false) {
                                std::cout << "===== WssSlotConnClientManager supported cliper list ===== " << std::endl;
                                for (int i = 0; ; i++) {
                                    const char* cipher = SSL_get_cipher_list(ssl_ptr, i);
                                    if (!cipher) break;
                                    std::cout << "[" << i << "] " << cipher << std::endl;
                                }
                                std::cout << "==============================" << std::endl;
                            }
                        }
                    }
                     wssConnMap[*connWsgId]->retryConnectTimes = 0;
                     flushMessageQueue(connWsgId);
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
                    std::cout << "WssSlotConnClientManager failed wss connect try reconnect tls " << *connWsgId << std::endl;
                    auto it = wssConnMap.find(*connWsgId);
                    if (it != wssConnMap.end()) {
                        if (it->second->conn) {
                            it->second->conn = nullptr;
                        }
                    }
                    //shutdown不会关闭socket，手动关闭socket，
                    if (auto conn = weakConn.lock()) {
                        if (conn->get_socket().next_layer().is_open()) {
                            boost::system::error_code close_ec;
                            conn->get_socket().next_layer().close(close_ec);
                        }
                    }
                    tryConnectGatewaySlotLater(connWsgId);
                   
                });
                conn->set_close_handler([this,weakConn, connWsgId](websocketpp::connection_hdl hdl){
                    //connect will be free in inner
                    auto it = wssConnMap.find(*connWsgId);
                    if (it != wssConnMap.end()) {
                        if (it->second->conn) {
                            it->second->conn = nullptr;
                        }
                    }
                    //shutdown不会关闭socket，手动关闭socket，
                    if (auto conn = weakConn.lock()) {
                        if (conn->get_socket().next_layer().is_open()) {
                            boost::system::error_code close_ec;
                            conn->get_socket().next_layer().close(close_ec);
                        }
                    }
                    tryConnectGatewaySlotLater(connWsgId);
               
        
                });
                client->connect(conn);

            }
        
           void WssSlotConnClientManager::postRouteMessage(const std::shared_ptr<std::string> &msg,
                                         const std::shared_ptr<std::string>& toWsgId,
                                         const std::shared_ptr<std::string> &fromWsgId) {
                if(wssSlotConnConfigMap.empty()) {
                    return;
                }
                boost::asio::post(tlsClient->get_io_service(), [this, msg, toWsgId, fromWsgId] {
                    handleRouteMessage(msg, toWsgId, fromWsgId);
                });
            }

            void WssSlotConnClientManager::postRouteMessageToEncodeFrameThread(const std::shared_ptr<RouteMessage>& routeMessage) {
                if (wssSlotConnConfigMap.empty()) {
                    return;
                } 
                if (*(routeMessage->fromWsgId) == *(routeMessage->toWsgId)) {
                    return;
                }
                boost::asio::post(m_frame_encode_io_context, [this, routeMessage] {
                    handleRouteMessageOnEncodeThread(routeMessage);
                });
            }

            void WssSlotConnClientManager::handleRouteMessageOnEncodeThread(const std::shared_ptr<RouteMessage>& routeMessage) {
                message_ptr frameMessage = websocketpp::processor::prepare_data_frame_fast(routeMessage->msg);
                auto encodeFrame = std::make_shared<EncodedFrameMessage>();
                encodeFrame->encodedFrameMessage = frameMessage;
                encodeFrame->toWsgId = routeMessage->toWsgId;
                batchPostMessages.add(encodeFrame);
                startFlushBatchPostMessageTimer();
            }

        
            void WssSlotConnClientManager::handleFrameMessage(const std::shared_ptr<EncodedFrameMessage>& frameMessage) {
                if (!frameMessage->encodedFrameMessage->get_prepared()) {
                    return;
                }
            
                auto connIt = wssConnMap.find(*(frameMessage->toWsgId));
                if (connIt != wssConnMap.end()) {
                    queueFrameMessage(connIt->second, frameMessage->encodedFrameMessage);
                    flushFrameMessageQueue(frameMessage->toWsgId);
                }
            }

            void WssSlotConnClientManager::queueFrameMessage(const std::shared_ptr<wss_connection_info>& conn, const message_ptr& encodeFrameMessage) {
                if (!conn->encodeFrameMessageQueue) {
                    conn->encodeFrameMessageQueue = std::make_shared<std::queue<message_ptr>>();
                }
                conn->encodeFrameMessageQueue->push(encodeFrameMessage);
                conn->inMessageCount++;
            }

            void WssSlotConnClientManager::flushFrameMessageQueue(const std::shared_ptr<std::string>& wsgId) {
                auto connIt = wssConnMap.find(*wsgId);
                if (connIt == wssConnMap.end()) {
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

        
            void WssSlotConnClientManager::handleRouteMessage(const std::shared_ptr<std::string>& msg,
                                    const std::shared_ptr<std::string>& toWsgId,
                                    const std::shared_ptr<std::string>& fromWsgId) {
                if(msg->empty()) { //only handle valid json
                    return ;
                }
                if ((*toWsgId) == (*fromWsgId)) {
                    return;
                }
                auto connIt = wssConnMap.find(*toWsgId);
                if (connIt != wssConnMap.end()) {
                    queueMessage(connIt->second, msg);
                    flushMessageQueue(toWsgId);
                    return;
                }
            }
        
            void WssSlotConnClientManager::handleMessage(const std::shared_ptr<std::string> &msg,
                                                  const std::shared_ptr<std::string>& fromWsgId,
                                                  const bool needTryRoute) {
                if(msg->empty()) {
                   return ;
                }
                wsg::gateway::forward::forwardMessageToWsgGateway(msg, unPackProtocolParser, fromWsgId);
            }
        
        void WssSlotConnClientManager::queueMessage(const std::shared_ptr<wss_connection_info>& conn, const std::shared_ptr<std::string>& msg){
            if (!conn->messageQueue) {
                conn->messageQueue = std::make_shared<std::queue<std::shared_ptr<std::string>>>();
            }
            conn->messageQueue->push(msg);
            conn->inMessageCount++;
        }
        
        void WssSlotConnClientManager::flushMessageQueue(const std::shared_ptr<std::string> &toWsgId) {
            auto connIt = wssConnMap.find(*toWsgId);
            if (connIt == wssConnMap.end()) {
                return;
            }
            
            auto& connInfo = connIt->second;
            auto& messageQueue = connInfo->messageQueue;
            auto& conn = connInfo->conn;
            //没有消息
            if (!messageQueue) {
                return;
            }
            
            //4gb缓存，防止消息丢失。
            while (messageQueue->size() >= 4*1024*1024) {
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

            
            //连接已断开，暂时不处理，等待连接后再发起处理。
            if (!conn) {
                return;
            }
            
            //连接未open，暂时不处理，等待连接后再发起处理。
            if (conn->get_state()
                != websocketpp::session::state::value::open) {
                return;
            }
            
            if (connInfo->outRateClockTime != clockTime) {
                connInfo->outRateClockTime = clockTime;
                connInfo->outRate = 0;
            }
            
            //wss限制速度为60MB/S，超过速度限制，延迟100ms后再发送。速度过快底层可能不稳定。
            //openssl加密解密速度也就100-200MB/S
            if(connInfo->outRate >= 128*1024
                || conn->get_buffered_amount() > (128*1024*1024)) {
                if (flushQueueTimer) {
                    return;
                }
                std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(tlsClient->get_io_service());
                timer->expires_after(std::chrono::milliseconds(50));
                timer->async_wait([this, timer, toWsgId] (const boost::system::error_code& error_code){
                    if (error_code) {
                        std::cout << "WssSlotConnClientManager flushMessageQueue timer error code " << error_code.message() << std::endl;
                        return;
                    }
                    if (wsgBusSlotDebug) {
                        auto connIt2 = wssConnMap.find(*toWsgId);
                        if (connIt2->second->conn) {
                            std::cout << "WssSlotConnClientManager flushMessageQueue "<< *toWsgId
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
        
            //一次batch提交个数
            for(int i=0; i < 256; i++) {
                if (messageQueue->empty()){
                    break;
                }
                auto& frontMessage = messageQueue->front();
                sendMessage->set_payload(std::move(*frontMessage));
                websocketpp::lib::error_code send_error = connIt->second->conn->send(sendMessage);
                if (send_error) {
                     *frontMessage = std::move(sendMessage->get_payload());
                    std::cout << "WssSlotConnClientManager wsgId wss " << *toWsgId << " send error "<< send_error
                     << " state "<< connIt->second->conn->get_state() << std::endl;
                    break;
                } else {
                    messageQueue->pop();
                    connInfo->outMessageCount++;
                    connInfo->outRate++;
                }
            }
            
            //没有发送完成，下次继续调度发送。
            if (!messageQueue->empty()) {
                if (conn->get_state() == websocketpp::session::state::value::open) {
                    boost::asio::post(tlsClient->get_io_service(), [this, toWsgId] {
                        flushMessageQueue(toWsgId);
                    });
                }
            }
        }
        
        void WssSlotConnClientManager::pingGatewaySlotTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(tlsClient->get_io_service());
            //router核心应用，ping保持连接,防止连接假死。可以多ping，保持连接。最好不超过30秒
            timer->expires_after(std::chrono::seconds(15 + std::rand()%15));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << "WssSlotConnClientManager ping_connect_tls error code " << error_code.message() << std::endl;
                    return ;
                }
                for(auto wssIt = wssConnMap.begin();
                    wssIt != wssConnMap.end(); wssIt++) {
                    if (wssIt->second->conn
                        && wssIt->second->conn->get_state() == websocketpp::session::state::value::open) {
                        websocketpp::lib::error_code ec;
                        wssIt->second->conn->ping("", ec);
                        if (wsgBusSlotDebug) {
                            std::cout << "WssSlotConnClientManager ping_connect_tls keep alive " << wssIt->first
                            << " in " << wssIt->second->inMessageCount
                            << " out" << wssIt->second->outMessageCount
                            << " outRate " << wssIt->second->outRate << std::endl;
                        }
                    }
                }
                pingGatewaySlotTimer();
            });
        }
    
        void WssSlotConnClientManager::clockTimeUpdateTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(tlsClient->get_io_service());
            timer->expires_after(std::chrono::milliseconds(1000));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << "WssSlotConnClientManager clock time update timer error code " << error_code.message() << std::endl;
                    return;
                }
                clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                clockTimeUpdateTimer();
            });
        }

        void WssSlotConnClientManager::frameEncodeThreadKeepRunningTimer() {
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(m_frame_encode_io_context);
            timer->expires_after(std::chrono::milliseconds(6000));
            timer->async_wait([this, timer] (const boost::system::error_code& error_code){
                if (error_code) {
                    return;
                }
                frameEncodeThreadKeepRunningTimer();
            });
        }

        void WssSlotConnClientManager::startFlushBatchPostMessageTimer() {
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

        void WssSlotConnClientManager::runFrameEncodeIoContext() {
            flushBatchMessageTimer = nullptr;
            batchPostMessages.setOnBatchMessageAction([this](std::shared_ptr<std::vector<std::shared_ptr<EncodedFrameMessage>>>& messages) {
                if (tlsClient) {
                    boost::asio::post(tlsClient->get_io_service(), [this, messages]() {
                        for(auto& encodeFrame : *messages) {
                            handleFrameMessage(encodeFrame);
                        }
                    });
                }
            });
            frameEncodeThreadKeepRunningTimer();
            m_frame_encode_io_context.run();
        }
    
    
        void WssSlotConnClientManager::tryConnectGatewaySlotLater(const std::shared_ptr<std::string>& wsgId) {
            wssConnMap[*wsgId]->retryConnectTimes++;
            std::shared_ptr<boost::asio::steady_timer> timer = std::make_shared<boost::asio::steady_timer>(tlsClient->get_io_service());
            //slot数量不多，考虑网络抖动导致连接断开，尽快连接恢复即可。
            timer->expires_after(std::chrono::milliseconds(1000 + std::rand()%3000));
            timer->async_wait([this, timer, wsgId] (const boost::system::error_code& error_code){
                if (error_code) {
                    std::cout << wsgId << " reconnect error code " << error_code.message() << std::endl;
                    return ;
                }
                std::cout << "WssSlotConnClientManager try reconnect timer fired " << wsgId  << std::endl;
                connectGatewaySlot(wsgId);
            });
        }
    
    }
}
