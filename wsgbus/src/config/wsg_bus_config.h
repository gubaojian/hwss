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

class ConnectWsgSlot {
    public:
    ConnectWsgSlot() = default;
    virtual ~ConnectWsgSlot() = default;

    private:
    std::string wsgId;
    std::string connectUrl;
    bool isWssProtocol;

    public:
    const std::string & getWsgId() const { return wsgId; }
    std::string & getMutableWsgId() { return wsgId; }
    void setWsgId(const std::string & value) { this->wsgId = value; }

    const std::string & getConnectUrl() const { return connectUrl; }
    std::string & getMutableConnectUrl() { return connectUrl; }
    void setConnectUrl(const std::string & value) { this->connectUrl = value; }
    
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
    std::string busId;
    std::string protocol;
    int64_t port;
    std::string keyFileName;
    std::string certFileName;
    std::string passphrase;
    std::string queryConnPwd;
    std::vector<Pusher> pushers;
    std::vector<ConnectWsgSlot> connectWsgSlots;

    public:
    const std::string & getBusId() const { return busId; }
    std::string & getMutableBusId() { return busId; }
    void setBusId(const std::string & value) { this->busId = value; }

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


    const std::string & getQueryConnPwd() const { return queryConnPwd; }
    std::string & getMutableQueryConnPwd() { return queryConnPwd; }
    void setQueryConnPwd(const std::string & value) { this->queryConnPwd = value; }


    const std::vector<Pusher> & getPushers() const { return pushers; }
    std::vector<Pusher> & getMutablePushers() { return pushers; }
    void setPushers(const std::vector<Pusher> & value) { this->pushers = value; }

    const std::vector<ConnectWsgSlot> & getConnectWsgSlots() const { return connectWsgSlots; }
            std::vector<ConnectWsgSlot> & getMutableConnectWsgSlots() { return connectWsgSlots; }
            void setConnectWsgSlots(const std::vector<ConnectWsgSlot> & value) { this->connectWsgSlots = value; }


};

}
}
}



#endif /* wsg_bus_config.h */
