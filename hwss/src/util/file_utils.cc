#include <memory>
#include <string>

namespace hwss {
    namespace util {
        class FileUtil {
            public:
              std::shared_ptr<std::string> FileStorage::get(const std::string &key)
                {
                    std::string fileName = getFileName(path, key);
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

            private:
              FileUtil(){}
        };
    }
}