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
        std::optional<std::string> app_id;
        std::optional<std::string> app_token;
        std::optional<bool> need_auth;

        public:
        std::optional<std::string> get_app_id() const { return app_id; }
        void set_app_id(std::optional<std::string> value) { this->app_id = value; }

        std::optional<std::string> get_app_token() const { return app_token; }
        void set_app_token(std::optional<std::string> value) { this->app_token = value; }

        std::optional<bool> get_need_auth() const { return need_auth; }
        void set_need_auth(std::optional<bool> value) { this->need_auth = value; }
    };

    class Router {
        public:
        Router() = default;
        virtual ~Router() = default;

        private:
        std::optional<std::string> router_app_id;
        std::optional<std::string> router_token;
        std::optional<std::string> auth_id;
        std::optional<std::string> auth_token;
        std::optional<std::string> private_key;
        std::optional<std::string> public_key;
        std::optional<bool> check_auth_time;

        public:
        std::optional<std::string> get_router_app_id() const { return router_app_id; }
        void set_router_app_id(std::optional<std::string> value) { this->router_app_id = value; }

        std::optional<std::string> get_router_token() const { return router_token; }
        void set_router_token(std::optional<std::string> value) { this->router_token = value; }

        std::optional<std::string> get_auth_id() const { return auth_id; }
        void set_auth_id(std::optional<std::string> value) { this->auth_id = value; }

        std::optional<std::string> get_auth_token() const { return auth_token; }
        void set_auth_token(std::optional<std::string> value) { this->auth_token = value; }

        std::optional<std::string> get_private_key() const { return private_key; }
        void set_private_key(std::optional<std::string> value) { this->private_key = value; }

        std::optional<std::string> get_public_key() const { return public_key; }
        void set_public_key(std::optional<std::string> value) { this->public_key = value; }

        std::optional<bool> get_check_auth_time() const { return check_auth_time; }
        void set_check_auth_time(std::optional<bool> value) { this->check_auth_time = value; }
    };

    class Server {
        public:
        Server() = default;
        virtual ~Server() = default;

        private:
        std::optional<std::vector<std::string>> client_app_ids;
        std::optional<std::string> server_app_id;
        std::optional<std::string> server_app_token;
        std::optional<std::string> auth_id;
        std::optional<std::string> auth_token;
        std::optional<std::string> private_key;
        std::optional<std::string> public_key;
        std::optional<bool> check_auth_time;
        std::optional<std::string> enable_router;

        public:
        std::optional<std::vector<std::string>> get_client_app_ids() const { return client_app_ids; }
        void set_client_app_ids(std::optional<std::vector<std::string>> value) { this->client_app_ids = value; }

        std::optional<std::string> get_server_app_id() const { return server_app_id; }
        void set_server_app_id(std::optional<std::string> value) { this->server_app_id = value; }

        std::optional<std::string> get_server_app_token() const { return server_app_token; }
        void set_server_app_token(std::optional<std::string> value) { this->server_app_token = value; }

        std::optional<std::string> get_auth_id() const { return auth_id; }
        void set_auth_id(std::optional<std::string> value) { this->auth_id = value; }

        std::optional<std::string> get_auth_token() const { return auth_token; }
        void set_auth_token(std::optional<std::string> value) { this->auth_token = value; }

        std::optional<std::string> get_private_key() const { return private_key; }
        void set_private_key(std::optional<std::string> value) { this->private_key = value; }

        std::optional<std::string> get_public_key() const { return public_key; }
        void set_public_key(std::optional<std::string> value) { this->public_key = value; }

        std::optional<bool> get_check_auth_time() const { return check_auth_time; }
        void set_check_auth_time(std::optional<bool> value) { this->check_auth_time = value; }

        std::optional<std::string> get_enable_router() const { return enable_router; }
        void set_enable_router(std::optional<std::string> value) { this->enable_router = value; }
    };

    class Config {
        public:
        Config() = default;
        virtual ~Config() = default;

        private:
        std::optional<std::string> hwss_id;
        std::optional<std::string> protocol;
        std::optional<int64_t> port;
        std::optional<std::string> key_file_name;
        std::optional<std::string> cert_file_name;
        std::optional<std::string> passphrase;
        std::optional<int64_t> max_conn_num;
        std::optional<std::vector<Client>> clients;
        std::optional<std::vector<Server>> servers;
        std::optional<std::vector<Router>> routers;

        public:
        std::optional<std::string> get_hwss_id() const { return hwss_id; }
        void set_hwss_id(std::optional<std::string> value) { this->hwss_id = value; }

        std::optional<std::string> get_protocol() const { return protocol; }
        void set_protocol(std::optional<std::string> value) { this->protocol = value; }

        std::optional<int64_t> get_port() const { return port; }
        void set_port(std::optional<int64_t> value) { this->port = value; }

        std::optional<std::string> get_key_file_name() const { return key_file_name; }
        void set_key_file_name(std::optional<std::string> value) { this->key_file_name = value; }

        std::optional<std::string> get_cert_file_name() const { return cert_file_name; }
        void set_cert_file_name(std::optional<std::string> value) { this->cert_file_name = value; }

        std::optional<std::string> get_passphrase() const { return passphrase; }
        void set_passphrase(std::optional<std::string> value) { this->passphrase = value; }

        std::optional<int64_t> get_max_conn_num() const { return max_conn_num; }
        void set_max_conn_num(std::optional<int64_t> value) { this->max_conn_num = value; }

        std::optional<std::vector<Client>> get_clients() const { return clients; }
        void set_clients(std::optional<std::vector<Client>> value) { this->clients = value; }

        std::optional<std::vector<Server>> get_servers() const { return servers; }
        void set_servers(std::optional<std::vector<Server>> value) { this->servers = value; }

        std::optional<std::vector<Router>> get_routers() const { return routers; }
        void set_routers(std::optional<std::vector<Router>> value) { this->routers = value; }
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
        x.set_app_id(get_stack_optional<std::string>(j, "appId"));
        x.set_app_token(get_stack_optional<std::string>(j, "appToken"));
        x.set_need_auth(get_stack_optional<bool>(j, "needAuth"));
    }

    inline void to_json(json & j, const Client & x) {
        j = json::object();
        if (x.get_app_id()) {
            j["appId"] = x.get_app_id();
        }
        if (x.get_app_token()) {
            j["appToken"] = x.get_app_token();
        }
        if (x.get_need_auth()) {
            j["needAuth"] = x.get_need_auth();
        }
    }

    inline void from_json(const json & j, Router& x) {
        x.set_router_app_id(get_stack_optional<std::string>(j, "routerAppId"));
        x.set_router_token(get_stack_optional<std::string>(j, "routerToken"));
        x.set_auth_id(get_stack_optional<std::string>(j, "authId"));
        x.set_auth_token(get_stack_optional<std::string>(j, "authToken"));
        x.set_private_key(get_stack_optional<std::string>(j, "privateKey"));
        x.set_public_key(get_stack_optional<std::string>(j, "publicKey"));
        x.set_check_auth_time(get_stack_optional<bool>(j, "checkAuthTime"));
    }

    inline void to_json(json & j, const Router & x) {
        j = json::object();
        if (x.get_router_app_id()) {
            j["routerAppId"] = x.get_router_app_id();
        }
        if (x.get_router_token()) {
            j["routerToken"] = x.get_router_token();
        }
        if (x.get_auth_id()) {
            j["authId"] = x.get_auth_id();
        }
        if (x.get_auth_token()) {
            j["authToken"] = x.get_auth_token();
        }
        if (x.get_private_key()) {
            j["privateKey"] = x.get_private_key();
        }
        if (x.get_public_key()) {
            j["publicKey"] = x.get_public_key();
        }
        if (x.get_check_auth_time()) {
            j["checkAuthTime"] = x.get_check_auth_time();
        }
    }

    inline void from_json(const json & j, Server& x) {
        x.set_client_app_ids(get_stack_optional<std::vector<std::string>>(j, "clientAppIds"));
        x.set_server_app_id(get_stack_optional<std::string>(j, "serverAppId"));
        x.set_server_app_token(get_stack_optional<std::string>(j, "serverAppToken"));
        x.set_auth_id(get_stack_optional<std::string>(j, "authId"));
        x.set_auth_token(get_stack_optional<std::string>(j, "authToken"));
        x.set_private_key(get_stack_optional<std::string>(j, "privateKey"));
        x.set_public_key(get_stack_optional<std::string>(j, "publicKey"));
        x.set_check_auth_time(get_stack_optional<bool>(j, "checkAuthTime"));
        x.set_enable_router(get_stack_optional<std::string>(j, "enableRouter"));
    }

    inline void to_json(json & j, const Server & x) {
        j = json::object();
        if (x.get_client_app_ids()) {
            j["clientAppIds"] = x.get_client_app_ids();
        }
        if (x.get_server_app_id()) {
            j["serverAppId"] = x.get_server_app_id();
        }
        if (x.get_server_app_token()) {
            j["serverAppToken"] = x.get_server_app_token();
        }
        if (x.get_auth_id()) {
            j["authId"] = x.get_auth_id();
        }
        if (x.get_auth_token()) {
            j["authToken"] = x.get_auth_token();
        }
        if (x.get_private_key()) {
            j["privateKey"] = x.get_private_key();
        }
        if (x.get_public_key()) {
            j["publicKey"] = x.get_public_key();
        }
        if (x.get_check_auth_time()) {
            j["checkAuthTime"] = x.get_check_auth_time();
        }
        if (x.get_enable_router()) {
            j["enableRouter"] = x.get_enable_router();
        }
    }

    inline void from_json(const json & j, Config& x) {
        x.set_hwss_id(get_stack_optional<std::string>(j, "hwssId"));
        x.set_protocol(get_stack_optional<std::string>(j, "protocol"));
        x.set_port(get_stack_optional<int64_t>(j, "port"));
        x.set_key_file_name(get_stack_optional<std::string>(j, "key_file_name"));
        x.set_cert_file_name(get_stack_optional<std::string>(j, "cert_file_name"));
        x.set_passphrase(get_stack_optional<std::string>(j, "passphrase"));
        x.set_max_conn_num(get_stack_optional<int64_t>(j, "maxConnNum"));
        x.set_clients(get_stack_optional<std::vector<Client>>(j, "clients"));
        x.set_servers(get_stack_optional<std::vector<Server>>(j, "servers"));
        x.set_routers(get_stack_optional<std::vector<Router>>(j, "routers"));
    }

    inline void to_json(json & j, const Config & x) {
        j = json::object();
        if (x.get_hwss_id()) {
            j["hwssId"] = x.get_hwss_id();
        }
        if (x.get_protocol()) {
            j["protocol"] = x.get_protocol();
        }
        if (x.get_port()) {
            j["port"] = x.get_port();
        }
        if (x.get_key_file_name()) {
            j["key_file_name"] = x.get_key_file_name();
        }
        if (x.get_cert_file_name()) {
            j["cert_file_name"] = x.get_cert_file_name();
        }
        if (x.get_passphrase()) {
            j["passphrase"] = x.get_passphrase();
        }
        if (x.get_max_conn_num()) {
            j["maxConnNum"] = x.get_max_conn_num();
        }
        if (x.get_clients()) {
            j["clients"] = x.get_clients();
        }
        if (x.get_servers()) {
            j["servers"] = x.get_servers();
        }
        if (x.get_routers()) {
            j["routers"] = x.get_routers();
        }
    }
}
