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
#include <string>
#include <memory>


namespace wsg {
namespace config {

class Client {
        public:
        Client() = default;
        virtual ~Client() = default;

        private:
        std::string appId;
        std::shared_ptr<std::string> shareAppId;
        std::string appSecret;
        std::string jwtSecret;
        int64_t limitRatePerSecond;

        public:
        const std::shared_ptr<std::string>& getShareAppId() { 
            if (!shareAppId) {
                shareAppId = std::make_shared<std::string>(appId);
            }
            return shareAppId; 
        }
        const std::string & getAppId() const { return appId; }
        std::string & getMutableAppId() { return appId; }
        void setAppId(const std::string & value) { this->appId = value; }

        const std::string & getAppSecret() const { return appSecret; }
        std::string & getMutableAppSecret() { return appSecret; }
        void setAppSecret(const std::string & value) { this->appSecret = value; }


        const std::string & getJwtSecret() const { return jwtSecret; }
        std::string & getMutableJwtSecret() { return jwtSecret; }
        void setJwtSecret(const std::string & value) { this->jwtSecret = value; }

        const int64_t & getLimitRatePerSecond() const { return limitRatePerSecond; }
        int64_t & getMutableLimitRatePerSecond() { return limitRatePerSecond; }
        void setLimitRatePerSecond(const int64_t & value) { this->limitRatePerSecond = value; }
};

class Admin {
        public:
        Admin() = default;
        virtual ~Admin() = default;

        private:
        std::string adminAppId;
        std::string adminAppSecret;
        std::vector<std::string> handleClientAppIds;

        public:
        const std::string & getAdminAppId() const { return adminAppId; }
        std::string & getMutableAdminAppId() { return adminAppId; }
        void setAdminAppId(const std::string & value) { this->adminAppId = value; }

        const std::string & getAdminAppSecret() const { return adminAppSecret; }
        std::string & getMutableAdminAppSecret() { return adminAppSecret; }
        void setAdminAppSecret(const std::string & value) { this->adminAppSecret = value; }

        const std::vector<std::string> & getHandleClientAppIds() const { return handleClientAppIds; }
        std::vector<std::string> & getMutableHandleClientAppIds() { return handleClientAppIds; }
        void setHandleClientAppIds(const std::vector<std::string> & value) { this->handleClientAppIds = value; }
};

class Pusher {
    public:
    Pusher() = default;
    virtual ~Pusher() = default;

    private:
    std::string pusherAppId;
    std::string pusherAppSecret;

    public:
    const std::string & getPusherAppId() const { return pusherAppId; }
    std::string & getMutablePusherAppId() { return pusherAppId; }
    void setPusherAppId(const std::string & value) { this->pusherAppId = value; }

    const std::string & getPusherAppSecret() const { return pusherAppSecret; }
    std::string & getMutablePusherAppSecret() { return pusherAppSecret; }
    void setPusherAppSecret(const std::string & value) { this->pusherAppSecret = value; }
};

class Slot {
    public:
    Slot() = default;
    virtual ~Slot() = default;

    private:
    std::string slotAppId;
    std::string slotAppSecret;

    public:
    const std::string & getSlotAppId() const { return slotAppId; }
    std::string & getMutableSlotAppId() { return slotAppId; }
    void setSlotAppId(const std::string & value) { this->slotAppId = value; }

    const std::string & getSlotAppSecret() const { return slotAppSecret; }
    std::string & getMutableSlotAppSecret() { return slotAppSecret; }
    void setSlotAppSecret(const std::string & value) { this->slotAppSecret = value; }
};

class Config {
        public:
        Config() = default;
        virtual ~Config() = default;

        private:
        std::string wsgId;
        std::string diagnosticToolPwd;
        std::vector<std::string> diagnosticToolIpWhitelist;
        std::string clientGatewayProtocol;
        int32_t clientGatewayPort;
        std::string clientGatewayKeyFileName;
        std::string clientGatewayCertFileName;
        std::string clientGatewayPassphrase;
        int64_t clientGatewayMaxConnNum;
        std::vector<std::string> clientGatewayIpWhitelist;
        std::vector<Client> clients;
        std::string adminGatewayProtocol;
        int64_t adminGatewayPort;
        std::string adminGatewayKeyFileName;
        std::string adminGatewayCertFileName;
        std::string adminGatewayPassphrase;
        std::vector<std::string> adminGatewayIpWhitelist;
        std::vector<Admin> admins;
        std::string pusherGatewayProtocol;
        int64_t pusherGatewayPort;
        std::string pusherGatewayKeyFileName;
        std::string pusherGatewayCertFileName;
        std::string pusherGatewayPassphrase;
        std::vector<std::string> pusherGatewayIpWhitelist;
        std::vector<Pusher> pushers;
        std::string slotGatewayProtocol;
        int64_t slotGatewayPort;
        std::string slotGatewayKeyFileName;
        std::string slotGatewayCertFileName;
        std::string slotGatewayPassphrase;
        std::vector<std::string> slotGatewayIpWhitelist;
        std::vector<Slot> slots;

