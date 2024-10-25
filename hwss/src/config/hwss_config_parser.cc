//
//  hwss_config_parser.h
//  hwss
//
//  Created by efurture on 2024/10/16.
//

#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <memory>

#include "hwss_config_parser.h"
#include "json.hpp"

std::string hwss_parse_json_get_string(const nlohmann::json& json, const std::string& field) {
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

std::string hwss_parse_json_get_string_or_number(const nlohmann::json& json, const std::string& field) {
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
std::string hwss_array_ele_to_string(const nlohmann::json& ele) {
    if (ele.is_number()) {
        return std::to_string(ele.get<int64_t>());
    }
    std::string value;
    ele.get_to(value);
    return value;
}

int64_t hwss_parse_json_get_int64(const nlohmann::json& json, const std::string& field) {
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


bool hwssParseConfig(const nlohmann::json& configJson, std::shared_ptr<hwss::config::Config>& config,
    std::shared_ptr<hwss::config::ConfigFinder>& configFinder) {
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
        config->setHwssId(hwssId);
        
        int64_t port = hwss_parse_json_get_int64(configJson, "port");
        if (port <= 0) {
            return false;
        }
        config->setPort(port);
        
        auto protocol = hwss_parse_json_get_string(configJson, "protocol");
        if(protocol.empty()) {
            return false;
        }
        if (!(protocol == "wss" || protocol == "ws")) {
            std::cout << "protocol " << protocol << " is not supported, protocol only support wss or ws"  << std::endl;
            return false;
        }
        config->setProtocol(protocol);
        if (protocol == "wss") {
            auto keyFileName = hwss_parse_json_get_string(configJson, "keyFileName");
            auto certFileName = hwss_parse_json_get_string(configJson, "certFileName");
            if (keyFileName.empty() || certFileName.empty()) {
                return false;
            }
            config->setKeyFileName(keyFileName);
            config->setCertFileName(certFileName);
            //FIXME get public key from certFileName by c++ language
            //Improve verify key and cert
            auto passphrase = configJson["passphrase"];
            if (!passphrase.is_null()) {
                if (!passphrase.is_string()) {
                    std::cout <<"passphrase should be string type" << std::endl;
                    return false;
                }
                config->setPassphrase(nlohmann::to_string(passphrase));
            }
        }
        
        int64_t maxConnNum = hwss_parse_json_get_int64(configJson, "maxConnNum");
        if (maxConnNum <= 0) {
            return false;
        }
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
            auto appId = hwss_parse_json_get_string_or_number(clientJson, "appId");
            auto appToken = hwss_parse_json_get_string_or_number(clientJson, "appToken");
            if (appId.empty() || appToken.empty()) {
                return false;
            }
            //FIXME 增加每分钟连接格式
            hwss::config::Client client;
            client.setAppId(appId);
            client.setAppToken(appToken);
            
            
            auto& maxMsgCountPerSeconds = clientJson["maxMsgCountPerSeconds"];
            if (maxMsgCountPerSeconds.is_null()) {
                client.setMaxMsgCountPerSeconds(INT32_MAX);
            } else {
                if (!maxMsgCountPerSeconds.is_number()) {
                    std::cout <<"maxMsgCountPerSeconds should be number integer" << std::endl;
                    return false;
                }
                if(maxMsgCountPerSeconds.get<int64_t>() <= 0) {
                    std::cout <<"maxMsgCountPerSeconds should be number bigger than zero" << std::endl;
                    return false;
                }
                client.setMaxMsgCountPerSeconds(maxMsgCountPerSeconds.get<int64_t>());
            }
            
            auto& maxKbPerSeconds = clientJson["maxKbPerSeconds"];
            if (maxKbPerSeconds.is_null()) {
                client.setMaxKbPerSeconds(INT32_MAX);
            } else {
                if (!maxKbPerSeconds.is_number()) {
                    std::cout <<"maxKbPerSeconds should be number integer" << std::endl;
                    return false;
                }
                if(maxKbPerSeconds.get<int64_t>() <= 0) {
                    std::cout <<"maxKbPerSeconds should be number bigger than zero" << std::endl;
                    return false;
                }
                client.setMaxKbPerSeconds(maxKbPerSeconds.get<int64_t>());
            }
            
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
        auto& serevers = config->getMutableServers();
        serevers.clear();
        for(int i=0; i<serversJson.size(); i++) {
            auto& serverJson = serversJson[i];
            auto serverAppId = hwss_parse_json_get_string_or_number(serverJson, "serverAppId");
            auto serverAppToken = hwss_parse_json_get_string_or_number(serverJson, "serverAppToken");
            if (serverAppId.empty() || serverAppToken.empty()) {
                return false;
            }
            auto authId = hwss_parse_json_get_string_or_number(serverJson, "authId");
            auto authToken = hwss_parse_json_get_string_or_number(serverJson, "authToken");
            if (authId.empty() || authToken.empty()) {
                return false;
            }
            
            auto privateKey = hwss_parse_json_get_string(serverJson, "privateKey");
            auto publicKey = hwss_parse_json_get_string(serverJson, "publicKey");
            if (privateKey.empty() || publicKey.empty()) {
                return false;
            }
            
            
            hwss::config::Server server;
            server.setServerAppId(serverAppId);
            server.setServerAppToken(serverAppToken);
            server.setAuthId(authId);
            server.setAuthToken(authId);
            server.setPrivateKey(privateKey);
            server.setPublicKey(publicKey);
            
            auto checkAuthTime = serverJson["checkAuthTime"];
            if (checkAuthTime.is_null()) {
                server.setCheckAuthTime(true);
            } else {
                if (!checkAuthTime.is_boolean()) {
                    std::cout <<"checkAuthTime should be boolean type" << std::endl;
                    return false;
                }
                server.setCheckAuthTime(checkAuthTime.get<bool>());
            }
            
            auto enableRouter = serverJson["enableRouter"];
            if (enableRouter.is_null()) {
                server.setEnableRouter(true);
            } else {
                if (!enableRouter.is_boolean()) {
                    std::cout <<"enableRouter should be boolean type" << std::endl;
                    return false;
                }
                server.setEnableRouter(enableRouter.get<bool>());
            }
            
            auto& servingClientAppIds = server.getMutableServingClientAppIds();
            auto& servingClientAppIdsJson = serverJson["servingClientAppIds"];
            if (!servingClientAppIdsJson.is_null()) {
                if (!servingClientAppIdsJson.is_array()) {
                    std::cout <<"servingClientAppIds should be array type" << std::endl;
                    return false;
                }
                for(int si=0; si < servingClientAppIdsJson.size(); si++) {
                    auto& ele = servingClientAppIdsJson[si];
                    if (!(ele.is_string() || ele.is_number())) {
                        std::cout <<"servingClientAppIds elements should be number or string type" << std::endl;
                        return false;
                    }
                    auto clientAppId = hwss_array_ele_to_string(ele);
                    if (!clientAppId.empty()) {
                        servingClientAppIds.emplace_back(clientAppId);
                    }
                }
            }
            serevers.emplace_back(server);
            configFinder->appIdServersMap[serverAppId] = server;
        }
    }
    
    
    //parse servers
    {
        auto routersJson = configJson["routers"];
        if (routersJson.is_null()) {
            std::cout << "waring router not config for hwss, message will not be router to other hwss via router client" << std::endl;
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
            auto routerAppId = hwss_parse_json_get_string_or_number(routerJson, "routerAppId");
            auto routerAppToken = hwss_parse_json_get_string_or_number(routerJson, "routerAppToken");
            if (routerAppId.empty() || routerAppToken.empty()) {
                return false;
            }
            auto authId = hwss_parse_json_get_string_or_number(routerJson, "authId");
            auto authToken = hwss_parse_json_get_string_or_number(routerJson, "authToken");
            if (authId.empty() || authToken.empty()) {
                return false;
            }
            
            auto privateKey = hwss_parse_json_get_string(routerJson, "privateKey");
            auto publicKey = hwss_parse_json_get_string(routerJson, "publicKey");
            if (privateKey.empty() || publicKey.empty()) {
                return false;
            }
            
            
            hwss::config::Router router;
            router.setRouterAppId(routerAppId);
            router.setRouterToken(routerAppToken);
            router.setAuthId(authId);
            router.setAuthToken(authId);
            router.setPrivateKey(privateKey);
            router.setPublicKey(publicKey);
            
            auto checkAuthTime = routerJson["checkAuthTime"];
            if (checkAuthTime.is_null()) {
                router.setCheckAuthTime(true);
            } else {
                if (!checkAuthTime.is_boolean()) {
                    std::cout <<"checkAuthTime should be boolean type" << std::endl;
                    return false;
                }
                router.setCheckAuthTime(checkAuthTime.get<bool>());
            }
            routers.emplace_back(router);
        }
    }
    
    return true;
}

