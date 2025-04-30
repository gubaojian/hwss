//
//  util.cpp
//  hwss
//
//  Created by efurture on 2024/10/21.
//

#include "hwss_util.h"
#include "hex.h"


/**
 * 
 * https://github.com/zbjornson/fast-hex
 * https://github.com/nervosnetwork/faster-hex 
 * 
 */

namespace hwss {
    namespace util {
        static constexpr char kEncoding[] = "0123456789abcdef";
    
        std::string Util::HexEncode(std::string_view input) {
           std::string result(input.size()*2, '\n');
           #if defined(__AVX2__)
             encodeHexVec((uint8_t*)result.data(), (uint8_t*)input.data(), input.size());
           #else
             encodeHex((uint8_t*)result.data(), (uint8_t*)input.data(), input.size());
           #endif
           return result;
        }
    
       std::string Util::FromHex(std::string_view input) {
           if (input.size()%2 != 0) {
               return "";
           }
           size_t len = input.size()/2;
           std::string result(len, '\n');
           #if defined(__AVX2__)
              decodeHexVec((uint8_t*)result.data(), (uint8_t*)input.data(), len);
           #else
              decodeHexLUT4((uint8_t*)result.data(), (uint8_t*)input.data(), len);
           #endif
           return result;
        }
    
        std::map<std::string, std::string> Util::parseQuery(std::string& query) {
            std::map<std::string,std::string> params;
            size_t  pos = 0;
            do {
                size_t end = query.find('&', pos);
                std::string kv;
                if (end >= 0) {
                    kv = query.substr(pos, end - pos);
                    pos = end + 1;
                } else {
                    kv = query.substr(pos, query.length() - pos);
                    pos = end;
                }
                size_t kpos = kv.find('=');
                std::cout << kv << std::endl;
                if (kpos > 0) {
                    params[kv.substr(0, kpos)] = kv.substr(kpos+1, kv.length() - kpos - 1);
                }
            } while (pos > 0);
            return params;
        }
    
    }
}
