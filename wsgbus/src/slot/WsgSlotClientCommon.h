//
//  common.h
//  websocketpp
//
//  Created by efurture on 2025/5/24.
//
#ifndef WSG_SLOT_COMMON_H
#define WSG_SLOT_COMMON_H

#include <string>
#include <iostream>
#include <uuid/uuid.h>
#include <chrono>
#include <map>
#include <set>
#include <queue>
#include <list>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
#include <atomic>
#include <cstdlib>
#include <unistd.h>
#include "../common/ShortStringPool.h"
#include "../common/BatchPostMessage.hpp"
#include "../config/wsg_bus_config.h"
#include "../config/wsg_bus_config_finder.h"
#include "../gateway/gateway_common.h"

//定义合并buffer功能。把多个io合并到一次，提升效率。
#define USE_WSGBUS_MERGED_FRAME_BUFFER true

//单线程版本，无需加锁。
#define _WEBSOCKETPP_NO_THREADING_ true

// This works around a bug in Boost <= 1.80.0 when using Clang >=18.
// See https://github.com/bitcoin/bitcoin/issues/30751.
// https://github.com/bitcoin/bitcoin/pull/30821/files
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wenum-constexpr-conversion"
#endif
#include <boost/asio.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <websocketpp/config/asio_client.hpp>
#include "websocketpp/client.hpp"
#include "websocketpp/processors/fast_data_frame.hpp"

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// config/core_client.hpp中修改：
// enable_multithreading should be set to false, 两处

#ifdef NDEBUG
   #define wsgBusSlotDebug  false
#else
   #define wsgBusSlotDebug  true
#endif


typedef websocketpp::client<websocketpp::config::asio_client> plain_client;
typedef websocketpp::client<websocketpp::config::asio_tls_client> tls_client;
typedef websocketpp::config::asio_client::message_type::ptr message_ptr;


struct ws_connection_info{
    plain_client::connection_ptr conn = nullptr;
    std::shared_ptr<std::queue<std::shared_ptr<std::string>>> messageQueue = nullptr;
    std::shared_ptr<std::queue<message_ptr>> encodeFrameMessageQueue = nullptr;
    int64_t inMessageCount = 0;
    int64_t outMessageCount = 0;
    int32_t outRate = 0;
    int64_t outRateClockTime = 0;
    int32_t retryConnectTimes = 0;
};

struct wss_connection_info{
    tls_client::connection_ptr conn = nullptr;
    std::shared_ptr<std::queue<std::shared_ptr<std::string>>> messageQueue = nullptr; //normal message
    std::shared_ptr<std::queue<message_ptr>> encodeFrameMessageQueue = nullptr;
    int64_t inMessageCount = 0;
    int64_t outMessageCount = 0;
    int32_t outRate = 0;
    int64_t outRateClockTime = 0;
    int32_t retryConnectTimes = 0;
};


struct RouteMessage {
   std::shared_ptr<std::string> msg;
   std::shared_ptr<std::string> fromWsgId;
   std::shared_ptr<std::string> toWsgId;
};

struct EncodedFrameMessage {
   message_ptr encodedFrameMessage;
   std::shared_ptr<std::string> toWsgId;
};


using RouteMessageListPtr = std::shared_ptr<std::vector<std::shared_ptr<RouteMessage>>>;


extern std::shared_ptr<wsg::bus::config::ConfigFinder> configFinder;





#endif
