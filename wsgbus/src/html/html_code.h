//
// Created by efurture on 25-7-22.
//

#ifndef HTML_CODE_H
#define HTML_CODE_H
#include <string>

namespace wsg {
    namespace html {
        const std::string errorIpPageJson = R"(
{"success":false,"code":-10,"msg":"invalid ip, not in whitelist"}
        )";

        const std::string& busQueryConnPageHtml();

    }
}

#endif //HTML_CODE_H
