#include "wsgbus.h"
#include "gateway/bus_gateway_server.h"


struct ConnManagerWeakHolder {
    void* connManager;
    bool isWss;
};

std::shared_ptr<wsg::bus::config::Config> globalConfig;
std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;
std::unordered_map<std::string, ConnManagerWeakHolder> wsgIdSlotsConnManagerMap;
std::vector<ConnManagerWeakHolder> allGroupConnManager;
std::unordered_map<std::string, std::shared_ptr<wsg::bus::WsSlotConnClientManager>> wsSlotsConnManagerMap;
std::unordered_map<std::string, std::shared_ptr<wsg::bus::WssSlotConnClientManager>> wssSlotsConnManagerMap;


using namespace wsg::gateway;

namespace wsg {
    namespace gateway {
        namespace forward {
            bool forwardMessageToWsgGateway(const std::shared_ptr<std::string>& packMsg,
                              UnPackProtocolParser& unPackProtocolParser,
                              const std::shared_ptr<std::string>& from) {
                std::shared_ptr<std::string> toWsgId = unPackProtocolParser.parseWsgIdFromMsg(packMsg);
                if (toWsgId == nullptr || !toWsgId) {
                    if (wsgDebug) {
                        std::cout << "forwardMessageToWsgGateway wrong format message" << std::endl;
                    }
                    return false;
                }
                if (toWsgId == from || *toWsgId == *from) {
                    if (wsgDebug) {
                        std::cout << "forwardMessageToWsgGateway get same message wsgId from " << from << std::endl;
                    }
                    return false;
                }
                auto findIt = wsgIdSlotsConnManagerMap.find(*toWsgId);
                if (findIt == wsgIdSlotsConnManagerMap.end()) {
                    if (wsgDebug) {
                        std::cout << "forwardMessageToWsgGateway wsgId not found " << *toWsgId << std::endl;
                    }
                    return false;
                }
                if (findIt->second.isWss) {
                    wsg::bus::WssSlotConnClientManager* wssSlotConnManagerPtr = (wsg::bus::WssSlotConnClientManager*)findIt->second.connManager;
                    std::shared_ptr<RouteMessage> routeMessage = std::make_shared<RouteMessage>();
                    routeMessage->fromWsgId = from;
                    routeMessage->toWsgId = toWsgId;
                    routeMessage->msg = packMsg;
                    wssSlotConnManagerPtr->postRouteMessageToEncodeFrameThread(routeMessage);
                } else {
                    wsg::bus::WsSlotConnClientManager* wsSlotConnManagerPtr = (wsg::bus::WsSlotConnClientManager*)findIt->second.connManager;
                    std::shared_ptr<RouteMessage> routeMessage = std::make_shared<RouteMessage>();
                    routeMessage->fromWsgId = from;
                    routeMessage->toWsgId = toWsgId;
                    routeMessage->msg = packMsg;
                    wsSlotConnManagerPtr->postRouteMessageToEncodeFrameThread(routeMessage);
                }
                return true;
            }
        }
    }
}



//gflags的命令行支持，放到头实现中，防止多次初始化。
DEFINE_string(config_file, "wsgbus_config.json",
                 "specify config filename for wsgbus, usage: wsgbus -config_file=wsgbus_config.json ");

