
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <iostream>
#include <memory>
#include <random>



extern int uuid_bench_test_main(int argc, const char * argv[]);


int main(int argc, const char * argv[]) {
    int run_program = 1;
    switch (run_program) {
        case 1:
            uuid_bench_test_main(argc, argv);
            break;
        default:
            break;
    }
    std::cout << "run program " << run_program << " success " << std::endl;
    return 0;
}
