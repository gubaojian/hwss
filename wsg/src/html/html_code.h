//
// Created by efurture on 25-7-22.
//

#ifndef HTML_CODE_H
#define HTML_CODE_H
#include <string>

namespace wsg {
    namespace html {
        const std::string& clientQueryConnPageHtml();

        const std::string errorIpPageJson = R"(
{"success":false,"code":-10,"msg":"invalid ip, not in whitelist"}
        )";

        const std::string& adminQueryConnPageHtml();


        const std::string&  slotQueryConnPageHtml();


        const std::string& pusherQueryConnPageHtml();

    }
}

#endif //HTML_CODE_H
