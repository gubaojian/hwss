//
//  hwss_config_finder.h
//
//  Created by efurture on 2024/10/12.
//


#ifndef hwss_config_finder_h
#define hwss_config_finder_h
#include <vector>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>

#include "hwss_config.h"


namespace hwss {
    namespace config {
        struct ConfigFinder {
            //appid map with client
            std::unordered_map<std::string, hwss::config::Client> appIdClientsMap;
            
            //server serverAppId and server
            std::unordered_map<std::string, hwss::config::Server> appIdServersMap;
        
            //server routerAppId and router
            std::unordered_map<std::string, hwss::config::Router> appIdRoutersMap;
            
            //server connId and server info, fixed move to server finder/
            std::unordered_map<std::string, hwss::config::Server> connIdServersMap;
        };
    }
}



#endif /* hwss_config_finder.h */
