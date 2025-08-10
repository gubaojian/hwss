#ifndef file_util_h
#define file_util_h

#include <memory>
#include <string>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdio.h>



namespace wsg {
    namespace bus {
    namespace util {
        class FileUtil {
            public:
              static std::shared_ptr<std::string> readFile(const std::string& fileName);
              static bool exists(const std::string&  fileName);

            private:
               FileUtil(){}
        };
    }
}
}




#endif /* file_util.h */
