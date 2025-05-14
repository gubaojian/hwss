//
//  hex_util.hpp
//  wsg
//
//  Created by efurture on 2024/10/21.
//

#ifndef query_parse_h
#define query_parse_h

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>

#include <stdio.h>



namespace wsg {
    namespace util {
        class Uri {
            public:
              static std::map<std::string, std::string> parseQuery(const std::string& query);
              static std::string getParameter(const std::map<std::string, std::string> parameters, const std::string& key);
            private:
               Uri(){}
        };
    }
}



#endif /* query_parse_h */
