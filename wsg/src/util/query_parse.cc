//
//  query_parse.cc
//  wsg
//
//  Created by efurture on 2024/10/21.
//

#include "query_parse.h"

namespace wsg {
    namespace util {
        std::map<std::string, std::string> Uri::parseQuery(const std::string& query) {
            std::map<std::string,std::string> params;
            size_t  pos = 0;
            do {
                auto end = query.find('&', pos);
                std::string kv;
                if (end != std::string::npos) {
                    kv = query.substr(pos, end - pos);
                    pos = end + 1;
                } else {
                    kv = query.substr(pos, query.length() - pos);
                    pos = -1;
                }
                size_t kpos = kv.find('=');
                if (kpos != std::string::npos) {
                    params[kv.substr(0, kpos)] = kv.substr(kpos+1, kv.length() - kpos - 1);
                }
            } while (pos > 0);
            return params;
        } 
        
        std::string Uri::getParameter(const std::map<std::string, std::string> parameters, const std::string& key) {
            const auto it = parameters.find(key);
            if (it != parameters.end()) {
                return it->second;
            }
            return "";
        }
    
    }
}
