//
// Created by efurture on 25-8-9.
//
#include "WsgSlotClientCommon.h"

namespace websocketpp {
    namespace processor {
        thread_local none_lock_rng_type _m_fast_rng;
    }
}
