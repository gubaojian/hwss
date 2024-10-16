//
//  hwss_config.h
//  https://app.quicktype.io/?l=c%2B%2B
//
//  Created by efurture on 2024/10/12.
//


#ifndef hwss_config_h
#define hwss_config_h

// 参考上面工具生成,:  https://app.quicktype.io/?l=c%2B%2B
// 只生成基础类，解析手动搞
// 类名 采用 Pascal Case
// 属性生成时采用驼峰命名 Camel
// 命名空间为 hwss::config
// 数据结构不是很高效，仅用于验证和表示JSON, 数据读取用转换后的结果。

#pragma once

#include <optional>
#include <stdexcept>
#include <regex>


namespace hwss {
namespace config {

class Client {
public:
    Client() = default;
    virtual ~Client() = default;
    
private:
    std::string appId;
    std::string appToken;
    int64_t maxMsgCountPerSeconds;
    int64_t maxKbPerSeconds;
    
public:
    const std::string & getAppId() const { return appId; }
    std::string & getMutableAppId() { return appId; }
    void setAppId(const std::string & value) { this->appId = value; }
    
    const std::string & getAppToken() const { return appToken; }
    std::string & getMutableAppToken() { return appToken; }
    void setAppToken(const std::string & value) { this->appToken = value; }
    
    const int64_t & getMaxMsgCountPerSeconds() const { return maxMsgCountPerSeconds; }
    int64_t & getMutableMaxMsgCountPerSeconds() { return maxMsgCountPerSeconds; }
    void setMaxMsgCountPerSeconds(const int64_t & value) { this->maxMsgCountPerSeconds = value; }
    
    const int64_t & getMaxKbPerSeconds() const { return maxKbPerSeconds; }
    int64_t & getMutableMaxKbPerSeconds() { return maxKbPerSeconds; }
    void setMaxKbPerSeconds(const int64_t & value) { this->maxKbPerSeconds = value; }
   
};

class Router {
public:
    Router() = default;
    virtual ~Router() = default;
    
private:
    std::string routerAppId;
    std::string routerToken;
    std::string authId;
    std::string authToken;
    std::string privateKey;
    std::string publicKey;
    bool checkAuthTime;
    
public:
    const std::string & getRouterAppId() const { return routerAppId; }
    std::string & getMutableRouterAppId() { return routerAppId; }
    void setRouterAppId(const std::string & value) { this->routerAppId = value; }
    
    const std::string & getRouterToken() const { return routerToken; }
    std::string & getMutableRouterToken() { return routerToken; }
    void setRouterToken(const std::string & value) { this->routerToken = value; }
    
    const std::string & getAuthId() const { return authId; }
    std::string & getMutableAuthId() { return authId; }
    void setAuthId(const std::string & value) { this->authId = value; }
    
    const std::string & getAuthToken() const { return authToken; }
    std::string & getMutableAuthToken() { return authToken; }
    void setAuthToken(const std::string & value) { this->authToken = value; }
    
    const std::string & getPrivateKey() const { return privateKey; }
    std::string & getMutablePrivateKey() { return privateKey; }
    void setPrivateKey(const std::string & value) { this->privateKey = value; }
    
    const std::string & getPublicKey() const { return publicKey; }
    std::string & getMutablePublicKey() { return publicKey; }
    void setPublicKey(const std::string & value) { this->publicKey = value; }
    
    const bool & getCheckAuthTime() const { return checkAuthTime; }
    bool & getMutableCheckAuthTime() { return checkAuthTime; }
    void setCheckAuthTime(const bool & value) { this->checkAuthTime = value; }
};

class Server {
public:
    Server() = default;
    virtual ~Server() = default;
    
private:
    std::string serverAppId;
    std::string serverAppToken;
    std::string authId;
    std::string authToken;
    std::string privateKey;
    std::string publicKey;
    bool checkAuthTime;
    bool enableRouter;
    std::vector<std::string> servingClientAppIds;
    
public:
    const std::string & getServerAppId() const { return serverAppId; }
    std::string & getMutableServerAppId() { return serverAppId; }
    void setServerAppId(const std::string & value) { this->serverAppId = value; }
    
