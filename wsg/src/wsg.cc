#include "wsg.h"
#include "turbob64.h"
#include "jwt-cpp/jwt.h"

#ifdef __GLIBC__
 #include <malloc.h>
#endif

#include "gateway/client_gateway_server.h"



std::shared_ptr<wsg::config::Config> globalConfig;
std::shared_ptr<wsg::config::ConfigFinder> configFinder;
std::shared_ptr<wsg::ServiceFinder> serviceFinder;


//can only be used in client gateway thread
std::shared_ptr<wsg::gateway::ClientFinderService> clientFinderService;



DEFINE_string(config_file, "wsg_config.json",
                 "specify config filename for wsg, usage: wsg -config_file=wsg_config.json ");


int main(int argc, const char * argv[]) {
    gflags::SetVersionString("0.0.1");
    gflags::SetUsageMessage("wsg usage: ");
    gflags::ParseCommandLineFlags(&argc, const_cast<char***>(&argv), false);
    std::srand((int)time(NULL));

    if(useDebugConfig) {
        FLAGS_config_file = "/Users/efurture/hwssgit/wsg/wsg_config.json";
    }


    std::cout << "default config file: " << FLAGS_config_file << std::endl;
    auto configFileName = FLAGS_config_file;
    auto configFileJson = wsg::util::FileUtil::readFile(configFileName);
    if (configFileJson->empty()) {
        std::cout << "file: " + configFileName << " not exist " << std::endl;
        return 0;
    }
    configFinder = std::make_shared<wsg::config::ConfigFinder>();
    serviceFinder =std::make_shared<wsg::ServiceFinder>();
    serviceFinder->slotConnIds = std::make_shared<std::vector<std::string>>();
    globalConfig = std::make_shared<wsg::config::Config>();

    clientFinderService = std::make_shared<wsg::gateway::ClientFinderService>();
    clientFinderService->slotConnIds = std::make_shared<std::vector<std::string>>();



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
    
    serviceFinder->clockTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    
    wsg::gateway::gatewaySecondClockTime =  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    

    wsg::client_gateway_server::runApp();
   

    gflags::ShutDownCommandLineFlags();
    return 0;
}
