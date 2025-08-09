//
// Created by efurture on 25-8-9.
//

#include "gateway_common.h"

namespace wsg {
    namespace gateway {
        thread_local std::shared_ptr<char[]> encodeJsonBuffer = std::make_shared<char[]>(poolBufferSize);
    }
}
