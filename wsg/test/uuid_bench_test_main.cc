//
//  uuid_bench_test_main.cc
//  wsg
//
//  Created by efurture on 2024/10/25.
//

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>
#include <memory>
#include <random>

#include "util/file_util.h"
#include "util/uuid_util.h"

int uuid_bench_test_main(int argc, const char * argv[]) {
    auto start = std::chrono::high_resolution_clock::now();
    auto end = std::chrono::high_resolution_clock::now();
    auto used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
  

   start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        wsg::util::UUIDUtil::genStdUUID();
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "lib std uuid " << used.count() << "ms " << std::endl;
    
    start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        wsg::util::UUIDUtil::genFastUUIDByAVX2();
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "lib fast uuid time " << used.count() << "ms " << std::endl;
    return 0;
}
