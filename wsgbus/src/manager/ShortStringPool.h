
#ifndef SHORT_STRING_POOL_H
#define SHORT_STRING_POOL_H

#include <string>
#include <map>
#include <memory>


class ShortStringPool {
    public:
        ShortStringPool(int maxSize_):maxSize(maxSize_) {};
        ShortStringPool(const ShortStringPool&) = delete;
        ShortStringPool& operator=(const ShortStringPool&) = delete;
    
    public:
        std::shared_ptr<std::string> getString(const std::string& key) {
            if (shortStringMaps.size() > maxSize) {
                shortStringMaps.clear();
            }
            auto it = shortStringMaps.find(key);
            if (it != shortStringMaps.end()) {
                return it->second;
            }
            shortStringMaps[key] = std::make_shared<std::string>(key);
            return shortStringMaps.at(key);
        }
    
    private:
        std::unordered_map<std::string, std::shared_ptr<std::string>> shortStringMaps;
        size_t maxSize;
};

#endif