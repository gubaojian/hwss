//
//  WssGatewayManager.hpp
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//

#ifndef WssGatewayManager_hpp
#define WssGatewayManager_hpp
#include <stdio.h>
#include "WsgSlotCommon.h"

/**
 * 处理wss协议的gateway连接Slot
 */
namespace wsg {
    namespace bus {
        class WssSlotManager {
          public:
            void run();
            void postMessage(const std::shared_ptr<std::string> &msg,
                             const std::shared_ptr<std::string>& fromWsgId);
        public:
            void setSlotsMap(std::unordered_map<std::string,WsgSlot> map) {
                wssSlotsMap = map;
            }
          private:
            void handleMessage(const std::shared_ptr<std::string>& message,
                               const std::shared_ptr<std::string>& fromWsgId,
                               const bool needTryRoute);
            void connectGatewaySlot(const std::string& connWsgId);
            void pingGatewaySlotTimer();
            void clockTimeUpdateTimer();
            void tryConnectGatewaySlotLater(const std::string& wsgId);
            void queueMessage(const std::shared_ptr<wss_connection_info>& conn, const std::shared_ptr<std::string>& msg);
            void flushMessageQueue(const std::string& wsgId);
          private:
            std::unordered_map<std::string,WsgSlot> wssSlotsMap;
            std::shared_ptr<tls_client> tlsClient;
            std::unordered_map<std::string, std::shared_ptr<wss_connection_info>> wssConnMap;
            simdjson::ondemand::parser jsonParser;
            std::shared_ptr<boost::asio::steady_timer> flushQueueTimer;
            int64_t clockTime;
            
        };
    }
}

#endif /* WssGatewayManager_hpp */
