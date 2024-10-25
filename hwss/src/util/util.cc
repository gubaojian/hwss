//
//  util.cpp
//  hwss
//
//  Created by efurture on 2024/10/21.
//

#include "util.h"
#include "hex.h"




namespace hwss {
    namespace util {
        static constexpr char kEncoding[] = "0123456789abcdef";
    
        std::string Util::HexEncode(std::string_view input) {
            std::string result;
             result.reserve(input.size() * 2);
             for (char c : input) {
               uint8_t b = static_cast<uint8_t>(c);
               result.push_back(kEncoding[b >> 4]);
               result.push_back(kEncoding[b & 0xF]);
             }
             return result;
        }
    
       std::vector<char> Util::FromHex(std::string_view input) {
           std::vector<char> res;
           
           return res;
        }
    }
}
