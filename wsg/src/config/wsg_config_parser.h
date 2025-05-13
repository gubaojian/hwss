//
//  wsg_config_parser.h
//  wsg
//
//  Created by efurture on 2024/10/16.
//

#ifndef wsg_config_parser_h
#define wsg_config_parser_h
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <memory>

#include "wsg_config.h"
#include "config/wsg_config_finder.h"
#include "json.hpp"


bool wsgParseConfig(const nlohmann::json& configJson, std::shared_ptr<wsg::config::Config>& globalConfig,
    std::shared_ptr<wsg::config::ConfigFinder>& configFinder);


#endif /* wsg_config_parser_h */
