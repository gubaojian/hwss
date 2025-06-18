#include "wsgbus.h"
#include "bus_pusher_server.h"



std::shared_ptr<wsg::bus::config::Config> globalConfig;
std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;
std::shared_ptr<wsg::bus::WsSlotManager> wsGatewayManager;
std::shared_ptr<wsg::bus::WssSlotManager> wssGatewayManager;


#define ROUTE_MESSAGE_TO_ENCODE_FRAME_THREAD true


void routeMessageToWsGatewayManager(const std::shared_ptr<std::string>& msg,
                                    const std::shared_ptr<std::string>& toWsgId,
                                    const std::shared_ptr<std::string>& fromWsgId) {
#ifdef ROUTE_MESSAGE_TO_ENCODE_FRAME_THREAD
    if (wsGatewayManager) {
        std::shared_ptr<RouteMessage> routeMessage = std::make_shared<RouteMessage>();
        routeMessage->fromWsgId = fromWsgId;
        routeMessage->toWsgId = toWsgId;
        routeMessage->msg = msg;
        wsGatewayManager->postRouteMessageToEncodeFrameThread(routeMessage);
    }
#else
    if (wsGatewayManager) {
       wsGatewayManager->postRouteMessage(msg, toWsgId, fromWsgId);
    }
#endif
}

void routeMessageToWssGatewayManager(const std::shared_ptr<std::string>& msg,
                                     const std::shared_ptr<std::string>& toWsgId,
                                     const std::shared_ptr<std::string>& fromWsgId) {
#ifdef ROUTE_MESSAGE_TO_ENCODE_FRAME_THREAD
    if (wssGatewayManager) {
        std::shared_ptr<RouteMessage> routeMessage = std::make_shared<RouteMessage>();
        routeMessage->fromWsgId = fromWsgId;
        routeMessage->toWsgId = toWsgId;
        routeMessage->msg = msg;
        wssGatewayManager->postRouteMessageToEncodeFrameThread(routeMessage);
    }
#else
    if (wssGatewayManager) {
        wssGatewayManager->postRouteMessage(msg, toWsgId, fromWsgId);
    }
#endif
}

namespace websocketpp {
    namespace processor {
         thread_local none_lock_rng_type _m_fast_rng;
    }
}

//gflags的命令行支持，放到头实现中，防止多次初始化。
DEFINE_string(config_file, "wsgbus_config.json",
                 "specify config filename for wsgbus, usage: wsgbus -config_file=wsgbus_config.json ");

int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("wsg usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    std::srand((int)time(NULL));
    
    //if(useDebugConfig) {
        FLAGS_config_file = "/Users/efurture/hwssgit/wsgbus/wsgbus_config.json";
    //}

    std::cout << "default config file: " << FLAGS_config_file << std::endl;
    auto configFileName = FLAGS_config_file;
    auto configFileJson = wsg::bus::util::FileUtil::readFile(configFileName);
    if (configFileJson->empty()) {
        std::cout << "file: " + configFileName << " not exist " << std::endl;
        return 0;
    }

    configFinder = std::make_shared<wsg::bus::config::ConfigFinder>();
    globalConfig = std::make_shared<wsg::bus::config::Config>();

    wsGatewayManager = std::make_shared<wsg::bus::WsSlotManager>();
    wssGatewayManager = std::make_shared<wsg::bus::WssSlotManager>();


    try {
        nlohmann::json configJson = nlohmann::json::parse(*configFileJson, nullptr, true);
        if (!wsgBusParseConfig(configJson, globalConfig, configFinder)) {
            std::cout << "parse " + configFileName + " failed" << std::endl;
            return 0;
        }
        auto config = globalConfig.get();
        std::cout << globalConfig->getBusId() << " use protocol " << globalConfig->getProtocol() << " at port " << globalConfig->getPort() << std::endl;
        
        std::cout << "you can query pusher connect info by url" << std::endl;
        if (globalConfig->getProtocol() == "wss") {
            std::cout << "https://127.0.0.1:" << globalConfig->getPort()
            <<"/queryConn.htm" << std::endl;
        } else {
            std::cout << "http://127.0.0.1:" << globalConfig->getPort()
            <<"/queryConn.htm" << std::endl;
        }
        
    } catch(nlohmann::json::type_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    } catch(nlohmann::json::parse_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    }

    
  
    //ws协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wsSlotsMap;
    //wss协议wsg gateway服务器id映射
    std::unordered_map<std::string,WsgSlot> wssSlotsMap;

    auto& wsgIdSlotsMap = configFinder->wsgIdSlotsMap;
    auto wsgIdSlotIt = wsgIdSlotsMap.begin();
    for(auto wsgIdSlotIt = wsgIdSlotsMap.begin(); wsgIdSlotIt != wsgIdSlotsMap.end(); wsgIdSlotIt++) {
         WsgSlot slot;
         slot.url = wsgIdSlotIt->second.getConnectUrl();
         slot.wsgId = wsgIdSlotIt->second.getWsgId();
        if (wsgIdSlotIt->second.getConnectUrl().starts_with("wss")) {
            wssSlotsMap[wsgIdSlotIt->first] = slot;
        } else {
            wsSlotsMap[wsgIdSlotIt->first] = slot;
        }
    }    
    wsGatewayManager->setSlotsMap(wsSlotsMap);
    wssGatewayManager->setSlotsMap(wssSlotsMap);

    std::thread wsThread([] {
        wsGatewayManager->run();
    });

    std::thread wssThread([] {
        wssGatewayManager->run();
    });

    //start push bus handle server
    if (globalConfig->getProtocol() == "wss") {
        wsg::bus::pusher::server::runWssApp();
    } else {
        wsg::bus::pusher::server::runWsApp();
    }

    wsThread.join();
    wssThread.join();
    
    gflags::ShutDownCommandLineFlags();

    return 0;
}
