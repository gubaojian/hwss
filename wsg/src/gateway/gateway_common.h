

#ifndef gateway_common_h
#define gateway_common_h


#include "config/app_config.h"

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <iostream>
#include <queue>
#include <deque>
#include <memory>
#include <random>
#include <cmath>
#include <ctime>
#include <climits>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <thread>
#include "App.h"
#include "yyjson.h"
#include "json.hpp"
#include "tsl/robin_map.h"
#include "turbob64.h"
#include "jwt-cpp/jwt.h"
#include "ip_matcher_pcre2.h"
#include "config/wsg_config.h"
#include "config/wsg_config_finder.h"
#include "config/wsg_config_parser.h"
#include "pack_unpack_protocol.h"
#include "html/html_code.h"

#ifndef _WIN32
   #include <sys/socket.h>
#endif


//小消息合并，提升IO吞吐率。
#define SEND_BATCH_MESSAGE_SIZE  128

extern std::shared_ptr<wsg::config::Config> globalConfig;
extern std::shared_ptr<wsg::config::ConfigFinder> configFinder;



namespace wsg {
    namespace gateway {
        const uint8_t Role_Client = 0;
        const uint8_t Role_Admin = 1;
        const uint8_t Role_Slot = 2;
        const uint8_t Role_Pusher = 3;


        struct WsgMessage { //缓存的message。
            std::shared_ptr<std::string> msg;    //消息内容
            uWS::OpCode opCode; //消息格式
        };

        struct ForwardToAdminMessage {
            std::shared_ptr<std::string> message;
            std::shared_ptr<std::string> appId;
            size_t connIdHash;
        };

         struct ForwardToClientMessage {
            std::shared_ptr<std::string> message;
        };


        namespace forward {
            void forwardMessageToAdmin(std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardMessage);
            void forwardMessageToClient(std::shared_ptr<wsg::gateway::ForwardToClientMessage>& forwardToClientMessage);
        }







        inline std::string role_to_string(uint8_t role) {
            if (role == Role_Client) {
                return "client";
            } else if (role == Role_Admin) {
                return "admin";
            } else if (role == Role_Slot) {
                return "slot";
            } else if (role == Role_Pusher) {
                return "pusher";
            }
            return "unknown";
        }

    }
}




#endif


