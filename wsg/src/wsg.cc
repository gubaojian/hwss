#include "wsg.h"

#include "turbob64.h"
#include "jwt-cpp/jwt.h"

#include "gateway/gateway_common.h"
#include "gateway/client_gateway_server.h"
#include "gateway/admin_gateway_server.h"
#include "gateway/pusher_gateway_server.h"
#include "gateway/slot_gateway_server.h"


std::shared_ptr<wsg::config::Config> globalConfig;
std::shared_ptr<wsg::config::ConfigFinder> configFinder;

std::shared_ptr<ClientGatewayServer> clientGatewayServer;
std::shared_ptr<AdminGatewayServer>  adminGatewayServer;
std::shared_ptr<PusherGatewayServer> pusherGatewayServer;
std::shared_ptr<SlotGatewayServer> slotGatewayServer;


void printOpenSSLError() {
    unsigned long errCode;
    char errMsg[256];

    while ((errCode = ERR_get_error()) != 0) {
        ERR_error_string_n(errCode, errMsg, sizeof(errMsg));
        std::cerr << "OpenSSL Error: " << errMsg << std::endl;
    }
}

namespace wsg {
    namespace gateway {
        namespace forward {
            void forwardMessageToAdmin(std::shared_ptr<wsg::gateway::ForwardToAdminMessage>& forwardToAdminMessage) {
                if (adminGatewayServer) {
                    adminGatewayServer->postMessage(forwardToAdminMessage);
                }
            }

            void forwardMessageToClient(std::shared_ptr<wsg::gateway::ForwardToClientMessage>& forwardToClientMessage) {
                if (clientGatewayServer) {
                   clientGatewayServer->postMessage(forwardToClientMessage);
                }
            }
        }
    }
}



DEFINE_string(config_file, "wsg_config.json",
                 "specify config filename for wsg, usage: wsg -config_file=wsg_config.json ");


int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("wsg usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    std::srand((int)time(nullptr));

    //if(useDebugConfig) {
        FLAGS_config_file = "/Users/efurture/hwssgit/wsg/wsg_config.json";
        FLAGS_config_file = "/Users/efurture/hwssgit/test/wsg/wss/wsg_config.json";
    //}

    std::cout << "default config file: " << FLAGS_config_file << std::endl;
    auto configFileName = FLAGS_config_file;
    auto configFileJson = wsg::util::FileUtil::readFile(configFileName);
    if (configFileJson->empty()) {
        std::cout << "file: " + configFileName << " not exist " << std::endl;
        return 0;
    }
    configFinder = std::make_shared<wsg::config::ConfigFinder>();
    globalConfig = std::make_shared<wsg::config::Config>();


    try {
        nlohmann::json configJson = nlohmann::json::parse(*configFileJson, nullptr, true);
        if (!wsgParseConfig(configJson, globalConfig, configFinder)) {
            std::cout << "parse " + configFileName + " failed" << std::endl;
            return 0;
        }
        auto config = globalConfig.get();
        std::cout << globalConfig->getWsgId() << " will start。"  << std::endl;
    } catch(nlohmann::json::type_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    } catch(nlohmann::json::parse_error e) {
        std::cout << e.what() << std::endl;
        return 0;
    }

    clientGatewayServer = std::make_shared<ClientGatewayServer>();
    adminGatewayServer = std::make_shared<AdminGatewayServer>();
    pusherGatewayServer = std::make_shared<PusherGatewayServer>();
    slotGatewayServer = std::make_shared<SlotGatewayServer>();

    std::thread adminThread([] {
        adminGatewayServer->runApp();
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::thread pusherThread([] {
        if (!globalConfig->getPushers().empty()) {
            pusherGatewayServer->runApp();
        }
    });
    if (!globalConfig->getPushers().empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    std::thread slotThread([] {
        if (!globalConfig->getSlots().empty()) {
            slotGatewayServer->runApp();
        }
    });

    if (!globalConfig->getSlots().empty()) { //错开时序，防止打印log错乱
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    clientGatewayServer->runApp();
    adminThread.join();
    pusherThread.join();
    slotThread.join();

    gflags::ShutDownCommandLineFlags();
    return 0;
}
