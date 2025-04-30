#include "uuid_util.h"
#include <random>
#include <algorithm>
// 为了防止uuid.h和其它头文件冲突，把其名字改为 std_uuid.h
#include "std_uuid.h"

#include "uuid_v4.h"

namespace hwss {
    namespace util {
      
        
        std::mt19937 _createMT19937Engine(){
            std::random_device rd;
            auto seed_data = std::array<int, std::mt19937::state_size> {};
            std::generate(std::begin(seed_data), std::end(seed_data), std::ref(rd));
            std::seed_seq seq(std::begin(seed_data), std::end(seed_data));
            std::mt19937 engine(seq);
            return engine;
        }
        
        std::string UUIDUtil::genUUID() {
            //默认采用加速实现，有兼容性问题时，通过macro切换。
            return genFastUUIDByAVX2();
        }
    
        std::string UUIDUtil::genStdUUID() {
            static std::mt19937 engine = _createMT19937Engine();
            static uuids::uuid_random_generator gen(engine);
            auto uuid = gen();
            return uuids::to_string(uuid);
        }
    
        std::string UUIDUtil::genFastUUIDByAVX2() {
            //vector extension avx2
            static UUIDv4::UUIDGenerator<std::mt19937_64> uuidGenerator;
            UUIDv4::UUID uuid = uuidGenerator.getUUID();
            return uuid.str();
        }
    
    }
}
