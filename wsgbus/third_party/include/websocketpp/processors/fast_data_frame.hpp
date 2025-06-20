//
//  client_data_frame_prepare.hpp
//  websocketpp
//
//  Created by baojian on 2025/6/11.
//
#ifndef FAST_DATA_FRAME_HPP
#define FAST_DATA_FRAME_HPP

#include <websocketpp/config/core.hpp>

#include <websocketpp/processors/base.hpp>
#include <websocketpp/common/system_error.hpp>

#include <websocketpp/close.hpp>
#include <websocketpp/utilities.hpp>
#include <websocketpp/uri.hpp>

#include <websocketpp/processors/processor.hpp>


#include <websocketpp/frame.hpp>
#include <websocketpp/http/constants.hpp>

#include <websocketpp/utf8_validator.hpp>
#include <websocketpp/sha1/sha1.hpp>
#include <websocketpp/base64/base64.hpp>

#include <websocketpp/common/network.hpp>
#include <websocketpp/common/platforms.hpp>

#include <websocketpp/message_buffer/alloc.hpp>
#include <websocketpp/message_buffer/message.hpp>

#include <algorithm>
#include <cassert>
#include <string>
#include <vector>
#include <utility>
#include <thread>

namespace websocketpp {
    namespace processor {
    
        typedef websocketpp::message_buffer::message<message_buffer::alloc::con_msg_manager>
            message_type;
        typedef typename message_type::ptr message_ptr;
        
        typedef websocketpp::concurrency::basic concurrency_type;
        
        // RNG policies
        typedef websocketpp::random::random_device::int_generator_none_lock<uint32_t,
            concurrency_type> none_lock_rng_type;

    
        extern thread_local none_lock_rng_type _m_fast_rng;
    
        /**
         * will move paypoad frame in to avoid copy. you  should not use in payload after call this method.
         */
        inline message_ptr prepare_data_frame_fast(const std::shared_ptr<std::string>& payload) {

            std::string& i = *payload;
            frame::masking_key_type key;
            
            
            key.i = _m_fast_rng();
        
            size_t osize =  i.size();
            frame::basic_header h(frame::opcode::value::binary, osize, true, true, false);
            frame::extended_header e(osize, key.i);

            frame::masked_copy_simd128(i, i, key);
            
            message_ptr out = lib::make_shared<message_type>(std::move(i));
            frame::prepare_header_fast_to_header(h, e, out->get_mutable_header());
            out->set_prepared(true);
            out->set_opcode(frame::opcode::value::binary);
            return out;
        }
    }
    
   
}

#endif
