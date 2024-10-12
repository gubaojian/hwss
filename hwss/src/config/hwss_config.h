//
//  hwss_config.h
//  https://app.quicktype.io/?l=c%2B%2B
//
//  Created by efurture on 2024/10/12.
//


#ifndef hwss_config_h
#define hwss_config_h

// file is generate by online tool: https://app.quicktype.io/?l=c%2B%2B
// https://app.quicktype.io/?l=c%2B%2B
// 类名 采用 Pascal Case
// 属性生成时采用驼峰命名 Camel

//  To parse this JSON data, first install
//
//      json.hpp  https://github.com/nlohmann/json
//
//  Then include this file, and then do
//
//     Config data = nlohmann::json::parse(jsonString);

#pragma once

#include <optional>
#include "json.hpp"

#include <optional>
#include <stdexcept>
#include <regex>

#ifndef NLOHMANN_OPT_HELPER
#define NLOHMANN_OPT_HELPER
namespace nlohmann {
    template <typename T>
    struct adl_serializer<std::shared_ptr<T>> {
        static void to_json(json & j, const std::shared_ptr<T> & opt) {
            if (!opt) j = nullptr; else j = *opt;
        }

        static std::shared_ptr<T> from_json(const json & j) {
            if (j.is_null()) return std::make_shared<T>(); else return std::make_shared<T>(j.get<T>());
        }
    };
    template <typename T>
    struct adl_serializer<std::optional<T>> {
        static void to_json(json & j, const std::optional<T> & opt) {
            if (!opt) j = nullptr; else j = *opt;
        }

        static std::optional<T> from_json(const json & j) {
            if (j.is_null()) return std::make_optional<T>(); else return std::make_optional<T>(j.get<T>());
        }
    };
}
#endif

namespace hwss {
    using nlohmann::json;

    #ifndef NLOHMANN_UNTYPED_hwss_HELPER
    #define NLOHMANN_UNTYPED_hwss_HELPER
    inline json get_untyped(const json & j, const char * property) {
        if (j.find(property) != j.end()) {
            return j.at(property).get<json>();
        }
        return json();
    }

    inline json get_untyped(const json & j, std::string property) {
        return get_untyped(j, property.data());
    }
    #endif

    #ifndef NLOHMANN_OPTIONAL_hwss_HELPER
    #define NLOHMANN_OPTIONAL_hwss_HELPER
    template <typename T>
    inline std::shared_ptr<T> get_heap_optional(const json & j, const char * property) {
        auto it = j.find(property);
        if (it != j.end() && !it->is_null()) {
            return j.at(property).get<std::shared_ptr<T>>();
        }
        return std::shared_ptr<T>();
    }

    template <typename T>
    inline std::shared_ptr<T> get_heap_optional(const json & j, std::string property) {
        return get_heap_optional<T>(j, property.data());
    }
    template <typename T>
    inline std::optional<T> get_stack_optional(const json & j, const char * property) {
        auto it = j.find(property);
        if (it != j.end() && !it->is_null()) {
            return j.at(property).get<std::optional<T>>();
        }
        return std::optional<T>();
    }

    template <typename T>
    inline std::optional<T> get_stack_optional(const json & j, std::string property) {
        return get_stack_optional<T>(j, property.data());
    }
    #endif

    class Client {
        public:
        Client() = default;
        virtual ~Client() = default;

        private:
        std::optional<std::string> appId;
        std::optional<std::string> appToken;
        std::optional<bool> needAuth;

        public:
        std::optional<std::string> getAppId() const { return appId; }
        void setAppId(std::optional<std::string> value) { this->appId = value; }

        std::optional<std::string> getAppToken() const { return appToken; }
        void setAppToken(std::optional<std::string> value) { this->appToken = value; }

        std::optional<bool> getNeedAuth() const { return needAuth; }
        void setNeedAuth(std::optional<bool> value) { this->needAuth = value; }
    };

    class Router {
        public:
        Router() = default;
        virtual ~Router() = default;

        private:
        std::optional<std::string> routerAppId;
        std::optional<std::string> routerToken;
        std::optional<std::string> authId;
        std::optional<std::string> authToken;
        std::optional<std::string> privateKey;
        std::optional<std::string> publicKey;
        std::optional<bool> checkAuthTime;

        public:
        std::optional<std::string> getRouterAppId() const { return routerAppId; }
        void setRouterAppId(std::optional<std::string> value) { this->routerAppId = value; }

        std::optional<std::string> getRouterToken() const { return routerToken; }
        void setRouterToken(std::optional<std::string> value) { this->routerToken = value; }

        std::optional<std::string> getAuthId() const { return authId; }
        void setAuthId(std::optional<std::string> value) { this->authId = value; }

        std::optional<std::string> getAuthToken() const { return authToken; }
        void setAuthToken(std::optional<std::string> value) { this->authToken = value; }

        std::optional<std::string> getPrivateKey() const { return privateKey; }
        void setPrivateKey(std::optional<std::string> value) { this->privateKey = value; }

        std::optional<std::string> getPublicKey() const { return publicKey; }
        void setPublicKey(std::optional<std::string> value) { this->publicKey = value; }