    const std::string & getServerAppToken() const { return serverAppToken; }
    std::string & getMutableServerAppToken() { return serverAppToken; }
    void setServerAppToken(const std::string & value) { this->serverAppToken = value; }
    
    const std::string & getAuthId() const { return authId; }
    std::string & getMutableAuthId() { return authId; }
    void setAuthId(const std::string & value) { this->authId = value; }
    
    const std::string & getAuthToken() const { return authToken; }
    std::string & getMutableAuthToken() { return authToken; }
    void setAuthToken(const std::string & value) { this->authToken = value; }
    
    const std::string & getPrivateKey() const { return privateKey; }
    std::string & getMutablePrivateKey() { return privateKey; }
    void setPrivateKey(const std::string & value) { this->privateKey = value; }
    
    const std::string & getPublicKey() const { return publicKey; }
    std::string & getMutablePublicKey() { return publicKey; }
    void setPublicKey(const std::string & value) { this->publicKey = value; }
    
    const bool & getCheckAuthTime() const { return checkAuthTime; }
    bool & getMutableCheckAuthTime() { return checkAuthTime; }
    void setCheckAuthTime(const bool & value) { this->checkAuthTime = value; }
    
    const bool & getEnableRouter() const { return enableRouter; }
    bool & getMutableEnableRouter() { return enableRouter; }
    void setEnableRouter(const bool & value) { this->enableRouter = value; }
    
    const std::vector<std::string> & getServingClientAppIds() const { return servingClientAppIds; }
    std::vector<std::string> & getMutableServingClientAppIds() { return servingClientAppIds; }
    void setServingClientAppIds(const std::vector<std::string> & value) { this->servingClientAppIds = value; }
};

class Config {
public:
    Config() = default;
    virtual ~Config() = default;
    
private:
    std::string hwssId;
    std::string protocol;
    int64_t port;
    std::string keyFileName;
    std::string certFileName;
    std::string passphrase;
    int64_t maxConnNum;
    std::vector<Client> clients;
    std::vector<Server> servers;
    std::vector<Router> routers;
    
public:
    const std::string & getHwssId() const { return hwssId; }
    std::string & getMutableHwssId() { return hwssId; }
    void setHwssId(const std::string & value) { this->hwssId = value; }
    
    const std::string & getProtocol() const { return protocol; }
    std::string & getMutableProtocol() { return protocol; }
    void setProtocol(const std::string & value) { this->protocol = value; }
    
    const int64_t & getPort() const { return port; }
    int64_t & getMutablePort() { return port; }
    void setPort(const int64_t & value) { this->port = value; }
    
    const std::string & getKeyFileName() const { return keyFileName; }
    std::string & getMutableKeyFileName() { return keyFileName; }
    void setKeyFileName(const std::string & value) { this->keyFileName = value; }
    
    const std::string & getCertFileName() const { return certFileName; }
    std::string & getMutableCertFileName() { return certFileName; }
    void setCertFileName(const std::string & value) { this->certFileName = value; }
    
    const std::string & getPassphrase() const { return passphrase; }
    std::string & getMutablePassphrase() { return passphrase; }
    void setPassphrase(const std::string & value) { this->passphrase = value; }
    
    const int64_t & getMaxConnNum() const { return maxConnNum; }
    int64_t & getMutableMaxConnNum() { return maxConnNum; }
    void setMaxConnNum(const int64_t & value) { this->maxConnNum = value; }
    
    const std::vector<Client> & getClients() const { return clients; }
    std::vector<Client> & getMutableClients() { return clients; }
    void setClients(const std::vector<Client> & value) { this->clients = value; }
    
    const std::vector<Server> & getServers() const { return servers; }
    std::vector<Server> & getMutableServers() { return servers; }
    void setServers(const std::vector<Server> & value) { this->servers = value; }
    
    const std::vector<Router> & getRouters() const { return routers; }
    std::vector<Router> & getMutableRouters() { return routers; }
    void setRouters(const std::vector<Router> & value) { this->routers = value; }
};

}
}



#endif /* hwss_config.h */
