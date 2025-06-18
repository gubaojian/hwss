//
//  WsGatewayManager.hpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#ifndef WsGatewayManager_hpp
#define WsGatewayManager_hpp

#include <stdio.h>
#include "WsgSlotCommon.h"


extern std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;

/**
 * 处理ws协议的gateway连接Slot
 */
namespace wsg {
    namespace bus {
        class WsSlotManager {
            public:
                WsSlotManager()
                   : m_frame_encode_thread(&WsSlotManager::runFrameEncodeIoContext, this)
                {
                   
                }
                
                ~WsSlotManager() {
                    m_frame_encode_io_context.stop();
                    // 等待线程结束
                    if (m_frame_encode_thread.joinable()) {
                        m_frame_encode_thread.join();
                    }
                }
            public:
                void run();
                void postRouteMessage(const std::shared_ptr<std::string> &msg,
                                const std::shared_ptr<std::string>& toWsgId,
                                const std::shared_ptr<std::string>& fromWsgId);
            public: 
                void postRouteMessageToEncodeFrameThread(const std::shared_ptr<RouteMessage>& routeMessage); 

            public:
                void setSlotsMap(std::unordered_map<std::string,WsgSlot> map) {
                    wsSlotsMap = map;
                }
            private: //main io context
                void handleRouteMessage(const std::shared_ptr<std::string>& message,
                                   const std::shared_ptr<std::string>& toWsgId,
                                   const std::shared_ptr<std::string>& fromWsgId);
                void handleMessage(const std::shared_ptr<std::string>& message,
                                   const std::shared_ptr<std::string>& fromWsgId,
                                   const bool needRoute);
                 void queueMessage(const std::shared_ptr<ws_connection_info>& conn, const std::shared_ptr<std::string>& msg);
                 void flushMessageQueue(const std::shared_ptr<std::string>& wsgId);
                  
                 void handleFrameMessage(const std::shared_ptr<EncodedFrameMessage>& frameMessage);
                 void queueFrameMessage(const std::shared_ptr<ws_connection_info>& conn, const message_ptr& encodeFrameMessage);
                 void flushFrameMessageQueue(const std::shared_ptr<std::string>& wsgId);

                 void connectGatewaySlot(const std::shared_ptr<std::string>& connWsgId);
                 void tryConnectGatewaySlotLater(const std::shared_ptr<std::string>& wsgId);
                 void pingGatewaySlotTimer();
                 void clockTimeUpdateTimer();
            private: //  encode frame io context_t
                void frameEncodeTimeKeepRunningTimer();
                void runFrameEncodeIoContext() {
                     frameEncodeTimeKeepRunningTimer();
                     m_frame_encode_io_context.run();
                }  
                void handleRouteMessgaeOnEncodeThread(const std::shared_ptr<RouteMessage>& routeMessage);

            private: //main io context
                std::unordered_map<std::string,WsgSlot> wsSlotsMap;
                std::shared_ptr<plain_client> plainClient;
                std::unordered_map<std::string, std::shared_ptr<ws_connection_info>> wsConnMap;
                simdjson::ondemand::parser jsonParser;
                std::shared_ptr<boost::asio::steady_timer> flushQueueTimer;
                message_ptr sendMessage;
                int64_t clockTime; 
            private: // encode frame io context_t
                boost::asio::io_context m_frame_encode_io_context;
                std::thread m_frame_encode_thread;  
        };
    }
}

#endif /* WsGatewayManager_hpp */
