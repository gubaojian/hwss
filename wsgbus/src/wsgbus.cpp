#include "wsgbus.h"





struct ServerFinder {
    //ws协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wsSlotsMap;
    //wss协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wssSlotsMap;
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
int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("wsg usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    std::srand((int)time(NULL));
    
    if(useDebugConfig) {
        FLAGS_config_file = "/Users/efurture/hwssgit/wsgbus/wsgbus_config.json";
    }

    serviceFinder = std::make_shared<ServerFinder>();
    wsGatewayManager = std::make_shared<WsSlotManager>();
    wssGatewayManager = std::make_shared<WssSlotManager>();
    
    {
        
        WsgSlot wsServer2;
        wsServer2.url = "ws://127.0.0.1:9001/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer2.wsgId = "ws_685208380980";
        std::string wsWsgId2 = "ws_685208380980";
        serviceFinder->wsSlotsMap[wsWsgId2] = wsServer2;
    }
 
    {
        
        WsgSlot wsServer2;
        wsServer2.url = "ws://127.0.0.1:9002/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer2.wsgId = "ws_685208380981";
        std::string wsWsgId2 = "ws_685208380981";
        serviceFinder->wsSlotsMap[wsWsgId2] = wsServer2;
    }
    
    {
        
        WsgSlot wsServer;
        wsServer.url = "wss://127.0.0.1:8001/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer.wsgId = "wss_685208380980";
        std::string wsWsgId = "wss_685208380980";
        serviceFinder->wssSlotsMap[wsWsgId] = wsServer;
    }
    
    {
        WsgSlot wsServer;
        wsServer.url = "wss://127.0.0.1:8002/wsg?role=router&routerAppId=162374203942&routerAppToken=ZnPMZ3Wv8GR5ofP3LdNYHFIT3eNGcApg";
        wsServer.wsgId = "wss_685208380981";
        std::string wsWsgId = "wss_685208380981";
        serviceFinder->wssSlotsMap[wsWsgId] = wsServer;
    }
    
    wsGatewayManager->setSlotsMap(serviceFinder->wsSlotsMap);
    wssGatewayManager->setSlotsMap(serviceFinder->wssSlotsMap);
    
    
    if(serviceFinder->wsSlotsMap.empty() && serviceFinder->wssSlotsMap.empty()) {
        std::cout << "non config hwss servers for router " << std::endl;
        return 0;
    }
    if (!serviceFinder->wsSlotsMap.empty() && !serviceFinder->wssSlotsMap.empty()) {
        std::thread wssThread([] {
            wssGatewayManager->run();
        });
        wsGatewayManager->run();
        wssThread.join();
        return 0;
    }
    
    if (!serviceFinder->wsSlotsMap.empty()) {
        wsGatewayManager->run();
        return 0;
    }
    
    if (!serviceFinder->wssSlotsMap.empty()) {
        wssGatewayManager->run();
        return 0;
    }
    
    gflags::ShutDownCommandLineFlags();

    return 0;
}
