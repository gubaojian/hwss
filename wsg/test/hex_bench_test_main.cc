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
#include "util/hex_util.h"

#include "cppcodec/base32_crockford.hpp"
#include "cppcodec/base64_rfc4648.hpp"
#include "cppcodec/hex_default_lower.hpp"




int hex_bench_test_main(int argc, const char * argv[]) {
    auto start = std::chrono::high_resolution_clock::now();
    auto end = std::chrono::high_resolution_clock::now();
    auto used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
  
    std::string hello = "hello world china 中国";
    std::string encodeHex = "";
    start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        encodeHex = wsg::util::Util::HexEncode(hello);
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "hex encode  " << used.count() << "ms " << std::endl;
    std::cout << "hex " << wsg::util::Util::HexEncode(hello) << std::endl;
    
    start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        wsg::util::Util::FromHex(encodeHex);
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "hex decode time " << used.count() << "ms " << std::endl;
    std::cout << "from hex  " <<  wsg::util::Util::FromHex(encodeHex)  << std::endl;

    std::cout << std::endl;
    std::cout << std::endl;

    start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        encodeHex = hex::encode(hello);
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "cppcodec hex encode  " << used.count() << "ms " << std::endl;
    std::cout << "cpp hex " << wsg::util::Util::HexEncode(hello) << std::endl;
    

    start = std::chrono::high_resolution_clock::now();
    for(int i=0; i<10000*100; i++) {
        auto it = hex::decode(encodeHex);
    }
    end = std::chrono::high_resolution_clock::now();
    used = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "hex decode time " << used.count() << "ms " << std::endl;
    auto it = hex::decode(encodeHex);
    std::cout << "from hex  " <<  std::string((char*)it.data(), it.size()) << std::endl;
    return 0;
}
