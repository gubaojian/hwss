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
#include "util/file_util.h"
#include <boost/asio/ip/address.hpp>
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

std::string get_string_value(const nlohmann::json& value) {
    return value.get<std::string>();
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
        auto wsgBusId = wsg_parse_json_get_string_or_number(configJson, "wsgBusId");
        if(wsgBusId.empty()) {
            return false;
        }
        config->setWsgBusId(wsgBusId);

        std::string diagnosticToolPwd = wsg_parse_json_get_string(configJson, "diagnosticToolPwd");
        if (diagnosticToolPwd.empty()) {
            return false;
        }
        config->setDiagnosticToolPwd(diagnosticToolPwd);

        auto diagnosticToolIpWhitelist = configJson["diagnosticToolIpWhitelist"];
        if (!diagnosticToolIpWhitelist.is_null()) {
            if (diagnosticToolIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutableDiagnosticToolIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<diagnosticToolIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(diagnosticToolIpWhitelist[i]));
                }
            } else {
                std::cout << "diagnosticToolIpWhitelist should be string array" << std::endl;
                return false;
            }
        }

        auto wsgBusGatewayIpWhitelist = configJson["wsgBusGatewayIpWhitelist"];
        if (!wsgBusGatewayIpWhitelist.is_null()) {
            if (wsgBusGatewayIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutableWsgBusGatewayIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<wsgBusGatewayIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(wsgBusGatewayIpWhitelist[i]));
                }
            } else {
                std::cout << "wsgBusGatewayIpWhitelist should be string array" << std::endl;
                return false;
            }
        }

        int64_t wsgBusGatewayPort = wsg_parse_json_get_int64(configJson, "wsgBusGatewayPort");
        if (wsgBusGatewayPort <= 0) {
            return false;
        }
        config->setWsgBusGatewayPort(wsgBusGatewayPort);
        
        auto wsgBusGatewayProtocol = wsg_parse_json_get_string(configJson, "wsgBusGatewayProtocol");
        if(wsgBusGatewayProtocol.empty()) {
            return false;
        }
        if (!(wsgBusGatewayProtocol == "wss" || wsgBusGatewayProtocol== "ws")) {
            std::cout << "protocol " << wsgBusGatewayProtocol << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setWsgBusGatewayProtocol(wsgBusGatewayProtocol);

        if (wsgBusGatewayProtocol == "wss") {
            auto wsgBusGatewayKeyFileName = wsg_parse_json_get_string(configJson, "wsgBusGatewayKeyFileName");
            auto wsgBusGatewayCertFileName = wsg_parse_json_get_string(configJson, "wsgBusGatewayCertFileName");
            if (wsgBusGatewayKeyFileName.empty() || wsgBusGatewayCertFileName.empty()) {
                return false;
            }
            config->setWsgBusGatewayKeyFileName(wsgBusGatewayKeyFileName);
            config->setWsgBusGatewayCertFileName(wsgBusGatewayCertFileName);
            auto& wsgBusGatewayPassphrase = configJson["wsgBusGatewayPassphrase"];
            if (!wsgBusGatewayPassphrase.is_null()) {
                if (!wsgBusGatewayPassphrase.is_string()) {
                    std::cout <<"passphrase should be string type" << std::endl;
                    return false;
                }
                config->setWsgBusGatewayPassphrase(get_string_value(wsgBusGatewayPassphrase));
            }
        }
    }
    
     //parse pushers
     {
        if (configJson.contains("wsgBusGatewayPushers")) {
            auto pushersJson = configJson["wsgBusGatewayPushers"];
            if (!pushersJson.is_array()) {
                std::cout << "wsgBusGatewayPushers should be array element" << std::endl;
                return false;
            }
            auto& pushers = config->getMutableWsgBusGatewayPushers();
            pushers.clear();
            for(int i=0; i<pushersJson.size(); i++) {
                auto& pusherJson = pushersJson[i];
                auto pusherAppId = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppId");
                auto pusherAppSecret = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppSecret");
                if (pusherAppId.empty() || pusherAppSecret.empty()) {
                    return false;
                }
                
                wsg::bus::config::WsgBusGatewayPusher pusher;
                pusher.setPusherAppId(pusherAppId);
                pusher.setPusherAppSecret(pusherAppSecret);
                
                pushers.emplace_back(pusher);
                configFinder->appIdPushersMap[pusherAppId] = pusher;
            }
        }
    }
    
    
    //parse routers
    {
        auto connectWsgSlotsJson = configJson["connectWsgSlots"];
        if (connectWsgSlotsJson.is_null()) {
            std::cout << "waring connectWsgSlots not config for wsgbus, message will not be forward to other wsg via wsgbus" << std::endl;
            return true;
        }
        if (!connectWsgSlotsJson.is_array()) {
            std::cout << "connectWsgSlots should be array element" << std::endl;
            return false;
        }

        int64_t connectWsgSlotsThreadGroupNum = wsg_parse_json_get_int64(configJson, "connectWsgSlotsThreadGroupNum");
        if (connectWsgSlotsThreadGroupNum <= 0) {
            return false;
        }
        connectWsgSlotsThreadGroupNum = std::max<int64_t>(2, connectWsgSlotsThreadGroupNum);
        config->setConnectWsgSlotsThreadGroupNum(connectWsgSlotsThreadGroupNum);

        auto& connectWsgSlots = config->getMutableConnectWsgSlots();
        connectWsgSlots.clear();
        for(int i=0; i<connectWsgSlotsJson.size(); i++) {
            auto& connectWsgSlotJson = connectWsgSlotsJson[i];
            auto wsgId = wsg_parse_json_get_string_or_number(connectWsgSlotJson, "wsgId");
            auto connectSlotServerUrl = wsg_parse_json_get_string_or_number(connectWsgSlotJson, "connectSlotServerUrl");
            auto connectSlotServerIp = wsg_parse_json_get_string_or_number(connectWsgSlotJson, "connectSlotServerIp");
            if (wsgId.empty() || connectSlotServerUrl.empty() || connectSlotServerIp.empty()) {
                return false;
            }
            
            if (!(connectSlotServerUrl.starts_with("wss://")
                || connectSlotServerUrl.starts_with("ws://"))) {
                std::cout << "connectSlotServerUrl should be wss:// or ws:// url" << std::endl;
                return false;
            }

            if (connectSlotServerUrl.find("role=slot") < 0) {
                std::cout << "connectSlotServerUrl should contains role=slot" << std::endl;
                return false;
            }
            boost::system::error_code ec;
            boost::asio::ip::make_address(connectSlotServerIp, ec);
            if (ec) {
                std::cout << "connectSlotServerIp is invalid ip " << connectSlotServerIp << std::endl;
                return false;
            }
        
            wsg::bus::config::ConnectWsgSlot connectWsgSlot;
            connectWsgSlot.setWsgId(wsgId);
            connectWsgSlot.setConnectSlotServerUrl(connectSlotServerUrl);
            connectWsgSlot.setConnectSlotServerIp(connectSlotServerIp);
            if (connectWsgSlotJson.contains("connectSlotServerCertFileName")) {
                auto fileName = get_string_value(connectWsgSlotJson["connectSlotServerCertFileName"]);
                if (!wsg::bus::util::FileUtil::exists(fileName)) {
                    std::cout << "connectSlotServerCertFileName not exist" << fileName << std::endl;
                    return false;
                }
                connectWsgSlot.setConnectSlotServerCertFileName(fileName);
            }
            if (connectSlotServerUrl.starts_with("wss")) {
                connectWsgSlot.setWssProtocol(true);
            } else {
                connectWsgSlot.setWssProtocol(false);
            }
            connectWsgSlots.emplace_back(connectWsgSlot);
            if (configFinder->wsgIdSlotsMap.contains(wsgId)) {
                std::cout << "wsgId shout be unique " << wsgId << std::endl;
                return false;
            }
            configFinder->wsgIdSlotsMap[wsgId] = connectWsgSlot;
        }
    }
    
    return true;
}

