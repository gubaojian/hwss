//
//  WsGatewayManager.hpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#ifndef WsSlotConnClientManager_hpp
#define WsSlotConnClientManager_hpp

#include <stdio.h>
#include "WsgSlotClientCommon.h"
#include "../gateway/gateway_common.h"


/**
 * 处理ws协议的gateway连接Slot
 */
namespace wsg {
    namespace bus {
        class WsSlotConnClientManager {
            public:
                WsSlotConnClientManager()
                : batchPostMessages(1024)
                {
                   
                }
            
                ~WsSlotConnClientManager() {
                    stop();
                }
            public:
                void run();
                void stop();
                void postRouteMessage(const std::shared_ptr<std::string> &msg,
                                const std::shared_ptr<std::string>& toWsgId,
                                const std::shared_ptr<std::string>& fromWsgId);
            public: 
                void postRouteMessageToEncodeFrameThread(const std::shared_ptr<RouteMessage>& routeMessage); 

            public:
                void setSlotConnConfigMap(std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> map) {
                    wsSlotConnConfigMap = map;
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
                void frameEncodeThreadKeepRunningTimer();
                void startFlushBatchPostMessageTimer();
                void runFrameEncodeIoContext(); 
                void handleRouteMessageOnEncodeThread(const std::shared_ptr<RouteMessage>& routeMessage);

            private: //main io context
                std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> wsSlotConnConfigMap;
                std::shared_ptr<plain_client> plainClient;
                std::unordered_map<std::string, std::shared_ptr<ws_connection_info>> wsConnMap;
                wsg::gateway::UnPackProtocolParser unPackProtocolParser;
                std::shared_ptr<boost::asio::steady_timer> flushQueueTimer;
                message_ptr sendMessage;
                int64_t clockTime; 
            private: // encode frame io context_t
                boost::asio::io_context m_frame_encode_io_context;
                std::shared_ptr<std::thread> m_frame_encode_thread;
                BatchPostMessage<std::shared_ptr<EncodedFrameMessage>> batchPostMessages;
                std::shared_ptr<boost::asio::steady_timer> flushBatchMessageTimer;
        };
    }
}

#endif /* WsSlotConnClientManager_hpp */
