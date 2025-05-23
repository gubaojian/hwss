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
        config->setWsgId(wsgId);
        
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
        
        int64_t maxConnNum = wsg_parse_json_get_int64(configJson, "maxConnNum");
        if (maxConnNum <= 0) {
            std::cout << "please config maxConnNum" << std::endl;
            return false;
        }
        
        std::string queryConnPwd = wsg_parse_json_get_string(configJson, "queryConnPwd");
        if (queryConnPwd.empty()) {
            return false;
        }
        
        config->setQueryConnPwd(queryConnPwd);
        config->setMaxConnNum(maxConnNum);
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
        for(int i=0; i<clientsJson.size(); i++) {
            auto& clientJson = clientsJson[i];
            auto appId = wsg_parse_json_get_string_or_number(clientJson, "appId");
            auto appToken = wsg_parse_json_get_string_or_number(clientJson, "appToken");
            if (appId.empty() || appToken.empty()) {
                return false;
            }
            std::string jwtSecret;
            if (clientJson.contains("jwtSecret")) {
                clientJson["jwtSecret"].get_to(jwtSecret);
                if (jwtSecret.size() < 32) {
                    std::cout <<"jwtSecret length at least be 32 byte" << std::endl;
                    return false;
                }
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
            client.setAppToken(appToken);
            client.setJwtSecret(jwtSecret);
            client.setLimitRatePerSecond(limitRatePerSecond);
            
            
            clients.emplace_back(client);
            configFinder->appIdClientsMap[appId] = client;
        }
    }
    
    
    //parse servers
    {
        auto serversJson = configJson["servers"];
        if (serversJson.is_null()) {
            std::cout << "please config servers array element" << std::endl;
            return false;
        }
        if (!serversJson.is_array()) {
            std::cout << "servers should be array element" << std::endl;
            return false;
        }
        auto& servers = config->getMutableServers();
        servers.clear();
        for(int i=0; i<serversJson.size(); i++) {
            auto& serverJson = serversJson[i];
            auto serverAppId = wsg_parse_json_get_string_or_number(serverJson, "serverAppId");
            auto serverAppToken = wsg_parse_json_get_string_or_number(serverJson, "serverAppToken");
            if (serverAppId.empty() || serverAppToken.empty()) {
                return false;
            }
            
            
            
            wsg::config::Server server;
            server.setServerAppId(serverAppId);
            server.setServerAppToken(serverAppToken);
            
            
            
            auto& servingClientAppIds = server.getMutableHandleClientAppIds();
            auto& servingClientAppIdsJson = serverJson["handleClientAppIds"];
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
            servers.emplace_back(server);
            configFinder->appIdServersMap[serverAppId] = server;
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
                auto pusherAppToken = wsg_parse_json_get_string_or_number(pusherJson, "pusherAppToken");
                if (pusherAppId.empty() || pusherAppToken.empty()) {
                    return false;
                }
                
                wsg::config::Pusher pusher;
                pusher.setPusherAppId(pusherAppId);
                pusher.setPusherAppToken(pusherAppToken);
                
                pushers.emplace_back(pusher);
                configFinder->appIdPushersMap[pusherAppId] = pusher;
            }
        }
    }
    
    
    //parse routers
    {
        auto routersJson = configJson["routers"];
        if (routersJson.is_null()) {
            std::cout << "waring router not config for wsg, message will not be router to other wsg via router" << std::endl;
            return true;
        }
        if (!routersJson.is_array()) {
            std::cout << "routers should be array element" << std::endl;
            return false;
        }
        auto& routers = config->getMutableRouters();
        routers.clear();
        for(int i=0; i<routersJson.size(); i++) {
            auto& routerJson = routersJson[i];
            auto routerAppId = wsg_parse_json_get_string_or_number(routerJson, "routerAppId");
            auto routerAppToken = wsg_parse_json_get_string_or_number(routerJson, "routerAppToken");
            if (routerAppId.empty() || routerAppToken.empty()) {
                return false;
            }
            
        
            wsg::config::Router router;
            router.setRouterAppId(routerAppId);
            router.setRouterAppToken(routerAppToken);
            
            routers.emplace_back(router);
            configFinder->appIdRoutersMap[routerAppId] = router;
        }
    }
    
    return true;
}

