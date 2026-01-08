## cmake version
cmake_minimum_required(VERSION 3.16)

## project name
project(wsg)

## should set this by command  cmake -DCMAKE_BUILD_TYPE=Debug or cmake -DCMAKE_BUILD_TYPE=Release
##set(CMAKE_BUILD_TYPE Debug)
##set(CMAKE_BUILD_TYPE Release)

# specify the C++ standard
set(CMAKE_CXX_STANDARD 20)

set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS} -DLIBUS_USE_OPENSSL -DUWS_USE_SIMDUTF -DUWS_HTTPRESPONSE_NO_WRITEMARK ")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}  -DLIBUS_USE_OPENSSL -DUWS_USE_SIMDUTF -DUWS_HTTPRESPONSE_NO_WRITEMARK ")


if(DEFINED CMAKE_CURRENT_USER_DIR)  # 额外检查变量是否定义（避免极端环境问题）
    set(USER_HOME_DIR "${CMAKE_CURRENT_USER_DIR}")
else()
    # 降级处理：若变量未定义（理论上 3.14+ 不会出现），通过环境变量兼容
    if(WIN32)
        set(USER_HOME_DIR "$ENV{USERPROFILE}")
    else()
        set(USER_HOME_DIR "$ENV{HOME}")
    endif()
endif()


if(EXISTS "${USER_HOME_DIR}")
    message(STATUS "current user home dir: ${USER_HOME_DIR}")
else()
    message(WARNING "cann't found current user home dir: ${USER_HOME_DIR}")
endif()








if(CMAKE_BUILD_TYPE MATCHES "Debug")
  message(STATUS "************ CMake Debug Build ************")
  set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC -fsanitize=address -fno-omit-frame-pointer ")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC  -fsanitize=address -fno-omit-frame-pointer ")
  set(OPENSSL_DIR "${USER_HOME_DIR}/cdeps_debug/openssl")
else()
  message(STATUS "************ CMake Release Build ************")
  add_definitions(-DNDEBUG)
  set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS}  -O3 ")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}  -O3 ")
  set(OPENSSL_DIR "${USER_HOME_DIR}/cdeps/openssl")
endif()

message("OPENSSL_DIR ${OPENSSL_DIR}")


## enable avx2 for uuid_v4
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -march=native")
elseif (CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
  set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
  set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")
endif ()


enable_testing()
# add third party library
add_subdirectory(third_party)
include_directories(src)
include_directories(${gtest_build_include_dirs})

include_directories(${CMAKE_SOURCE_DIR}/third_party/googletest-1.15.2/googletest/include)

include_directories(${CMAKE_SOURCE_DIR}/third_party/zlib-1.3.1)

include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/src/)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/src)  


message("${CMAKE_SOURCE_DIR}/third_party/uWebSockets/src/ ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_BINARY_DIR}  ${GFLAGS_INCLUDE_DIR}")



include_directories(${CMAKE_SOURCE_DIR}/third_party/libuuid-1.0.3/)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/yyjson-master/src)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/robin-map-master/include)

include_directories(${CMAKE_SOURCE_DIR}/third_party/simdutf/)


include_directories(${CMAKE_SOURCE_DIR}/third_party/json-3.11.3/single_include/nlohmann)  



include_directories(${CMAKE_SOURCE_DIR}/third_party/cppcodec-master)  


include_directories(${CMAKE_SOURCE_DIR}/third_party/uuid_v4)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/stduuid/include)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/fast-hex/src)


include_directories(${CMAKE_BINARY_DIR}/third_party/gflags/include)
include_directories(${CMAKE_BINARY_DIR}/third_party/pcre2-10.45)


include_directories(${CMAKE_SOURCE_DIR}/third_party/jwt)  


include_directories(/usr/local/include)  


get_property(dirs DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY INCLUDE_DIRECTORIES)

message(">>> include_dirs=${dirs}") #打印一下目录情况

set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})


find_library(UUID_STATIC_LIB uuid ${CMAKE_SOURCE_DIR}/third_party/libuuid-1.0.3/.libs/ NO_DEFAULT_PATH)


