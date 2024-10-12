//
//  hwss.h
//  hwss
//
//  Created by efurture on 2024/10/12.
//

#ifndef hwss_h
#define hwss_h
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <memory>
#include "App.h"
#include "yyjson.h"
#include "json.hpp"



#include "gflags/gflags.h"


#include "util/file_util.h"
#include "config/hwss_config.h"


DEFINE_string(config_file, "hwss_config.json",
                 "specify config filename for hwss, usage: hwss -config_file=hwss_config.json ");
/**
DEFINE_bool  (help,        false, "show help on all flags [tip: all flags can have two dashes]");

 */

#endif /* hwss_h */
