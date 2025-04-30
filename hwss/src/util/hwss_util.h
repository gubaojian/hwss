//
//  util.hpp
//  hwss
//
//  Created by efurture on 2024/10/21.
//

#ifndef hwss_util_h
#define hwss_util_h

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>

#include <stdio.h>



namespace hwss {
    namespace util {
        class Util {
            public:
              static std::string HexEncode(std::string_view input);
              static std::string FromHex(std::string_view input);
              static std::map<std::string, std::string> parseQuery(std::string& query);
            
            private:
               Util(){}
        };
    }
}



#endif /* hwss_util_h */
