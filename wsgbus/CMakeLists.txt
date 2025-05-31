cmake_minimum_required(VERSION 3.30.0)
project(wsgbus)

set(CMAKE_CXX_STANDARD 20)


set(CMAKE_C_FLAGS "${CMAKE_CXX_FLAGS} -DLIBUS_USE_OPENSSL -DUWS_HTTPRESPONSE_NO_WRITEMARK ")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DLIBUS_USE_OPENSSL -DUWS_HTTPRESPONSE_NO_WRITEMARK ")



if(CMAKE_BUILD_TYPE MATCHES "Debug")
  message(STATUS "************ CMake Debug Build ************")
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


include_directories(${CMAKE_SOURCE_DIR}/third_party)
include_directories(${CMAKE_SOURCE_DIR}/third_party/include)
include_directories(${CMAKE_SOURCE_DIR}/third_party/zlib-1.2.12)
include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/src/)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/src)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/json-3.11.3/single_include/nlohmann)  
include_directories(${CMAKE_SOURCE_DIR}/third_party/yyjson-master/src) 

include_directories(${CMAKE_BINARY_DIR}/third_party/gflags/include)  

include_directories(${CMAKE_SOURCE_DIR}/third_party/stduuid/include) 
include_directories(${CMAKE_SOURCE_DIR}/third_party/uuid_v4)  


set(BOOST_INSTALL_DIR ${CMAKE_SOURCE_DIR}/third_party/build/boost)
set(OPENSSL_INSTALL_DIR ${CMAKE_SOURCE_DIR}/third_party/build/openssl)


include_directories(${BOOST_INSTALL_DIR}/include)

include_directories(${OPENSSL_INSTALL_DIR}/include)

include_directories(/usr/local/include)  

message("BOOST DIR ${BOOST_INSTALL_DIR}")
message("OPENSSL_DIR ${OPENSSL_INSTALL_DIR}")

## 静态库
set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})

find_library(crypto_STATIC_LIB NAMES crypto PATHS ${OPENSSL_INSTALL_DIR}/lib NO_DEFAULT_PATH
    STATIC)

find_library(ssl_STATIC_LIB NAMES ssl PATHS ${OPENSSL_INSTALL_DIR}/lib NO_DEFAULT_PATH
    STATIC)

find_library(ZLIB_LIB z ${CMAKE_SOURCE_DIR}/third_party/zlib-1.2.12/ NO_DEFAULT_PATH STATIC)



if(NOT EXISTS ${crypto_STATIC_LIB})
   message(FATAL_ERROR "crypto static library not found, please run build_deps.sh")
else()
   message("find crypto static ${crypto_STATIC_LIB} ")
endif()


if(NOT EXISTS ${ssl_STATIC_LIB})
   message(FATAL_ERROR "ssl static library not found, please run build_deps.sh")
else()
   message("find ssl static ${ssl_STATIC_LIB}")
endif()

if(NOT EXISTS ${ZLIB_LIB})
   message(FATAL_ERROR "zlib static library not found, please run build_deps.sh")
else()
   message("find zlib static ${ZLIB_LIB}")
endif()


set(WSGBUS_COMMON_SOURCES
      src/manager/WsSlotManager.hpp
      src/manager/WsSlotManager.cpp
      src/manager/WssSlotManager.hpp
      src/manager/WssSlotManager.cpp
      src/manager/WsgSlotCommon.h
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
)

set(SIMDJSON_SOURCES
      third_party/simdjson/simdjson.h
      third_party/simdjson/simdjson.cpp
)

add_executable(wsgbus 
    ${WSGBUS_COMMON_SOURCES}
    ${SIMDJSON_SOURCES}
    src/wsgbus.h
    src/bus_pusher_server.h
    src/wsgbus.cpp
)

target_link_libraries(
  wsgbus
  ${crypto_STATIC_LIB}
  ${ssl_STATIC_LIB}
  ${ZLIB_LIB}
  ${CMAKE_SOURCE_DIR}/third_party/uWebSockets/uSockets/uSockets.a
  yyjson
  gflags::gflags
)