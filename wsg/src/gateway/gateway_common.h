

#ifndef gateway_common_h
#define gateway_common_h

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

#include "config/wsg_config.h"
#include "config/wsg_config_finder.h"
#include "config/wsg_config_parser.h"

#ifdef __GLIBC__
  #include <malloc.h>
#endif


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

        /**
         * custom socket data on per socket
         */
        struct WsgSocketData {
            uint8_t role;
            uint8_t proto_version; //自定义通信协议版本，默认json，admin 和router才生效。
            int64_t inMessageCount = 0;
            int64_t outMessageCount = 0;
            int64_t connectTime = 0; //连接时间
            int32_t inMessageCountPerSeconds = 0; //每秒钟消息数量
            int64_t inMessageCountClockTime = 0; //每秒钟消息数量
            int64_t receivePingTime = 0;
            std::string appId;
            std::string connId;
            std::string serverConnId;
            std::shared_ptr<std::queue<WsgMessage>> messageQueue = nullptr;
        };


         struct ClientFinderService {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;
            
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;
            
            //only router connId ws map
            std::unordered_map<std::string, void*> slotConnIdWsMap;

              //only pusher connId ws map
            std::unordered_map<std::string, void*> pusherConnIdWsMap;
            
            std::shared_ptr<std::vector<std::string>> slotConnIds;
            
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;
            
            
            //清理无效无消息的连接，仅针对appId和appToken能频繁创建连接，需要发消一个息认证的连接。
            // jwt指定conId方式通过服务端颁发jwtToken无需处理。
            std::queue<std::string> checkBadClientConnsQueue;
            
            //clock time
            int64_t clockTime;
        
        };  


        struct AdminFinderService {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;
            
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;
            
            //only router connId ws map
            std::unordered_map<std::string, void*> slotConnIdWsMap;

              //only pusher connId ws map
            std::unordered_map<std::string, void*> pusherConnIdWsMap;
            
            std::shared_ptr<std::vector<std::string>> slotConnIds;
            
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;
            
            
            //清理无效无消息的连接，仅针对appId和appToken能频繁创建连接，需要发消一个息认证的连接。
            // jwt指定conId方式通过服务端颁发jwtToken无需处理。
            std::queue<std::string> checkBadClientConnsQueue;
            
            //clock time
            int64_t clockTime;
        
        }; 


        struct PusherFinderService {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;
            
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;
            
            //only router connId ws map
            std::unordered_map<std::string, void*> slotConnIdWsMap;

              //only pusher connId ws map
            std::unordered_map<std::string, void*> pusherConnIdWsMap;
            
            std::shared_ptr<std::vector<std::string>> slotConnIds;
            
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;
            
            
            //清理无效无消息的连接，仅针对appId和appToken能频繁创建连接，需要发消一个息认证的连接。
            // jwt指定conId方式通过服务端颁发jwtToken无需处理。
            std::queue<std::string> checkBadClientConnsQueue;
            
            //clock time
            int64_t clockTime;
        
        }; 

        struct SlotFinderService {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;
            
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;
            
            //only router connId ws map
            std::unordered_map<std::string, void*> slotConnIdWsMap;

              //only pusher connId ws map
            std::unordered_map<std::string, void*> pusherConnIdWsMap;
            
            std::shared_ptr<std::vector<std::string>> slotConnIds;
            
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;
            
            
            //清理无效无消息的连接，仅针对appId和appToken能频繁创建连接，需要发消一个息认证的连接。
            // jwt指定conId方式通过服务端颁发jwtToken无需处理。
            std::queue<std::string> checkBadClientConnsQueue;
            
            //clock time
            int64_t clockTime;
        
        }; 

        //second clock time
        int64_t gatewaySecondClockTime; //will update by client gateway every second.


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


