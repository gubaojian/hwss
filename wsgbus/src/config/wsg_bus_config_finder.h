//
//  wsg_config_finder.h
//
//  Created by efurture on 2024/10/12.
//


#ifndef wsg_bus_config_finder_h
#define wsg_bus_config_finder_h
#include <vector>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>

#include "wsg_bus_config.h"


namespace wsg {
    namespace bus {
    namespace config {
        struct ConfigFinder {
            //pusher pusherAppId and pusher
            std::unordered_map<std::string, wsg::bus::config::WsgBusGatewayPusher> appIdPushersMap;
            
            // wsgId 和 connect slot映射。
            std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> wsgIdSlotsMap;


        };
    }
}
}



#endif /* wsg_config_finder.h */
