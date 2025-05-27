//
//  util.cpp
//  wsg
//
//  Created by efurture on 2024/10/21.
//

#include "hex_util.h"
#include "hex.h"


/**
 * 
 * https://github.com/zbjornson/fast-hex
 * https://github.com/nervosnetwork/faster-hex 
 * 
 */

namespace wsg {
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
    
    }
}
