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

#include "wsg_config_parser.h"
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


bool wsgParseConfig(const nlohmann::json& configJson, std::shared_ptr<wsg::config::Config>& config,
    std::shared_ptr<wsg::config::ConfigFinder>& configFinder) {
    if (configJson.is_discarded()) {
        std::cout << "json syntax error, please check json by tool: " << std::endl;
        std::cout << "https://jsonformatter.org/" << std::endl;
        return false;
    }
    //parse config
    {
        auto wsgId = wsg_parse_json_get_string_or_number(configJson, "wsgId");
        if(wsgId.empty()) {
            return false;
        }
        if (wsgId.find('"') != std::string::npos) {
            std::cout << "wsgId syntax error, should only contains number and ascii char" << std::endl;
            return false;
        }
        if (wsgId.size() > 128) {
            std::cout << "wsgId max length is 128" << std::endl;
            return false;
        }
        config->setWsgId(wsgId);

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
       
    }

    //client config
    {
        int64_t clientGatewayPort = wsg_parse_json_get_int64(configJson, "clientGatewayPort");
        if (clientGatewayPort <= 0) {
            return false;
        }
        config->setClientGatewayPort(clientGatewayPort);
        
        auto clientGatewayProtocol = wsg_parse_json_get_string(configJson, "clientGatewayProtocol");
        if(clientGatewayProtocol.empty()) {
            return false;
        }
        if (!(clientGatewayProtocol == "wss" || clientGatewayProtocol == "ws")) {
            std::cout <<  "clientGatewayProtocol " << clientGatewayProtocol  << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setClientGatewayProtocol(clientGatewayProtocol );
        if (clientGatewayProtocol == "wss") {
            auto keyFileName = wsg_parse_json_get_string(configJson, "clientGatewayKeyFileName");
            auto certFileName = wsg_parse_json_get_string(configJson, "clientGatewayCertFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setClientGatewayKeyFileName(keyFileName);
            config->setClientGatewayCertFileName(certFileName);
            auto passphrase = configJson["clientGatewayPassphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"clientGatewayPassphrase should be string type" << std::endl;
                    return false;
                }
                config->setClientGatewayPassphrase(get_string_value(passphrase));
            }
        }
        
        int64_t clientGatewayMaxConnNum = wsg_parse_json_get_int64(configJson, "clientGatewayMaxConnNum");
        if (clientGatewayMaxConnNum <= 0) {
            std::cout << "please config clientGatewayMaxConnNum" << std::endl;
            return false;
        }
        config->setClientGatewayMaxConnNum(clientGatewayMaxConnNum);

        auto clientGatewayIpWhitelist = configJson["clientGatewayIpWhitelist"];
        if (!clientGatewayIpWhitelist.is_null()) {
            if (clientGatewayIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutableClientGatewayIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<clientGatewayIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(clientGatewayIpWhitelist[i]));
                }
            } else {
               std::cout << "clientGatewayIpWhitelist should be string array" << std::endl;
               return false;
            }
        }
        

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
        auto& clients = config->getMutableClients();
        clients.clear();
        for(size_t i=0; i<clientsJson.size(); i++) {
            auto& clientJson = clientsJson[i];
            auto appId = wsg_parse_json_get_string_or_number(clientJson, "appId");
            auto appSecret = wsg_parse_json_get_string_or_number(clientJson, "appSecret");
            if (appId.empty() || appSecret.empty()) {
                return false;
            }
            std::string jwtSecret = wsg_parse_json_get_string_or_number(clientJson, "jwtSecret");
            if (jwtSecret.size() < 32) {
                std::cout <<"jwtSecret length at least be 32 byte" << std::endl;
                return false;
            }
            int64_t limitRatePerSecond = 0;
            if (clientJson.contains("limitRatePerSecond")) {
                auto fieldValue =  clientJson["limitRatePerSecond"];
                if (!fieldValue.is_number_integer()) {
                    std::cout <<"limitRatePerSecond should be number int type" << std::endl;
                    return false;
                }
                fieldValue.get_to(limitRatePerSecond);
            }

            
            
            //FIXME 增加每分钟连接格式
            wsg::config::Client client;
            client.setAppId(appId);
            client.setAppSecret(appSecret);
            client.setJwtSecret(jwtSecret);
            client.setLimitRatePerSecond(limitRatePerSecond);
            
            clients.emplace_back(client);
            configFinder->appIdClientsMap[appId] = client;
        }
    }


    //admin config
    {
        int64_t adminGatewayPort = wsg_parse_json_get_int64(configJson, "adminGatewayPort");
        if (adminGatewayPort <= 0) {
            return false;
        }
        config->setAdminGatewayPort(adminGatewayPort);
        
        auto adminGatewayProtocol = wsg_parse_json_get_string(configJson, "adminGatewayProtocol");
        if(adminGatewayProtocol.empty()) {
            return false;
        }
        if (!(adminGatewayProtocol == "wss" || adminGatewayProtocol == "ws")) {
            std::cout <<  "adminGatewayProtocol " << adminGatewayProtocol  << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setAdminGatewayProtocol(adminGatewayProtocol);
        if (adminGatewayProtocol == "wss") {
            auto keyFileName = wsg_parse_json_get_string(configJson, "adminGatewayKeyFileName");
            auto certFileName = wsg_parse_json_get_string(configJson, "adminGatewayCertFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setAdminGatewayKeyFileName(keyFileName);
            config->setAdminGatewayCertFileName(certFileName);
            auto passphrase = configJson["adminGatewayPassphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"adminGatewayPassphrase should be string type" << std::endl;
                    return false;
                }
                config->setAdminGatewayPassphrase(get_string_value(passphrase));
            }
        }
        

        auto adminGatewayIpWhitelist = configJson["adminGatewayIpWhitelist"];
        if (!adminGatewayIpWhitelist.is_null()) {
            if (adminGatewayIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutableAdminGatewayIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<adminGatewayIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(adminGatewayIpWhitelist[i]));
                }
            } else {
               std::cout << "adminGatewayIpWhitelist should be string array" << std::endl;
               return false;
            }
        }
        
    }
    
    
    //parse servers
    {
        auto adminsJson = configJson["admins"];
        if (adminsJson.is_null()) {
            std::cout << "please config admins array element" << std::endl;
            return false;
        }
        if (!adminsJson.is_array()) {
            std::cout << "servers should be array element" << std::endl;
            return false;
        }
        auto& admins = config->getMutableAdmins();
        admins.clear();
        for(int i=0; i<adminsJson.size(); i++) {
            auto& adminJson = adminsJson[i];
            auto adminAppId = wsg_parse_json_get_string_or_number(adminJson, "adminAppId");
            auto adminAppSecret = wsg_parse_json_get_string_or_number(adminJson, "adminAppSecret");
            if (adminAppId.empty() || adminAppSecret.empty()) {
                return false;
            }
            
            
        
            wsg::config::Admin admin;
            admin.setAdminAppId(adminAppId);
            admin.setAdminAppSecret(adminAppSecret);
            
            
            
            auto& servingClientAppIds = admin.getMutableHandleClientAppIds();
            auto& servingClientAppIdsJson = adminJson["handleClientAppIds"];
            if (!servingClientAppIdsJson.is_null()) {
                if (!servingClientAppIdsJson.is_array()) {
                    std::cout <<"handleClientAppIds should be array type" << std::endl;
                    return false;
                }
                for(int si=0; si < servingClientAppIdsJson.size(); si++) {
                    auto& ele = servingClientAppIdsJson[si];
                    if (!(ele.is_string() || ele.is_number())) {
                        std::cout <<"handleClientAppIds elements should be number or string type" << std::endl;
                        return false;
                    }
                    auto clientAppId = wsg_array_ele_to_string(ele);
                    if (!clientAppId.empty()) {
                        servingClientAppIds.emplace_back(clientAppId);
                    }
                }
            }
            admins.emplace_back(admin);
            configFinder->appIdAdminsMap[adminAppId] = admin;
        }
    }

     //pusher config
    {
        int64_t pusherGatewayPort = wsg_parse_json_get_int64(configJson, "pusherGatewayPort");
        if (pusherGatewayPort <= 0) {
            return false;
        }
        config->setPusherGatewayPort(pusherGatewayPort);
        
        auto pusherGatewayProtocol = wsg_parse_json_get_string(configJson, "pusherGatewayProtocol");
        if(pusherGatewayProtocol.empty()) {
            return false;
        }
        if (!(pusherGatewayProtocol == "wss" || pusherGatewayProtocol == "ws")) {
            std::cout <<  "pusherGatewayProtocol " << pusherGatewayProtocol  << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setPusherGatewayProtocol(pusherGatewayProtocol);
        if (pusherGatewayProtocol == "wss") {
            auto keyFileName = wsg_parse_json_get_string(configJson, "pusherGatewayKeyFileName");
            auto certFileName = wsg_parse_json_get_string(configJson, "pusherGatewayCertFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setPusherGatewayKeyFileName(keyFileName);
            config->setPusherGatewayCertFileName(certFileName);
            auto passphrase = configJson["pusherGatewayPassphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"pusherGatewayPassphrase should be string type" << std::endl;
                    return false;
                }
                config->setPusherGatewayPassphrase(get_string_value(passphrase));
            }
        }
        

        auto pusherGatewayIpWhitelist = configJson["pusherGatewayIpWhitelist"];
        if (!pusherGatewayIpWhitelist.is_null()) {
            if (pusherGatewayIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutablePusherGatewayIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<pusherGatewayIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(pusherGatewayIpWhitelist[i]));
                }
            } else {
               std::cout << "pusherGatewayIpWhitelist should be string array" << std::endl;
               return false;
            }
        } 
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
                auto pusherAppSecret = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppSecret");
                if (pusherAppId.empty() || pusherAppSecret.empty()) {
                    return false;
                }
                
                wsg::config::Pusher pusher;
                pusher.setPusherAppId(pusherAppId);
                pusher.setPusherAppSecret(pusherAppSecret);
                
                pushers.emplace_back(pusher);
                configFinder->appIdPushersMap[pusherAppId] = pusher;
            }
        }
    }
    
     //slot config
    {
        int64_t slotGatewayPort = wsg_parse_json_get_int64(configJson, "slotGatewayPort");
        if (slotGatewayPort <= 0) {
            return false;
        }
        config->setSlotGatewayPort(slotGatewayPort);
        
        auto slotGatewayProtocol = wsg_parse_json_get_string(configJson, "slotGatewayProtocol");
        if(slotGatewayProtocol.empty()) {
            return false;
        }
        if (!(slotGatewayProtocol == "wss" || slotGatewayProtocol == "ws")) {
            std::cout <<  "slotGatewayProtocol " << slotGatewayProtocol  << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setSlotGatewayProtocol(slotGatewayProtocol);
        if (slotGatewayProtocol == "wss") {
            auto keyFileName = wsg_parse_json_get_string(configJson, "slotGatewayKeyFileName");
            auto certFileName = wsg_parse_json_get_string(configJson, "slotGatewayCertFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setSlotGatewayKeyFileName(keyFileName);
            config->setSlotGatewayCertFileName(certFileName);
            auto passphrase = configJson["slotGatewayPassphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"slotGatewayPassphrase should be string type" << std::endl;
                    return false;
                }
                config->setSlotGatewayPassphrase(get_string_value(passphrase));
            }
        }
        

        auto slotGatewayIpWhitelist = configJson["slotGatewayIpWhitelist"];
        if (!slotGatewayIpWhitelist.is_null()) {
            if (slotGatewayIpWhitelist.is_array()) {
                auto& ipWhitelists = config->getMutableSlotGatewayIpWhitelist();
                ipWhitelists.clear();
                for(size_t i=0; i<slotGatewayIpWhitelist.size(); i++) {
                    ipWhitelists.push_back(get_string_value(slotGatewayIpWhitelist[i]));
                }
            } else {
               std::cout << "slotGatewayIpWhitelist should be string array" << std::endl;
               return false;
            }
        } 

    }

    
    //parse slots
    {
        auto busSlotsJson = configJson["slots"];
        if (busSlotsJson.is_null()) {
            std::cout << "waring slots gateway not config for wsg, message will not be route to wsg via wsgbus" << std::endl;
            return true;
        }
        if (!busSlotsJson.is_array()) {
            std::cout << "slots should be array element" << std::endl;
            return false;
        }
        auto& busSlots = config->getMutableSlots();
        busSlots.clear();
        for(int i=0; i<busSlotsJson.size(); i++) {
            auto& slotJson = busSlotsJson[i];
            auto slotAppId = wsg_parse_json_get_string_or_number(slotJson, "slotAppId");
            auto slotAppSecret = wsg_parse_json_get_string_or_number(slotJson, "slotAppSecret");
            if (slotAppId.empty() || slotAppSecret.empty()) {
                return false;
            }
            
        
            wsg::config::Slot buslot;
            buslot.setSlotAppId(slotAppId);
            buslot.setSlotAppSecret(slotAppSecret);
            
            busSlots.emplace_back(buslot);
            configFinder->appIdBusSlotsMap[slotAppId] = buslot;
        }
    }
    
    return true;
}

