//
//  WssSlotConnClientManager.hpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#ifndef WssSlotConnClientManager_hpp
#define WssSlotConnClientManager_hpp
#include <stdio.h>
#include "WsgSlotClientCommon.h"

/**
 * 处理wss协议的gateway连接Slot
 */
namespace wsg {
    namespace bus {
        class WssSlotConnClientManager {
           public:
                WssSlotConnClientManager()
                : batchPostMessages(1024)
                {
                   
                }
                
                ~WssSlotConnClientManager() {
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
                wssSlotConnConfigMap = map;
            }
        private:
            void handleRouteMessage(const std::shared_ptr<std::string>& message,
                               const std::shared_ptr<std::string>& toWsgId,
                               const std::shared_ptr<std::string>& fromWsgId);
            void handleMessage(const std::shared_ptr<std::string>& message,
                               const std::shared_ptr<std::string>& fromWsgId,
                               const bool needTryRoute);
            void queueMessage(const std::shared_ptr<wss_connection_info>& conn, const std::shared_ptr<std::string>& msg);
            void flushMessageQueue(const std::shared_ptr<std::string>& wsgId);

            void handleFrameMessage(const std::shared_ptr<EncodedFrameMessage>& frameMessage);
            void queueFrameMessage(const std::shared_ptr<wss_connection_info>& conn, const message_ptr& encodeFrameMessage);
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
          private:
              std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> wssSlotConnConfigMap;
              std::shared_ptr<tls_client> tlsClient;
              std::unordered_map<std::string, std::shared_ptr<wss_connection_info>> wssConnMap;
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

#endif /* WssSlotConnClientManager_hpp */
