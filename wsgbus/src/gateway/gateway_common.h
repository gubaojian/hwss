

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
#include "turbob64.h"
#include "unpack_pack_protocol_parser.h"
#include "html/html_code.h"
#include "ip_matcher_pcre2.h"



namespace wsg {
    namespace gateway {

        namespace forward {
            bool forwardMessageToWsgGateway(const std::shared_ptr<std::string>& packMsg,
                              UnPackProtocolParser& unPackProtocolParser,
                              const std::shared_ptr<std::string>& from);
        }

        const uint8_t Role_Pusher = 3;


        inline std::string role_to_string(uint8_t role) {
            if (role == Role_Pusher) {
                return "pusher";
            }
            return "unknown";
        }



    }
}




#endif


