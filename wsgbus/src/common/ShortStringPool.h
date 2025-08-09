
#ifndef SHORT_STRING_POOL_H
#define SHORT_STRING_POOL_H

#include <string>
#include <map>
#include <memory>
#include <string_view>


class ShortStringPool {
    public:
        ShortStringPool(int maxSize_):maxSize(maxSize_) {
            shortStrings = new std::shared_ptr<std::string>[maxSize];
        };

        ~ShortStringPool() {
            if (shortStrings != nullptr) {
                delete [] shortStrings;
                shortStrings = nullptr;
            }
        }

        ShortStringPool(const ShortStringPool&) = delete;
        ShortStringPool& operator=(const ShortStringPool&) = delete;
    
    public:
        std::shared_ptr<std::string> getString(const std::string& key) {
            std::string_view view(key.data(), key.size());
            return getString(view);
        }
    
        std::shared_ptr<std::string> getString(const char* data, size_t length) {
            std::string_view view(data, length);
            return getString(view);
        }

        std::shared_ptr<std::string> fromStringView(std::string_view& view) {
            return getString(view);
        }
       
        std::shared_ptr<std::string> getString(std::string_view& view) {
            size_t index = hash(view) % maxSize;
            std::shared_ptr<std::string> it = shortStrings[index];
            if (it) {
                if (it->size() == view.length()) {
                    if (std::memcmp(it->data(), view.data(), view.length()) == 0) {
                       return it;
                    }
                }
            }
            it = std::make_shared<std::string>(view);
            shortStrings[index] = it;
            return it;
        }
    
    private:
        size_t maxSize;
        std::shared_ptr<std::string>* shortStrings;
        std::hash<std::string_view> hash;
};

#endif