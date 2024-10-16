//
//  hwss_config_parser.h
//  hwss
//
//  Created by efurture on 2024/10/16.
//

#ifndef hwss_config_parser_h
#define hwss_config_parser_h
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <memory>

#include "hwss_config.h"
#include "json.hpp"


bool hwssParseConfig(const nlohmann::json& configJson, std::shared_ptr<hwss::config::Config>& globalConfig);


#endif /* hwss_config_parser_h */