int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("wsgbus usage: ");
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
    try {
        nlohmann::json configJson = nlohmann::json::parse(*configFileJson, nullptr, true);
        if (!wsgBusParseConfig(configJson, globalConfig, configFinder)) {
            std::cout << "parse " + configFileName + " failed" << std::endl;
            return 0;
        }
    } catch(nlohmann::json::type_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    } catch(nlohmann::json::parse_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    }

    //group slot
    auto& wsgIdSlotsMap = configFinder->wsgIdSlotsMap;
    if (!wsgIdSlotsMap.empty()) {
        int64_t oneGroupNum = configFinder->wsgIdSlotsMap.size() /  globalConfig->getConnectWsgSlotsThreadGroupNum();
        if (oneGroupNum <= 0) {
            oneGroupNum = 1;
        }

        std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> oneGroupWsSlotsMap;
        std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot> oneGroupWssSlotsMap;

        for(auto wsgIdSlotIt = wsgIdSlotsMap.begin(); wsgIdSlotIt != wsgIdSlotsMap.end(); ++wsgIdSlotIt) {
            if ( wsgIdSlotIt->second.getIsWssProtocol()) {
                oneGroupWssSlotsMap[wsgIdSlotIt->first] = wsgIdSlotIt->second;
            } else {
                oneGroupWsSlotsMap[wsgIdSlotIt->first] = wsgIdSlotIt->second;
            }
            if (oneGroupWsSlotsMap.size() >= oneGroupNum) {
                std::shared_ptr<wsg::bus::WsSlotConnClientManager> wsSlotConnManager = std::make_shared<wsg::bus::WsSlotConnClientManager>();
                wsSlotConnManager->setSlotConnConfigMap(oneGroupWsSlotsMap);
                wsg::bus::WsSlotConnClientManager* wsSlotConnManagerPtr = wsSlotConnManager.get();
                ConnManagerWeakHolder weakHolder{wsSlotConnManagerPtr, false};
                for (auto oneItem : oneGroupWsSlotsMap) {
                    wsgIdSlotsConnManagerMap[oneItem.first] = weakHolder;
                    wsSlotsConnManagerMap[oneItem.first] = wsSlotConnManager;
                }
                allGroupConnManager.push_back(weakHolder);
                oneGroupWsSlotsMap = std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot>();
            }

            if (oneGroupWssSlotsMap.size() >= oneGroupNum) {
                std::shared_ptr<wsg::bus::WssSlotConnClientManager> wssSlotConnManager = std::make_shared<wsg::bus::WssSlotConnClientManager>();
                wssSlotConnManager->setSlotConnConfigMap(oneGroupWssSlotsMap);
                wsg::bus::WssSlotConnClientManager* wssSlotConnManagerPtr = wssSlotConnManager.get();
                ConnManagerWeakHolder weakHolder{wssSlotConnManagerPtr, true};
                for (auto oneItem : oneGroupWssSlotsMap) {
                    wsgIdSlotsConnManagerMap[oneItem.first] = weakHolder;
                    wssSlotsConnManagerMap[oneItem.first] = wssSlotConnManager;
                }
                allGroupConnManager.push_back(weakHolder);
                oneGroupWssSlotsMap = std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot>();
            }
        }
        //last remain group
        if (!oneGroupWsSlotsMap.empty()) {
            std::shared_ptr<wsg::bus::WsSlotConnClientManager> wsSlotConnManager = std::make_shared<wsg::bus::WsSlotConnClientManager>();
            wsSlotConnManager->setSlotConnConfigMap(oneGroupWsSlotsMap);
            wsg::bus::WsSlotConnClientManager* wsSlotConnManagerPtr = wsSlotConnManager.get();
            ConnManagerWeakHolder weakHolder{wsSlotConnManagerPtr, false};
            for (auto oneItem : oneGroupWsSlotsMap) {
                wsgIdSlotsConnManagerMap[oneItem.first] = weakHolder;
                wsSlotsConnManagerMap[oneItem.first] = wsSlotConnManager;
            }
            allGroupConnManager.push_back(weakHolder);
            oneGroupWsSlotsMap = std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot>();
        }

        if (!oneGroupWssSlotsMap.empty()) {
            std::shared_ptr<wsg::bus::WssSlotConnClientManager> wssSlotConnManager = std::make_shared<wsg::bus::WssSlotConnClientManager>();
            wssSlotConnManager->setSlotConnConfigMap(oneGroupWssSlotsMap);
            wsg::bus::WssSlotConnClientManager* wssSlotConnManagerPtr = wssSlotConnManager.get();
            ConnManagerWeakHolder weakHolder{wssSlotConnManagerPtr, true};
            for (auto oneItem : oneGroupWssSlotsMap) {
                wsgIdSlotsConnManagerMap[oneItem.first] = weakHolder;
                wssSlotsConnManagerMap[oneItem.first] = wssSlotConnManager;
            }
            allGroupConnManager.push_back(weakHolder);
            oneGroupWssSlotsMap = std::unordered_map<std::string, wsg::bus::config::ConnectWsgSlot>();
        }

    }

    std::vector<std::shared_ptr<std::thread>> threads;

    for (auto groupItem : allGroupConnManager) {
        std::shared_ptr<std::thread> thread;
         if (groupItem.isWss) {
             wsg::bus::WssSlotConnClientManager* wssSlotConnManagerPtr = ( wsg::bus::WssSlotConnClientManager*)groupItem.connManager;
             thread = std::make_shared<std::thread>([&, wssSlotConnManagerPtr]() {
                  wssSlotConnManagerPtr->run();
             });
         } else {
             wsg::bus::WsSlotConnClientManager* wsSlotConnManagerPtr = ( wsg::bus::WsSlotConnClientManager*)groupItem.connManager;
             thread = std::make_shared<std::thread>([&, wsSlotConnManagerPtr]() {
                  wsSlotConnManagerPtr->run();
             });
         }
         threads.push_back(thread);
    }

    std::shared_ptr<wsg::gateway::BusGatewayServer> busGatewayServer = std::make_shared<wsg::gateway::BusGatewayServer>();
    busGatewayServer->runApp();

    for (auto threadItem : threads) {
         threadItem->join();
    }
    
    gflags::ShutDownCommandLineFlags();

    return 0;
}
