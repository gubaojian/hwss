//
//  wsg_config.h
//  https://app.quicktype.io/?l=c%2B%2B
//
//  Created by efurture on 2024/10/12.
//


#ifndef wsg_bus_config_h
#define wsg_bus_config_h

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
namespace bus {  
namespace config {

class WsgBusGatewayPusher {
    public:
        WsgBusGatewayPusher() = default;
        virtual ~WsgBusGatewayPusher() = default;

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

class ConnectWsgSlot {
    public:
    ConnectWsgSlot() = default;
    virtual ~ConnectWsgSlot() = default;

    private:
        bool isWssProtocol;
        std::string wsgId;
        std::string connectSlotServerUrl;
        std::string connectSlotServerIp;
        std::string connectSlotServerCertFileName;

    public:
        const std::string & getWsgId() const { return wsgId; }
        std::string & getMutableWsgId() { return wsgId; }
        void setWsgId(const std::string & value) { this->wsgId = value; }

        const std::string & getConnectSlotServerUrl() const { return connectSlotServerUrl; }
        std::string & getMutableConnectSlotServerUrl() { return connectSlotServerUrl; }
        void setConnectSlotServerUrl(const std::string & value) { this->connectSlotServerUrl = value; }

        const std::string & getConnectSlotServerIp() const { return connectSlotServerIp; }
        std::string & getMutableConnectSlotServerIp() { return connectSlotServerIp; }
        void setConnectSlotServerIp(const std::string & value) { this->connectSlotServerIp = value; }

        const std::string & getConnectSlotServerCertFileName() const { return connectSlotServerCertFileName; }
        std::string & getMutableConnectSlotServerCertFileName() { return connectSlotServerCertFileName; }
        void setConnectSlotServerCertFileName(const std::string & value) { this->connectSlotServerCertFileName = value; }

    
        void setWssProtocol(const bool value) {
            isWssProtocol = value;
        }
        const bool& getIsWssProtocol() {
            return isWssProtocol;
        }
};


class Config {
    public:
    Config() = default;
    virtual ~Config() = default;

    private:
    std::string wsgBusId;
    std::string diagnosticToolPwd;
    std::vector<std::string> diagnosticToolIpWhitelist;
    std::string wsgBusGatewayProtocol;
    int64_t wsgBusGatewayPort;
    std::string wsgBusGatewayKeyFileName;
    std::string wsgBusGatewayCertFileName;
    std::string wsgBusGatewayPassphrase;
    std::vector<std::string> wsgBusGatewayIpWhitelist;
    std::vector<WsgBusGatewayPusher> wsgBusGatewayPushers;
    int64_t connectWsgSlotsThreadGroupNum;
    std::vector<ConnectWsgSlot> connectWsgSlots;

    public:
    const std::string & getWsgBusId() const { return wsgBusId; }
    std::string & getMutableWsgBusId() { return wsgBusId; }
    void setWsgBusId(const std::string & value) { this->wsgBusId = value; }

    const std::string & getDiagnosticToolPwd() const { return diagnosticToolPwd; }
    std::string & getMutableDiagnosticToolPwd() { return diagnosticToolPwd; }
    void setDiagnosticToolPwd(const std::string & value) { this->diagnosticToolPwd = value; }

    const std::vector<std::string> & getDiagnosticToolIpWhitelist() const { return diagnosticToolIpWhitelist; }
    std::vector<std::string> & getMutableDiagnosticToolIpWhitelist() { return diagnosticToolIpWhitelist; }
    void setDiagnosticToolIpWhitelist(const std::vector<std::string> & value) { this->diagnosticToolIpWhitelist = value; }

    const std::string & getWsgBusGatewayProtocol() const { return wsgBusGatewayProtocol; }
    std::string & getMutableWsgBusGatewayProtocol() { return wsgBusGatewayProtocol; }
    void setWsgBusGatewayProtocol(const std::string & value) { this->wsgBusGatewayProtocol = value; }

    const int64_t & getWsgBusGatewayPort() const { return wsgBusGatewayPort; }
    int64_t & getMutableWsgBusGatewayPort() { return wsgBusGatewayPort; }
    void setWsgBusGatewayPort(const int64_t & value) { this->wsgBusGatewayPort = value; }

    const std::string & getWsgBusGatewayKeyFileName() const { return wsgBusGatewayKeyFileName; }
    std::string & getMutableWsgBusGatewayKeyFileName() { return wsgBusGatewayKeyFileName; }
    void setWsgBusGatewayKeyFileName(const std::string & value) { this->wsgBusGatewayKeyFileName = value; }

    const std::string & getWsgBusGatewayCertFileName() const { return wsgBusGatewayCertFileName; }
    std::string & getMutableWsgBusGatewayCertFileName() { return wsgBusGatewayCertFileName; }
    void setWsgBusGatewayCertFileName(const std::string & value) { this->wsgBusGatewayCertFileName = value; }

    const std::string & getWsgBusGatewayPassphrase() const { return wsgBusGatewayPassphrase; }
    std::string & getMutableWsgBusGatewayPassphrase() { return wsgBusGatewayPassphrase; }
    void setWsgBusGatewayPassphrase(const std::string & value) { this->wsgBusGatewayPassphrase = value; }

    const std::vector<std::string> & getWsgBusGatewayIpWhitelist() const { return wsgBusGatewayIpWhitelist; }
    std::vector<std::string> & getMutableWsgBusGatewayIpWhitelist() { return wsgBusGatewayIpWhitelist; }
    void setWsgBusGatewayIpWhitelist(const std::vector<std::string> & value) { this->wsgBusGatewayIpWhitelist = value; }

    const std::vector<WsgBusGatewayPusher> & getWsgBusGatewayPushers() const { return wsgBusGatewayPushers; }
    std::vector<WsgBusGatewayPusher> & getMutableWsgBusGatewayPushers() { return wsgBusGatewayPushers; }
    void setWsgBusGatewayPushers(const std::vector<WsgBusGatewayPusher> & value) { this->wsgBusGatewayPushers = value; }

    const int64_t & getConnectWsgSlotsThreadGroupNum() const { return connectWsgSlotsThreadGroupNum; }
    int64_t & getMutableConnectWsgSlotsThreadGroupNum() { return connectWsgSlotsThreadGroupNum; }
    void setConnectWsgSlotsThreadGroupNum(const int64_t & value) { this->connectWsgSlotsThreadGroupNum = value; }

    const std::vector<ConnectWsgSlot> & getConnectWsgSlots() const { return connectWsgSlots; }
    std::vector<ConnectWsgSlot> & getMutableConnectWsgSlots() { return connectWsgSlots; }
    void setConnectWsgSlots(const std::vector<ConnectWsgSlot> & value) { this->connectWsgSlots = value; }


};

}
}
}



#endif /* wsg_bus_config.h */
