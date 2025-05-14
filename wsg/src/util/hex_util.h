//
//  hex_util.hpp
//  wsg
//
//  Created by efurture on 2024/10/21.
//

#ifndef hex_util_h
#define hex_util_h

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>

#include <stdio.h>



namespace wsg {
    namespace util {
        class Util {
            public:
              static std::string HexEncode(std::string_view input);
              static std::string FromHex(std::string_view input);
              //static std::map<std::string, std::string> parseQuery(std::string& query);
            
            private:
               Util(){}
        };
    }
}



#endif /* hex_util_h */
