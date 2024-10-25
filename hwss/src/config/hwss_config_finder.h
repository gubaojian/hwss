//
//  hwss_config_finder.h
//
//  Created by efurture on 2024/10/12.
//


#ifndef hwss_config_finder_h
#define hwss_config_finder_h
#include <vector>
#include <map>
#include <string>
#include <memory>

#include "hwss_config.h"


namespace hwss {
    namespace config {
        struct ConfigFinder {
            //appid map with client
            std::unordered_map<std::string, hwss::config::Client> appIdClientsMap;
            
            //server adminAppId and server
            std::unordered_map<std::string, hwss::config::Server> appIdServersMap;
        };
    }
}



#endif /* hwss_config_finder.h */
