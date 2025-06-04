//
//  wsg_config_parser.h
//  wsg
//
//  Created by efurture on 2024/10/16.
//

#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <memory>

#include "wsg_bus_config_parser.h"
#include "json.hpp"

std::string wsg_parse_json_get_string(const nlohmann::json& json, const std::string& field) {
    std::string value;
    if (!json.contains(field)) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    auto fieldValue = json[field];
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    if (!fieldValue.is_string()) {
        std::cout << field << " should be string type" << std::endl;
        return value;
    }
    fieldValue.get_to(value);
    if (value.empty()) {
        std::cout << field << " value is empty, please config with none empty string" << std::endl;
        return value;
    }
    return value;
}

std::string wsg_parse_json_get_string_or_number(const nlohmann::json& json, const std::string& field) {
    std::string value;
    if (!json.contains(field)) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    auto fieldValue = json[field];
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    if (!(fieldValue.is_string() || fieldValue.is_number())) {
        std::cout << field << " should be number or string type" << std::endl;
        return value;
    }
    if (fieldValue.is_number()) {
        return std::to_string(fieldValue.get<int64_t>());
    }
    fieldValue.get_to(value);
    if (value.empty()) {
        std::cout << field << " value is empty, please config with none empty string" << std::endl;
        return value;
    }
    return value;
}

// only support array or number
std::string wsg_array_ele_to_string(const nlohmann::json& ele) {
    if (ele.is_number()) {
        return std::to_string(ele.get<int64_t>());
    }
    std::string value;
    ele.get_to(value);
    return value;
}

int64_t wsg_parse_json_get_int64(const nlohmann::json& json, const std::string& field) {
    if (!json.contains(field)) {
        std::cout << "please config " << field << " field" << std::endl;
        return -1;
    }
    auto fieldValue = json[field];
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return -1;
    }
    if (!fieldValue.is_number_integer()) {
        std::cout << field << " should be number int type" << std::endl;
        return -1;
    }
    int64_t fieldValueInt64;
    fieldValue.get_to(fieldValueInt64);
    if (fieldValueInt64 <= 0) {
        std::cout << field << " should be number integer bigger than zero" << std::endl;
        return -1;
    }
    return fieldValueInt64;
}


bool wsgBusParseConfig(const nlohmann::json& configJson, std::shared_ptr<wsg::bus::config::Config>& config,
    std::shared_ptr<wsg::bus::config::ConfigFinder>& configFinder) {
    if (configJson.is_discarded()) {
        std::cout << "json syntax error, please check json by tool: " << std::endl;
        std::cout << "https://jsonformatter.org/" << std::endl;
        return false;
    }
    //parse config
    {
        auto busId = wsg_parse_json_get_string_or_number(configJson, "busId");
        if(busId.empty()) {
            return false;
        }
        config->setBusId(busId);
        
        int64_t port = wsg_parse_json_get_int64(configJson, "port");
        if (port <= 0) {
            return false;
        }
        config->setPort(port);
        
        auto protocol = wsg_parse_json_get_string(configJson, "protocol");
        if(protocol.empty()) {
            return false;
        }
        if (!(protocol == "wss" || protocol == "ws")) {
            std::cout << "protocol " << protocol << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setProtocol(protocol);
        if (protocol == "wss") {
            auto keyFileName = wsg_parse_json_get_string(configJson, "keyFileName");
            auto certFileName = wsg_parse_json_get_string(configJson, "certFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setKeyFileName(keyFileName);
            config->setCertFileName(certFileName);
            auto passphrase = configJson["passphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"passphrase should be string type" << std::endl;
                    return false;
                }
                config->setPassphrase(nlohmann::to_string(passphrase));
            }
        }
        
        std::string queryConnPwd = wsg_parse_json_get_string(configJson, "queryConnPwd");
        if (queryConnPwd.empty()) {
            return false;
        }
        
        config->setQueryConnPwd(queryConnPwd);
    }
    
     //parse pushers
     {
        if (configJson.contains("pushers")) {
            auto pushersJson = configJson["pushers"];
            if (!pushersJson.is_array()) {
                std::cout << "pushers should be array element" << std::endl;
                return false;
            }
            auto& pushers = config->getMutablePushers();
            pushers.clear();
            for(int i=0; i<pushersJson.size(); i++) {
                auto& pusherJson = pushersJson[i];
                auto pusherAppId = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppId");
                auto pusherAppToken = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppToken");
                if (pusherAppId.empty() || pusherAppToken.empty()) {
                    return false;
                }
                
                wsg::bus::config::Pusher pusher;
                pusher.setPusherAppId(pusherAppId);
                pusher.setPusherAppToken(pusherAppToken);
                
                pushers.emplace_back(pusher);
                configFinder->appIdPushersMap[pusherAppId] = pusher;
            }
        }
    }
    
    
    //parse routers
    {
        auto connectWsgSlotsJson = configJson["connectWsgSlots"];
        if (connectWsgSlotsJson.is_null()) {
            std::cout << "waring connectWsgSlots not config for wsgbus, message will not be router to other wsg via wsgbus" << std::endl;
            return true;
        }
        if (!connectWsgSlotsJson.is_array()) {
            std::cout << "connectWsgSlots should be array element" << std::endl;
            return false;
        }
        auto& connectWsgSlots = config->getMutableConnectWsgSlots();
        connectWsgSlots.clear();
        for(int i=0; i<connectWsgSlotsJson.size(); i++) {
            auto& connectWsgSlotJson = connectWsgSlotsJson[i];
            auto wsgId = wsg_parse_json_get_string_or_number(connectWsgSlotJson, "wsgId");
            auto connectUrl = wsg_parse_json_get_string_or_number(connectWsgSlotJson, "connectUrl");
            if (wsgId.empty() || connectUrl.empty()) {
                return false;
            }
            
            if (!(connectUrl.starts_with("wss://")
                || connectUrl.starts_with("ws://"))) {
                std::cout << "connectUrl should be wss:// or ws:// url" << std::endl;
                return false;
            }
            if (connectUrl.find("role=slot") < 0) {
                std::cout << "connectUrl should contains role=slot" << std::endl;
                return false;
            }
        
            wsg::bus::config::ConnectWsgSlot connectWsgSlot;
            connectWsgSlot.setWsgId(wsgId);
            connectWsgSlot.setConnectUrl(connectUrl);
            if (connectUrl.starts_with("wss")) {
                connectWsgSlot.setWssProtocol(true);
            } else {
                connectWsgSlot.setWssProtocol(false);
            }
            connectWsgSlots.emplace_back(connectWsgSlot);
            configFinder->wsgIdSlotsMap[wsgId] = connectWsgSlot;
        }
    }
    
    return true;
}

