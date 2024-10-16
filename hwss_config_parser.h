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


std::string hwss_parse_json_get_string(const nlohmann::json& json, const std::string& field);
std::string hwss_parse_json_get_string_or_number(const nlohmann::json& json, const std::string& field);
int64_t hwss_parse_json_get_int64(const nlohmann::json& json, const std::string& field);
bool hwssParseConfig(const nlohmann::json& configJson, std::shared_ptr<hwss::config::Config>& globalConfig);

std::string hwss_parse_json_get_string(const nlohmann::json& json, const std::string& field) {
    auto fieldValue = json[field];
    std::string value;
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    if (!fieldValue.is_string()) {
        std::cout << field << " should be string type" << std::endl;
        return value;
    }
    fieldValue.get_to(value);
    return value;
}

std::string hwss_parse_json_get_string_or_number(const nlohmann::json& json, const std::string& field) {
    auto fieldValue = json[field];
    std::string value;
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return value;
    }
    if (!(fieldValue.is_string() || fieldValue.is_number())) {
        std::cout << field << " should be number or string type" << std::endl;
        return value;
    }
    return nlohmann::to_string(fieldValue);
}

int64_t hwss_parse_json_get_int64(const nlohmann::json& json, const std::string& field) {
    auto fieldValue = json[field];
    if(fieldValue.is_null()) {
        std::cout << "please config " << field << " field" << std::endl;
        return -1;
    }
    if (!fieldValue.is_number_integer()) {
        std::cout << field << " should be number integer" << std::endl;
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


bool hwssParseConfig(const nlohmann::json& configJson, std::shared_ptr<hwss::config::Config>& globalConfig) {
    if (configJson.is_discarded()) {
        std::cout << "json syntax error, please check json by tool: " << std::endl;
        std::cout << "https://jsonformatter.org/" << std::endl;
        return false;
    }
    //parse config
    {
        auto hwssId = hwss_parse_json_get_string_or_number(configJson, "hwssId");
        if(hwssId.empty()) {
            return false;
        }
        globalConfig->setHwssId(hwssId);
        
        int64_t port = hwss_parse_json_get_int64(configJson, "port");
        if (port <= 0) {
            return false;
        }
        globalConfig->setPort(port);
        
        auto protocol = hwss_parse_json_get_string(configJson, "protocol");
        if(protocol.empty()) {
            return false;
        }
        if (!(protocol == "wss" || protocol == "ws")) {
            std::cout << "protocol " << protocol << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        globalConfig->setProtocol(protocol);
        if (protocol == "wss") {
            auto keyFileName = hwss_parse_json_get_string(configJson, "keyFileName");
            auto certFileName = hwss_parse_json_get_string(configJson, "certFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            globalConfig->setKeyFileName(keyFileName);
            globalConfig->setCertFileName(certFileName);
            //Improve verify key and cert
            auto passphrase = configJson["passphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"passphrase should be string type" << std::endl;
                    return false;
                }
                globalConfig->setPassphrase(nlohmann::to_string(passphrase));
            }
        }
        
        int64_t maxConnNum = hwss_parse_json_get_int64(configJson, "maxConnNum");
        if (maxConnNum <= 0) {
            return false;
        }
        globalConfig->setMaxConnNum(maxConnNum);
    }
    
    //parse clients
    {
        auto clientsJson = configJson["clients"];
        if (clientsJson.is_null()) {
            std::cout << "please config clients array element" << std::endl;
            return false;
        }
        if (!clientsJson.is_array()) {
            std::cout << "clients should be array element" << std::endl;
            return false;
        }
        auto& clients = globalConfig->getMutableClients();
        clients.clear();
        for(int i=0; i<clientsJson.size(); i++) {
            auto& clientJson = clientsJson[i];
            auto appId = hwss_parse_json_get_string_or_number(clientJson, "appId");
            auto appToken = hwss_parse_json_get_string_or_number(clientJson, "appToken");
            if (appId.empty() || appToken.empty()) {
                return false;
            }
            hwss::config::Client client;
            client.setAppId(appId);
            client.setAppToken(appToken);
            clients.emplace_back(client);
        }
    }
    
    return true;
}





#endif /* hwss_config_parser_h */