        public:
        const std::string & getWsgId() const { return wsgId; }
        std::string & getMutableWsgId() { return wsgId; }
        void setWsgId(const std::string & value) { this->wsgId = value; }

       const std::string & getDiagnosticToolPwd() const { return diagnosticToolPwd; }
       std::string & getMutableDiagnosticToolPwd() { return diagnosticToolPwd; }
       void setDiagnosticToolPwd(const std::string & value) { this->diagnosticToolPwd = value; }


        const std::string & getClientGatewayProtocol() const { return clientGatewayProtocol; }
        std::string & getMutableClientGatewayProtocol() { return clientGatewayProtocol; }
        void setClientGatewayProtocol(const std::string & value) { this->clientGatewayProtocol = value; }

        const int32_t & getClientGatewayPort() const { return clientGatewayPort; }
        int32_t & getMutableClientGatewayPort() { return clientGatewayPort; }
        void setClientGatewayPort(const int32_t & value) { this->clientGatewayPort = value; }

        const std::string & getClientGatewayKeyFileName() const { return clientGatewayKeyFileName; }
        std::string & getMutableClientGatewayKeyFileName() { return clientGatewayKeyFileName; }
        void setClientGatewayKeyFileName(const std::string & value) { this->clientGatewayKeyFileName = value; }

        const std::string & getClientGatewayCertFileName() const { return clientGatewayCertFileName; }
        std::string & getMutableClientGatewayCertFileName() { return clientGatewayCertFileName; }
        void setClientGatewayCertFileName(const std::string & value) { this->clientGatewayCertFileName = value; }

        const std::string & getClientGatewayPassphrase() const { return clientGatewayPassphrase; }
        std::string & getMutableClientGatewayPassphrase() { return clientGatewayPassphrase; }
        void setClientGatewayPassphrase(const std::string & value) { this->clientGatewayPassphrase = value; }

        const int64_t & getClientGatewayMaxConnNum() const { return clientGatewayMaxConnNum; }
        int64_t & getMutableClientGatewayMaxConnNum() { return clientGatewayMaxConnNum; }
        void setClientGatewayMaxConnNum(const int64_t & value) { this->clientGatewayMaxConnNum = value; }

        const std::vector<std::string> & getClientGatewayIpWhitelist() const { return clientGatewayIpWhitelist; }
        std::vector<std::string> & getMutableClientGatewayIpWhitelist() { return clientGatewayIpWhitelist; }
        void setClientGatewayIpWhitelist(const std::vector<std::string> & value) { this->clientGatewayIpWhitelist = value; }

        const std::vector<std::string> & getDiagnosticToolIpWhitelist() const { return diagnosticToolIpWhitelist; }
        std::vector<std::string> & getMutableDiagnosticToolIpWhitelist() { return diagnosticToolIpWhitelist; }
        void setDiagnosticToolIpWhitelist(const std::vector<std::string> & value) { this->diagnosticToolIpWhitelist = value; }

        const std::vector<Client> & getClients() const { return clients; }
        std::vector<Client> & getMutableClients() { return clients; }
        void setClients(const std::vector<Client> & value) { this->clients = value; }

        const std::string & getAdminGatewayProtocol() const { return adminGatewayProtocol; }
        std::string & getMutableAdminGatewayProtocol() { return adminGatewayProtocol; }
        void setAdminGatewayProtocol(const std::string & value) { this->adminGatewayProtocol = value; }

        const int64_t & getAdminGatewayPort() const { return adminGatewayPort; }
        int64_t & getMutableAdminGatewayPort() { return adminGatewayPort; }
        void setAdminGatewayPort(const int64_t & value) { this->adminGatewayPort = value; }

        const std::string & getAdminGatewayKeyFileName() const { return adminGatewayKeyFileName; }
        std::string & getMutableAdminGatewayKeyFileName() { return adminGatewayKeyFileName; }
        void setAdminGatewayKeyFileName(const std::string & value) { this->adminGatewayKeyFileName = value; }

        const std::string & getAdminGatewayCertFileName() const { return adminGatewayCertFileName; }
        std::string & getMutableAdminGatewayCertFileName() { return adminGatewayCertFileName; }
        void setAdminGatewayCertFileName(const std::string & value) { this->adminGatewayCertFileName = value; }

        const std::string & getAdminGatewayPassphrase() const { return adminGatewayPassphrase; }
        std::string & getMutableAdminGatewayPassphrase() { return adminGatewayPassphrase; }
        void setAdminGatewayPassphrase(const std::string & value) { this->adminGatewayPassphrase = value; }

