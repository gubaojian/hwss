#ifndef wsg_bus_h
#define wsg_bus_h

#include <string>
#include <iostream>
#include <uuid/uuid.h>
#include <chrono>
#include <map>
#include <set>
#include <cstdlib>
#include <unistd.h>
#include "gflags/gflags.h"
#include "manager/WsgSlotCommon.h"
#include "manager/WsSlotManager.hpp"
#include "manager/WssSlotManager.hpp"



DEFINE_string(config_file, "wsgbus_config.json",
                 "specify config filename for wsgbus, usage: wsgbus -config_file=wsgbus_config.json ");


#define wsgBusDebug  true


/**
 * 采用传入config配置文件。
 */
#define useDebugConfig false

#endif /* wsg_bus.h */