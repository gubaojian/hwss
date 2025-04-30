
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>
#include <memory>
#include <random>


#include "../src/util/hwss_util.h"





extern int hex_bench_test_main(int argc, const char * argv[]);

extern int uuid_bench_test_main(int argc, const char * argv[]);

extern int encrypt_test_main(int argc, const char * argv[]);



int main(int argc, const char * argv[]) {
    std::string hello = "hello world";
    std::string hexHello = hwss::util::Util::HexEncode(hello);
    std::cout << "encode " << hexHello << std::endl;
    std::cout << "back " << hwss::util::Util::FromHex(hexHello) << std::endl;
    int run_program = 3;
    switch (run_program) {
        case 1:
            uuid_bench_test_main(argc, argv);
            break;
        case 2:
            hex_bench_test_main(argc, argv);
            break;
        case 3:
            encrypt_test_main(argc, argv);
            break;
        default:
            break;
    }
    std::cout << "run program " << run_program << " success " << std::endl;
    return 0;
}
