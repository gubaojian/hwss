#ifndef uuid_util_h
#define uuid_util_h

#include <memory>
#include <string>
#include <stdio.h>


/**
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
              static std::string genUUID();
              
              /** boost MT19937 uuid 生成，速度最快 */
              static std::string genMT19937UUID();
            
              /** lib uuid 生成，速度也很快 */
              static std::string genUUIDByLibUUID();
            
            private:
                UUIDUtil(){}
        };
    }
}




#endif /* uuid_util.h */
