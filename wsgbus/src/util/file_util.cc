#include "file_util.h"


namespace wsg {
    namespace bus {
    namespace util {
        std::shared_ptr<std::string> FileUtil::readFile(const std::string&  fileName){
            std::filesystem::path filePath = fileName;
            if (!std::filesystem::exists(filePath))
            {
                return std::make_shared<std::string>();
            }
            std::ifstream in(fileName, std::ios_base::in | std::ios_base::binary);
            std::string fileData((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::shared_ptr<std::string> data = std::make_shared<std::string>(std::move(fileData));
            in.close();
            return data;
        }

        bool FileUtil::exists(const std::string &fileName) {
            std::filesystem::path filePath = fileName;
            if (std::filesystem::exists(filePath))
            {
                return true;
            }
            return false;
        }


    }
}
}