        const std::vector<std::string> & getAdminGatewayIpWhitelist() const { return adminGatewayIpWhitelist; }
        std::vector<std::string> & getMutableAdminGatewayIpWhitelist() { return adminGatewayIpWhitelist; }
        void setAdminGatewayIpWhitelist(const std::vector<std::string> & value) { this->adminGatewayIpWhitelist = value; }

        const std::vector<Admin> & getAdmins() const { return admins; }
        std::vector<Admin> & getMutableAdmins() { return admins; }
        void setAdmins(const std::vector<Admin> & value) { this->admins = value; }

        const std::string & getPusherGatewayProtocol() const { return pusherGatewayProtocol; }
        std::string & getMutablePusherGatewayProtocol() { return pusherGatewayProtocol; }
        void setPusherGatewayProtocol(const std::string & value) { this->pusherGatewayProtocol = value; }

        const int64_t & getPusherGatewayPort() const { return pusherGatewayPort; }
        int64_t & getMutablePusherGatewayPort() { return pusherGatewayPort; }
        void setPusherGatewayPort(const int64_t & value) { this->pusherGatewayPort = value; }

        const std::string & getPusherGatewayKeyFileName() const { return pusherGatewayKeyFileName; }
        std::string & getMutablePusherGatewayKeyFileName() { return pusherGatewayKeyFileName; }
        void setPusherGatewayKeyFileName(const std::string & value) { this->pusherGatewayKeyFileName = value; }

        const std::string & getPusherGatewayCertFileName() const { return pusherGatewayCertFileName; }
        std::string & getMutablePusherGatewayCertFileName() { return pusherGatewayCertFileName; }
        void setPusherGatewayCertFileName(const std::string & value) { this->pusherGatewayCertFileName = value; }

        const std::string & getPusherGatewayPassphrase() const { return pusherGatewayPassphrase; }
        std::string & getMutablePusherGatewayPassphrase() { return pusherGatewayPassphrase; }
        void setPusherGatewayPassphrase(const std::string & value) { this->pusherGatewayPassphrase = value; }

        const std::vector<std::string> & getPusherGatewayIpWhitelist() const { return pusherGatewayIpWhitelist; }
        std::vector<std::string> & getMutablePusherGatewayIpWhitelist() { return pusherGatewayIpWhitelist; }
        void setPusherGatewayIpWhitelist(const std::vector<std::string> & value) { this->pusherGatewayIpWhitelist = value; }

        const std::vector<Pusher> & getPushers() const { return pushers; }
        std::vector<Pusher> & getMutablePushers() { return pushers; }
        void setPushers(const std::vector<Pusher> & value) { this->pushers = value; }

        const std::string & getSlotGatewayProtocol() const { return slotGatewayProtocol; }
        std::string & getMutableSlotGatewayProtocol() { return slotGatewayProtocol; }
        void setSlotGatewayProtocol(const std::string & value) { this->slotGatewayProtocol = value; }

        const int64_t & getSlotGatewayPort() const { return slotGatewayPort; }
        int64_t & getMutableSlotGatewayPort() { return slotGatewayPort; }
        void setSlotGatewayPort(const int64_t & value) { this->slotGatewayPort = value; }

        const std::string & getSlotGatewayKeyFileName() const { return slotGatewayKeyFileName; }
        std::string & getMutableSlotGatewayKeyFileName() { return slotGatewayKeyFileName; }
        void setSlotGatewayKeyFileName(const std::string & value) { this->slotGatewayKeyFileName = value; }

        const std::string & getSlotGatewayCertFileName() const { return slotGatewayCertFileName; }
        std::string & getMutableSlotGatewayCertFileName() { return slotGatewayCertFileName; }
        void setSlotGatewayCertFileName(const std::string & value) { this->slotGatewayCertFileName = value; }

        const std::string & getSlotGatewayPassphrase() const { return slotGatewayPassphrase; }
        std::string & getMutableSlotGatewayPassphrase() { return slotGatewayPassphrase; }
        void setSlotGatewayPassphrase(const std::string & value) { this->slotGatewayPassphrase = value; }

        const std::vector<std::string> & getSlotGatewayIpWhitelist() const { return slotGatewayIpWhitelist; }
        std::vector<std::string> & getMutableSlotGatewayIpWhitelist() { return slotGatewayIpWhitelist; }
        void setSlotGatewayIpWhitelist(const std::vector<std::string> & value) { this->slotGatewayIpWhitelist = value; }

        const std::vector<Slot> & getSlots() const { return slots; }
        std::vector<Slot> & getMutableSlots() { return slots; }
        void setSlots(const std::vector<Slot> & value) { this->slots = value; }
    };
}
}



#endif /* wsg_config.h */
