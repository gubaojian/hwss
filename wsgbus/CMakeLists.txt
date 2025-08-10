cmake_minimum_required(VERSION 3.16)
project(wsgbus)

set(CMAKE_CXX_STANDARD 20)


set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS} -DLIBUS_USE_OPENSSL -DUWS_USE_SIMDUTF -DUWS_HTTPRESPONSE_NO_WRITEMARK ")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DLIBUS_USE_OPENSSL -DUWS_USE_SIMDUTF -DUWS_HTTPRESPONSE_NO_WRITEMARK ")


if(CMAKE_BUILD_TYPE MATCHES "Debug")
    message(STATUS "************ CMake Debug Build ************")
    set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS} -g -fsanitize=address -fno-omit-frame-pointer ")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -fsanitize=address -fno-omit-frame-pointer ")
else()
    message(STATUS "************ CMake Release Build ************")
    add_definitions(-DNDEBUG)
    set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS}  -O3 ")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}  -O3 ")
endif()

## enable avx2 for uuid_v4
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -march=native")
elseif (CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
  set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")
endif ()


add_subdirectory(third_party)
include_directories(src)

include_directories(${CMAKE_SOURCE_DIR}/third_party)
include_directories(${CMAKE_SOURCE_DIR}/third_party/include)
include_directories(${CMAKE_SOURCE_DIR}/third_party/zlib-1.3.1)
include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/src/)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/src)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/json-3.11.3/single_include/nlohmann)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/yyjson-master/src) 
include_directories(${CMAKE_SOURCE_DIR}/third_party/simdutf/)
include_directories(${CMAKE_BINARY_DIR}/third_party/gflags/include)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/stduuid/include) 
include_directories(${CMAKE_SOURCE_DIR}/third_party/uuid_v4)  




set(OPENSSL_DIR $ENV{OPENSSL_DIR})
set(BOOST_DIR $ENV{BOOST_DIR})
if(OPENSSL_DIR)
   message("config OPENSSL_DIR from env ${OPENSSL_DIR}")
   message("config BOOST_DIR from env ${BOOST_DIR}")
else()
   if(APPLE)
    set(OPENSSL_DIR "/Users/efurture/wsgdeps/openssl")
    set(BOOST_DIR /Users/efurture/wsgdeps/boost)
   elseif(UNIX AND NOT APPLE)
      set(OPENSSL_DIR "/home/efurture/wsgdeps/openssl")
      set(BOOST_DIR /home/efurture/wsgdeps/boost)
   else()
     message("当前系统是 Windows，暂时不支持")
   endif()
endif()



include_directories(${BOOST_DIR}/include)

include_directories(${OPENSSL_DIR}/include)

include_directories(/usr/local/include)  

message("BOOST DIR ${BOOST_DIR}")
message("OPENSSL_DIR ${OPENSSL_DIR}")

## 静态库
set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})

find_library(crypto_STATIC_LIB NAMES crypto PATHS ${OPENSSL_DIR}/lib NO_DEFAULT_PATH
    STATIC)

find_library(ssl_STATIC_LIB NAMES ssl PATHS ${OPENSSL_DIR}/lib NO_DEFAULT_PATH
    STATIC)

if(NOT EXISTS ${crypto_STATIC_LIB})
   find_library(crypto_STATIC_LIB NAMES crypto PATHS ${OPENSSL_DIR}/lib64 NO_DEFAULT_PATH
    STATIC)
   find_library(ssl_STATIC_LIB NAMES ssl PATHS ${OPENSSL_DIR}/lib64 NO_DEFAULT_PATH
    STATIC)
endif()

find_library(ZLIB_LIB z ${CMAKE_SOURCE_DIR}/third_party/zlib-1.3.1/ NO_DEFAULT_PATH STATIC)

if(NOT EXISTS ${ssl_STATIC_LIB})
   message(FATAL_ERROR "ssl static library not found, please install openssl to config.sh dir")
else()
   message("find ssl static ${ssl_STATIC_LIB}")
endif()
    
if(NOT EXISTS ${crypto_STATIC_LIB})
   message(FATAL_ERROR "crypto static library not found, please install openssl to config.sh dir")
else()
   message("find crypto static ${crypto_STATIC_LIB} ")
endif()


if(NOT EXISTS ${ZLIB_LIB})
   message(FATAL_ERROR "zlib static library not found, please run deps_build.sh")
else()
   message("find zlib static ${ZLIB_LIB}")
endif()

message ("${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/uSockets.a")


set(WSGBUS_COMMON_SOURCES
      src/config/app_config.h
      src/config/wsg_bus_config.h
      src/config/wsg_bus_config_finder.h
      src/config/wsg_bus_config_parser.h
      src/config/wsg_bus_config_parser.cc
      src/util/file_util.h
      src/util/file_util.cc
      src/util/uuid_util.h
      src/util/uuid_util.cc
      src/util/query_parse.h
      src/util/query_parse.cc
      src/slot/WsSlotConnClientManager.hpp
      src/slot/WsSlotConnClientManager.cpp
      src/slot/WssSlotConnClientManager.hpp
      src/slot/WssSlotConnClientManager.cpp
      src/slot/WsgSlotClientCommon.cpp
      src/slot/WsgSlotClientCommon.h
      src/gateway/gateway_common.cc
      src/gateway/gateway_common.h
      src/html/html_code.h
      src/html/html_code.cpp
      src/wsgbus.h
      src/gateway/bus_gateway_server.h
      src/wsgbus.cc
)

set(SIMDJSON_SOURCES
      third_party/simdjson/simdjson.h
      third_party/simdjson/simdjson.cpp
      third_party/simdutf/simdutf.h
      third_party/simdutf/simdutf.cpp
        src/slot/WsgSlotClientCommon.cpp
)
 
# 配置静态链接
if(MSVC)
    # Windows/MSVC：使用静态运行时库
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GCC|Clang")
    # Linux/macOS：静态链接 C++ 标准库
    if(CMAKE_SYSTEM_NAME MATCHES "Linux")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static-libstdc++ -static-libgcc")
    elseif(CMAKE_SYSTEM_NAME MATCHES "Darwin|Apple")
    endif()
endif()

add_executable(wsgbus 
    ${WSGBUS_COMMON_SOURCES}
    ${SIMDJSON_SOURCES}
)

target_link_libraries(
  wsgbus
  ${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/uSockets.a
  ${ssl_STATIC_LIB}
  ${crypto_STATIC_LIB}
  ${ZLIB_LIB}
  yyjson
  pcre2-8-static
  gflags::gflags
)
