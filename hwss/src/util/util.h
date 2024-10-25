//
//  util.hpp
//  hwss
//
//  Created by efurture on 2024/10/21.
//

#ifndef util_h
#define util_h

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
              static std::vector<char> FromHex(std::string_view input);
            
            private:
               Util(){}
        };
    }
}



#endif /* util_h */