## 添加NO_DEFAULT_PATH 仅从路径里面找，防止找到系统的共享库
## https://cmake.org/cmake/help/v3.3/command/find_library.html
## 修改后删除build的目录下的CMakeCache.txt生效
find_library(ZLIB_LIB z ${CMAKE_SOURCE_DIR}/third_party/zlib-1.3.1/ NO_DEFAULT_PATH)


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


message("uuid ${UUID_STATIC_LIB} found ${ZLIB_LIB} ${ssl_STATIC_LIB} ")


if(NOT EXISTS ${ZLIB_LIB})
   message(FATAL_ERROR "zlib static library not found, please run deps_build.sh")
else()
   message("find zlib static ${ZLIB_LIB}")
endif()

if(NOT EXISTS ${UUID_STATIC_LIB})
   message(FATAL_ERROR "uuid static library not found, please run deps_build.sh")
else()
   message("find uuid static ${UUID_STATIC_LIB}")
endif()


if(NOT EXISTS ${crypto_STATIC_LIB})
   message(FATAL_ERROR "crypto static library not found, please run config.sh and config OPENSSL_DIR ")
else()
   message("find crypto static ${crypto_STATIC_LIB}")
endif()


if(NOT EXISTS ${ssl_STATIC_LIB})
   message(FATAL_ERROR "ssl static library not found, please run config.sh  and config OPENSSL_DIR ")
else()
   message("find ssl static ${ssl_STATIC_LIB}")
endif()


set(FAST_HEX_SOURCES
      third_party/fast-hex/src/hex.h
      third_party/fast-hex/src/hex.cc
      third_party/simdutf/simdutf.h
      third_party/simdutf/simdutf.cpp
)


set(WSG_COMMON_SOURCES
      src/util/file_util.h
      src/util/file_util.cc
      src/util/uuid_util.h
      src/util/uuid_util.cc
      src/util/hex_util.h
      src/util/hex_util.cc
      src/util/query_parse.h
      src/util/query_parse.cc
      src/config/wsg_config.h
      src/config/wsg_config_finder.h
      src/config/wsg_config_parser.h
      src/config/wsg_config_parser.cc
      src/gateway/admin_gateway_server.h
)





## wsg executable
add_executable(wsg
       ${FAST_HEX_SOURCES}
       ${WSG_COMMON_SOURCES}
       src/wsg.h
       src/wsg.cc
       src/gateway/pack_unpack_protocol.h
       src/html/html_code.h
       src/html/html_code.cpp
       src/gateway/ip_matcher_pcre2.h
)


target_link_libraries(
  wsg
  ${UUID_STATIC_LIB}
  ${ZLIB_LIB}
  ${ssl_STATIC_LIB}
  ${crypto_STATIC_LIB}
  ${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/uSockets.a
  yyjson
  base64
  gflags::gflags
  pcre2-8-static
)

if(CMAKE_BUILD_TYPE MATCHES "Debug")
    set(OPENSSL_SOURCE_DIR "${USER_HOME_DIR}/cdeps_source/openssl-3.5.2")
    set(DEBUG_SOURCE_DIRS
            "${OPENSSL_SOURCE_DIR}/crypto/"
            "${OPENSSL_SOURCE_DIR}/crypto/bio"
            "${OPENSSL_SOURCE_DIR}/ssl/"
    )
    target_include_directories(wsg
            PRIVATE
            $<$<CONFIG:Debug>:${DEBUG_SOURCE_DIRS}>  # 仅 Debug 模式生效
    )
endif()


## wsg test executable
add_executable(wsg_test
       ${FAST_HEX_SOURCES}
       ${WSG_COMMON_SOURCES}
       test/hex_bench_test_main.cc
       test/uuid_bench_test_main.cc
       test/wsg_test.cc
)
  

target_link_libraries(
  wsg_test
  ${UUID_STATIC_LIB}
  ${ZLIB_LIB}
  ${ssl_STATIC_LIB}
  ${crypto_STATIC_LIB}
  ${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/uSockets.a
  yyjson
  gflags::gflags
)

