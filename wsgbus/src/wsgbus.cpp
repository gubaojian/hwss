#include <string>
#include <iostream>
#include <uuid/uuid.h>
#include <chrono>
#include <map>
#include <set>
#include <cstdlib>
#include <unistd.h>
#include "WsgSlotCommon.h"
#include "WsSlotManager.hpp"
#include "WssSlotManager.hpp"

struct ServerFinder {
    //ws协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wsServerMap;
    //wss协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wssServerMap;
};

using namespace wsg::bus;

std::shared_ptr<ServerFinder> serviceFinder;
std::shared_ptr<WsSlotManager> wsGatewayManager;
std::shared_ptr<WssSlotManager> wssGatewayManager;


void routeMessageToWsGatewayManager(const std::string &msg,
                                    const std::string& fromWsgId) {
    if (wsGatewayManager) {
        wsGatewayManager->postMessage(msg, fromWsgId);
    }
}

void routeMessageToWssGatewayManager(const std::string &msg,
                                     const std::string& fromWsgId) {
    if (wssGatewayManager) {
        wssGatewayManager->postMessage(msg, fromWsgId);
    }
}
int main() {
    serviceFinder = std::make_shared<ServerFinder>();
    wsGatewayManager = std::make_shared<WsSlotManager>();
    wssGatewayManager = std::make_shared<WssSlotManager>();
    
    {
        
        WsgSlot wsServer2;
        wsServer2.url = "ws://127.0.0.1:9001/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer2.wsgId = "ws_685208380980";
        std::string wsWsgId2 = "ws_685208380980";
        serviceFinder->wsServerMap[wsWsgId2] = wsServer2;
    }
 
    {
        
        WsgSlot wsServer2;
        wsServer2.url = "ws://127.0.0.1:9002/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer2.wsgId = "ws_685208380981";
        std::string wsWsgId2 = "ws_685208380981";
        serviceFinder->wsServerMap[wsWsgId2] = wsServer2;
    }
    
    {
        
        WsgSlot wsServer;
        wsServer.url = "wss://127.0.0.1:8001/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer.wsgId = "wss_685208380980";
        std::string wsWsgId = "wss_685208380980";
        serviceFinder->wssServerMap[wsWsgId] = wsServer;
    }
    
    {
        WsgSlot wsServer;
        wsServer.url = "wss://127.0.0.1:8002/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer.wsgId = "wss_685208380981";
        std::string wsWsgId = "wss_685208380981";
        serviceFinder->wssServerMap[wsWsgId] = wsServer;
    }
    
    wsGatewayManager->setSlotsMap(serviceFinder->wsServerMap);
    wssGatewayManager->setSlotsMap(serviceFinder->wssServerMap);
    
    
    if(serviceFinder->wsServerMap.empty() && serviceFinder->wssServerMap.empty()) {
        std::cout << "non config hwss servers for router " << std::endl;
        return 0;
    }
    if (!serviceFinder->wsServerMap.empty() && !serviceFinder->wssServerMap.empty()) {
        std::thread wssThread([] {
            wssGatewayManager->run();
        });
        wsGatewayManager->run();
        wssThread.join();
        return 0;
    }
    
    if (!serviceFinder->wsServerMap.empty()) {
        wsGatewayManager->run();
        return 0;
    }
    
    if (!serviceFinder->wssServerMap.empty()) {
        wssGatewayManager->run();
        return 0;
    }
    
    return 0;
}