        std::optional<bool> getCheckAuthTime() const { return checkAuthTime; }
        void setCheckAuthTime(std::optional<bool> value) { this->checkAuthTime = value; }
    };

    class Server {
        public:
        Server() = default;
        virtual ~Server() = default;

        private:
        std::optional<std::vector<std::string>> clientAppIds;
        std::optional<std::string> serverAppId;
        std::optional<std::string> serverAppToken;
        std::optional<std::string> authId;
        std::optional<std::string> authToken;
        std::optional<std::string> privateKey;
        std::optional<std::string> publicKey;
        std::optional<bool> checkAuthTime;
        std::optional<std::string> enableRouter;

        public:
        std::optional<std::vector<std::string>> getClientAppIds() const { return clientAppIds; }
        void setClientAppIds(std::optional<std::vector<std::string>> value) { this->clientAppIds = value; }

        std::optional<std::string> getServerAppId() const { return serverAppId; }
        void setServerAppId(std::optional<std::string> value) { this->serverAppId = value; }

        std::optional<std::string> getServerAppToken() const { return serverAppToken; }
        void setServerAppToken(std::optional<std::string> value) { this->serverAppToken = value; }

        std::optional<std::string> getAuthId() const { return authId; }
        void setAuthId(std::optional<std::string> value) { this->authId = value; }

        std::optional<std::string> getAuthToken() const { return authToken; }
        void setAuthToken(std::optional<std::string> value) { this->authToken = value; }

        std::optional<std::string> getPrivateKey() const { return privateKey; }
        void setPrivateKey(std::optional<std::string> value) { this->privateKey = value; }

        std::optional<std::string> getPublicKey() const { return publicKey; }
        void setPublicKey(std::optional<std::string> value) { this->publicKey = value; }

        std::optional<bool> getCheckAuthTime() const { return checkAuthTime; }
        void setCheckAuthTime(std::optional<bool> value) { this->checkAuthTime = value; }

        std::optional<std::string> getEnableRouter() const { return enableRouter; }
        void setEnableRouter(std::optional<std::string> value) { this->enableRouter = value; }
    };

    class Config {
        public:
        Config() = default;
        virtual ~Config() = default;

        private:
        std::optional<std::string> hwssId;
        std::optional<std::string> protocol;
        std::optional<int64_t> port;
        std::optional<std::string> keyFileName;
        std::optional<std::string> certFileName;
        std::optional<std::string> passphrase;
        std::optional<int64_t> maxConnNum;
        std::optional<std::vector<Client>> clients;
        std::optional<std::vector<Server>> servers;
        std::optional<std::vector<Router>> routers;

        public:
        std::optional<std::string> getHwssId() const { return hwssId; }
        void setHwssId(std::optional<std::string> value) { this->hwssId = value; }

        std::optional<std::string> getProtocol() const { return protocol; }
        void setProtocol(std::optional<std::string> value) { this->protocol = value; }

        std::optional<int64_t> getPort() const { return port; }
        void setPort(std::optional<int64_t> value) { this->port = value; }

        std::optional<std::string> getKeyFileName() const { return keyFileName; }
        void setKeyFileName(std::optional<std::string> value) { this->keyFileName = value; }

        std::optional<std::string> getCertFileName() const { return certFileName; }
        void setCertFileName(std::optional<std::string> value) { this->certFileName = value; }

        std::optional<std::string> getPassphrase() const { return passphrase; }
        void setPassphrase(std::optional<std::string> value) { this->passphrase = value; }

        std::optional<int64_t> getMaxConnNum() const { return maxConnNum; }
        void setMaxConnNum(std::optional<int64_t> value) { this->maxConnNum = value; }

        std::optional<std::vector<Client>> getClients() const { return clients; }
        void setClients(std::optional<std::vector<Client>> value) { this->clients = value; }

        std::optional<std::vector<Server>> getServers() const { return servers; }
        void setServers(std::optional<std::vector<Server>> value) { this->servers = value; }

        std::optional<std::vector<Router>> getRouters() const { return routers; }
        void setRouters(std::optional<std::vector<Router>> value) { this->routers = value; }
    };
}

namespace hwss {
    void from_json(const json & j, Client & x);
    void to_json(json & j, const Client & x);

    void from_json(const json & j, Router & x);
    void to_json(json & j, const Router & x);

    void from_json(const json & j, Server & x);
    void to_json(json & j, const Server & x);

    void from_json(const json & j, Config & x);
    void to_json(json & j, const Config & x);

    inline void from_json(const json & j, Client& x) {
        x.setAppId(get_stack_optional<std::string>(j, "appId"));
        x.setAppToken(get_stack_optional<std::string>(j, "appToken"));
        x.setNeedAuth(get_stack_optional<bool>(j, "needAuth"));
    }

    inline void to_json(json & j, const Client & x) {
        j = json::object();
        if (x.getAppId()) {
            j["appId"] = x.getAppId();
        }
        if (x.getAppToken()) {
            j["appToken"] = x.getAppToken();
        }
        if (x.getNeedAuth()) {
            j["needAuth"] = x.getNeedAuth();
        }
    }

