//
//  wsg_config.h
//  https://app.quicktype.io/?l=c%2B%2B
//
//  Created by efurture on 2024/10/12.
//


#ifndef wsg_config_h
#define wsg_config_h

// 参考上面工具生成,:  https://app.quicktype.io/?l=c%2B%2B
// 只生成基础类，解析手动搞
// 类名 采用 Pascal Case
// 属性生成时采用驼峰命名 Camel
// 命名空间为 wsg::config
// 数据结构不是很高效，仅用于验证和表示JSON, 数据读取用转换后的结果。

#pragma once

#include <optional>
#include <stdexcept>
#include <regex>


namespace wsg {
namespace config {

class Client {
    public:
    Client() = default;
    virtual ~Client() = default;

    private:
    std::string appId;
    std::string appToken;
    std::string jwtSecret;
    int64_t limitRatePerSecond;

    public:
    const std::string & getAppId() const { return appId; }
    std::string & getMutableAppId() { return appId; }
    void setAppId(const std::string & value) { this->appId = value; }

    const std::string & getAppToken() const { return appToken; }
    std::string & getMutableAppToken() { return appToken; }
    void setAppToken(const std::string & value) { this->appToken = value; }
    
    const std::string & getJwtSecret() const { return jwtSecret; }
    std::string & getMutableJwtSecret() { return jwtSecret; }
    void setJwtSecret(const std::string & value) { this->jwtSecret = value; }
    
    const int64_t & getLimitRatePerSecond() const { return limitRatePerSecond; }
    int64_t & getMutableLimitRatePerSecond() { return limitRatePerSecond; }
    void setLimitRatePerSecond(const int64_t & value) { this->limitRatePerSecond = value; }
   
};

class Pusher {
    public:
    Pusher() = default;
    virtual ~Pusher() = default;

    private:
    std::string pusherAppId;
    std::string pusherAppToken;

    public:
    const std::string & getPusherAppId() const { return pusherAppId; }
    std::string & getMutablePusherAppId() { return pusherAppId; }
    void setPusherAppId(const std::string & value) { this->pusherAppId = value; }

    const std::string & getPusherAppToken() const { return pusherAppToken; }
    std::string & getMutablePusherAppToken() { return pusherAppToken; }
    void setPusherAppToken(const std::string & value) { this->pusherAppToken = value; }
};

class BusSlot {
        public:
        BusSlot() = default;
        virtual ~BusSlot() = default;

        private:
        std::string slotAppId;
        std::string slotAppToken;

        public:
        const std::string & getSlotAppId() const { return slotAppId; }
        std::string & getMutableSlotAppId() { return slotAppId; }
        void setSlotAppId(const std::string & value) { this->slotAppId = value; }

        const std::string & getSlotAppToken() const { return slotAppToken; }
        std::string & getMutableSlotAppToken() { return slotAppToken; }
        void setSlotAppToken(const std::string & value) { this->slotAppToken = value; }
};

class Admin {
    public:
    Admin() = default;
    virtual ~Admin() = default;

    private:
    std::string adminAppId;
    std::string adminAppToken;
    std::vector<std::string> handleClientAppIds;

    public:
    const std::string & getAdminAppId() const { return adminAppId; }
    std::string & getMutableAdminAppId() { return adminAppId; }
    void setAdminAppId(const std::string & value) { this->adminAppId = value; }

    const std::string & getAdminAppToken() const { return adminAppToken; }
    std::string & getMutableAdminAppToken() { return adminAppToken; }
    void setAdminAppToken(const std::string & value) { this->adminAppToken = value; }

    const std::vector<std::string> & getHandleClientAppIds() const { return handleClientAppIds; }
    std::vector<std::string> & getMutableHandleClientAppIds() { return handleClientAppIds; }
    void setHandleClientAppIds(const std::vector<std::string> & value) { this->handleClientAppIds = value; }
};

class Config {
    public:
    Config() = default;
    virtual ~Config() = default;

    private:
    std::string wsgId;
    std::string protocol;
    int64_t port;
    std::string keyFileName;
    std::string certFileName;
    std::string passphrase;
    int64_t maxConnNum;
    std::string queryConnPwd;
    std::vector<Client> clients;
    std::vector<Admin> admins;
    std::vector<BusSlot> busSlots;
    std::vector<Pusher> pushers;

    public:
    const std::string & getWsgId() const { return wsgId; }
    std::string & getMutableWsgId() { return wsgId; }
    void setWsgId(const std::string & value) { this->wsgId = value; }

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
    
    const std::string & getQueryConnPwd() const { return queryConnPwd; }
    std::string & getMutableQueryConnPwd() { return queryConnPwd; }
    void setQueryConnPwd(const std::string & value) { this->queryConnPwd = value; }

    const std::vector<Client> & getClients() const { return clients; }
    std::vector<Client> & getMutableClients() { return clients; }
    void setClients(const std::vector<Client> & value) { this->clients = value; }

    const std::vector<Admin> & getAdmins() const { return admins; }
    std::vector<Admin> & getMutableAdmins() { return admins; }
    void setAdmins(const std::vector<Admin> & value) { this->admins = value; }


    const std::vector<BusSlot> & getBusSlots() const { return busSlots; }
    std::vector<BusSlot> & getMutableBusSlots() { return busSlots; }
    void setBusSlots(const std::vector<BusSlot> & value) { this->busSlots = value; }

    const std::vector<Pusher> & getPushers() const { return pushers; }
    std::vector<Pusher> & getMutablePushers() { return pushers; }
    void setPushers(const std::vector<Pusher> & value) { this->pushers = value; }
};

}
}



#endif /* wsg_config.h */
