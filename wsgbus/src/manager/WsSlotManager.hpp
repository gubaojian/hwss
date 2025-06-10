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


/**
 * 处理ws协议的gateway连接Slot
 */
namespace wsg {
    namespace bus {
        class WsSlotManager {
            public:
              void run();
              void postRouteMessage(const std::shared_ptr<std::string> &msg,
                               const std::shared_ptr<std::string>& toWsgId,
                               const std::shared_ptr<std::string>& fromWsgId);
            public:
                void setSlotsMap(std::unordered_map<std::string,WsgSlot> map) {
                    wsSlotsMap = map;
                }
            private:
                void handleRouteMessage(const std::shared_ptr<std::string>& message,
                                   const std::shared_ptr<std::string>& toWsgId,
                                   const std::shared_ptr<std::string>& fromWsgId);
                void handleMessage(const std::shared_ptr<std::string>& message,
                                   const std::shared_ptr<std::string>& fromWsgId,
                                   const bool needRoute);
                 void queueMessage(const std::shared_ptr<ws_connection_info>& conn, const std::shared_ptr<std::string>& msg);
                 void flushMessageQueue(const std::shared_ptr<std::string>& wsgId);
                 void connectGatewaySlot(const std::shared_ptr<std::string>& connWsgId);
                 void tryConnectGatewaySlotLater(const std::shared_ptr<std::string>& wsgId);
                 void pingGatewaySlotTimer();
                 void clockTimeUpdateTimer();
            private:
                std::unordered_map<std::string,WsgSlot> wsSlotsMap;
                std::shared_ptr<plain_client> plainClient;
                std::unordered_map<std::string, std::shared_ptr<ws_connection_info>> wsConnMap;
                simdjson::ondemand::parser jsonParser;
                std::shared_ptr<boost::asio::steady_timer> flushQueueTimer;
                message_ptr sendMessage;
                int64_t clockTime;
        };
    }
}

#endif /* WsGatewayManager_hpp */