    inline void from_json(const json & j, Router& x) {
        x.setRouterAppId(get_stack_optional<std::string>(j, "routerAppId"));
        x.setRouterToken(get_stack_optional<std::string>(j, "routerToken"));
        x.setAuthId(get_stack_optional<std::string>(j, "authId"));
        x.setAuthToken(get_stack_optional<std::string>(j, "authToken"));
        x.setPrivateKey(get_stack_optional<std::string>(j, "privateKey"));
        x.setPublicKey(get_stack_optional<std::string>(j, "publicKey"));
        x.setCheckAuthTime(get_stack_optional<bool>(j, "checkAuthTime"));
    }

    inline void to_json(json & j, const Router & x) {
        j = json::object();
        if (x.getRouterAppId()) {
            j["routerAppId"] = x.getRouterAppId();
        }
        if (x.getRouterToken()) {
            j["routerToken"] = x.getRouterToken();
        }
        if (x.getAuthId()) {
            j["authId"] = x.getAuthId();
        }
        if (x.getAuthToken()) {
            j["authToken"] = x.getAuthToken();
        }
        if (x.getPrivateKey()) {
            j["privateKey"] = x.getPrivateKey();
        }
        if (x.getPublicKey()) {
            j["publicKey"] = x.getPublicKey();
        }
        if (x.getCheckAuthTime()) {
            j["checkAuthTime"] = x.getCheckAuthTime();
        }
    }

    inline void from_json(const json & j, Server& x) {
        x.setClientAppIds(get_stack_optional<std::vector<std::string>>(j, "clientAppIds"));
        x.setServerAppId(get_stack_optional<std::string>(j, "serverAppId"));
        x.setServerAppToken(get_stack_optional<std::string>(j, "serverAppToken"));
        x.setAuthId(get_stack_optional<std::string>(j, "authId"));
        x.setAuthToken(get_stack_optional<std::string>(j, "authToken"));
        x.setPrivateKey(get_stack_optional<std::string>(j, "privateKey"));
        x.setPublicKey(get_stack_optional<std::string>(j, "publicKey"));
        x.setCheckAuthTime(get_stack_optional<bool>(j, "checkAuthTime"));
        x.setEnableRouter(get_stack_optional<std::string>(j, "enableRouter"));
    }

    inline void to_json(json & j, const Server & x) {
        j = json::object();
        if (x.getClientAppIds()) {
            j["clientAppIds"] = x.getClientAppIds();
        }
        if (x.getServerAppId()) {
            j["serverAppId"] = x.getServerAppId();
        }
        if (x.getServerAppToken()) {
            j["serverAppToken"] = x.getServerAppToken();
        }
        if (x.getAuthId()) {
            j["authId"] = x.getAuthId();
        }
        if (x.getAuthToken()) {
            j["authToken"] = x.getAuthToken();
        }
        if (x.getPrivateKey()) {
            j["privateKey"] = x.getPrivateKey();
        }
        if (x.getPublicKey()) {
            j["publicKey"] = x.getPublicKey();
        }
        if (x.getCheckAuthTime()) {
            j["checkAuthTime"] = x.getCheckAuthTime();
        }
        if (x.getEnableRouter()) {
            j["enableRouter"] = x.getEnableRouter();
        }
    }

    inline void from_json(const json & j, Config& x) {
        x.setHwssId(get_stack_optional<std::string>(j, "hwssId"));
        x.setProtocol(get_stack_optional<std::string>(j, "protocol"));
        x.setPort(get_stack_optional<int64_t>(j, "port"));
        x.setKeyFileName(get_stack_optional<std::string>(j, "keyFileName"));
        x.setCertFileName(get_stack_optional<std::string>(j, "certFileName"));
        x.setPassphrase(get_stack_optional<std::string>(j, "passphrase"));
        x.setMaxConnNum(get_stack_optional<int64_t>(j, "maxConnNum"));
        x.setClients(get_stack_optional<std::vector<Client>>(j, "clients"));
        x.setServers(get_stack_optional<std::vector<Server>>(j, "servers"));
        x.setRouters(get_stack_optional<std::vector<Router>>(j, "routers"));
    }

    inline void to_json(json & j, const Config & x) {
        j = json::object();
        if (x.getHwssId()) {
            j["hwssId"] = x.getHwssId();
        }
        if (x.getProtocol()) {
            j["protocol"] = x.getProtocol();
        }
        if (x.getPort()) {
            j["port"] = x.getPort();
        }
        if (x.getKeyFileName()) {
            j["keyFileName"] = x.getKeyFileName();
        }
        if (x.getCertFileName()) {
            j["certFileName"] = x.getCertFileName();
        }
        if (x.getPassphrase()) {
            j["passphrase"] = x.getPassphrase();
        }
        if (x.getMaxConnNum()) {
            j["maxConnNum"] = x.getMaxConnNum();
        }
        if (x.getClients()) {
            j["clients"] = x.getClients();
        }
        if (x.getServers()) {
            j["servers"] = x.getServers();
        }
        if (x.getRouters()) {
            j["routers"] = x.getRouters();
        }
    }
}



#endif /* hwss_config.h */
