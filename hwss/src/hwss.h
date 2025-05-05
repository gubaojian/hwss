//
//  hwss.h
//  hwss
//
//  Created by efurture on 2024/10/12.
//

#ifndef hwss_h
#define hwss_h
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <iostream>
#include <queue>
#include <memory>
#include <random>
#include <cmath>
#include "App.h"
#include "yyjson.h"
#include "json.hpp"
#include "tsl/robin_map.h"



#include "gflags/gflags.h"

#include "util/hwss_util.h"
#include "util/file_util.h"
#include "util/uuid_util.h"
#include "config/hwss_config.h"
#include "config/hwss_config_finder.h"
#include "config/hwss_config_parser.h"

DEFINE_string(config_file, "hwss_config.json",
                 "specify config filename for hwss, usage: hwss -config_file=hwss_config.json ");

//DEFINE_bool  (help,        false, "show help on all flags [tip: all flags can have two dashes]");


#define hwssDebug   true


/**
 * 采用传入config配置文件。
 */
#define usePassConfig  true


struct HwssMessage { //缓存的message。
    std::string msg;    //消息内容
    uWS::OpCode opCode; //消息格式
};

/**
 * custom socket data on per socket
 */
struct HwssSocketData {
    uint8_t role;
    uint8_t proto_version; //自定义通信协议版本，默认json，admin 和router才生效。
    int32_t countInSeconds;
    int64_t inMessageCount = 0;
    int64_t outMessageCount = 0;
    std::string appId;
    std::string connId;
    std::string serverConnId;
    std::shared_ptr<std::queue<HwssMessage>> messageQueue = nullptr;
};




namespace hwss {

        const uint8_t Role_Client = 0;
        const uint8_t Role_Admin = 1;
        const uint8_t Role_Router = 2;

        const uint8_t StatusUpgrade = 0;
        const uint8_t StatusAuthed = 2;

       


        struct ServiceFinder {
            //only client connId ws map,
            //tsl::robin_map fasted than std when data set largre
            tsl::robin_map<std::string,void*> clientConnIdWsMap;
            
            //only server connId ws map
            std::unordered_map<std::string, void*> serverConnIdWsMap;
            
            //only router connId ws map
            std::unordered_map<std::string, void*> routerConnIdWsMap;
            
            std::shared_ptr<std::vector<std::string>> routerConnIds;
            
            
            //client addId to servicing servers connIds
            std::unordered_map<std::string, std::shared_ptr<std::vector<std::string>>> appIdHandleServersMap;
            
            //server connId with load
            std::unordered_map<std::string, int32_t> serverLoadsMap;

            
        };

   
}


#endif /* hwss_h */
