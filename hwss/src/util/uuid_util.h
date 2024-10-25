#ifndef uuid_util_h
#define uuid_util_h

#include <memory>
#include <string>
#include <stdio.h>
#include <iostream>


#define USE


/**
 
  https://github.com/crashoz/uuid_v4/
  https://github.com/mariusbancila/stduuid/
  https://www.boost.org/doc/libs/1_86_0/libs/uuid/doc/html/uuid.html
 
  性能对比：100万次：
 system uuid 373ms
 system uuid share buffer 297ms
 boost uuid random 1572ms  (不要用boost 的 random genetor , 速度很慢)
 boost with share buffer uuid 1477ms  (不要用boost 的 random genetor , 速度很慢)
 boost 19937 uuid 163ms
 boost rand48 uuid 224ms
 */

namespace hwss {
    namespace util {
        class UUIDUtil {
            public:
            
              /**默认c++库实现的生成器*/
              static std::string genUUID();
            
            
              static std::string genStdUUID();
              
              /** uuid_v4 加速器 */
              static std::string genFastUUIDByAVX2();
            
            
            private:
                UUIDUtil(){}
        };
    }
}




#endif /* uuid_util.h */
