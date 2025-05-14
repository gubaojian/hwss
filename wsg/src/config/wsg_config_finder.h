//
//  wsg_config_finder.h
//
//  Created by efurture on 2024/10/12.
//


#ifndef wsg_config_finder_h
#define wsg_config_finder_h
#include <vector>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>

#include "wsg_config.h"


namespace wsg {
    namespace config {
        struct ConfigFinder {
            //appid map with client
            std::unordered_map<std::string, wsg::config::Client> appIdClientsMap;
            
            //server serverAppId and server
            std::unordered_map<std::string, wsg::config::Server> appIdServersMap;
        
            //server routerAppId and router
            std::unordered_map<std::string, wsg::config::Router> appIdRoutersMap;

            //pusher pusherAppId and pusher
            std::unordered_map<std::string, wsg::config::Pusher> appIdPushersMap;
            
            //server connId and server info, fixed move to server finder/
            std::unordered_map<std::string, wsg::config::Server> connIdServersMap;
        };
    }
}



#endif /* wsg_config_finder.h */
