#ifndef wsg_bus_h
#define wsg_bus_h

#include <string>
#include <iostream>
#include <uuid/uuid.h>
#include <chrono>
#include <map>
#include <set>
#include <queue>
#include <deque>
#include <memory>
#include <random>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <cstdlib>
#include <thread>
#include <unistd.h>
#include "gflags/gflags.h"
#include "json.hpp"
#include "yyjson.h"
#include "App.h"
#include "manager/WsgSlotCommon.h"
#include "manager/WsSlotManager.hpp"
#include "manager/WssSlotManager.hpp"
#include "config/wsg_bus_config.h"
#include "config/wsg_bus_config_finder.h"
#include "config/wsg_bus_config_parser.h"
#include "util/file_util.h"
#include "util/uuid_util.h"
#include "util/query_parse.h"

#ifdef __GLIBC__
 #include <malloc.h>
#endif

DEFINE_string(config_file, "wsgbus_config.json",
                 "specify config filename for wsgbus, usage: wsgbus -config_file=wsgbus_config.json ");



#ifdef NDEBUG
   #define wsgBusDebug false
#else
   #define wsgBusDebug true
#endif

/**
 * 采用传入config配置文件。
 */
#define useDebugConfig false


const uint8_t Role_Pusher = 3;


inline std::string role_to_string(uint8_t role) {
    if (role == Role_Pusher) {
        return "pusher";
    }
    return "unknown";
}


/**
 * glic内存分配有缓存，程序释放了内存，但glibc缓存了，未归还给系统，
 * 定期trim一次，把缓存内存归还给系统。
 **/
void wsgTrimHeapMemory() {
    #ifdef __GLIBC__
        malloc_trim(0)
    #endif
}

#endif /* wsg_bus.h */
