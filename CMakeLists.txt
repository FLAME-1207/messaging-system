cmake_minimum_required(VERSION 3.20)

project(
    micro_im_server
    VERSION 0.1.0
    DESCRIPTION "C++ microservice instant messaging server"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(IM_ENABLE_TESTS "Build project tests" ON)
option(IM_ENABLE_PROTOBUF "Build Protobuf protocol targets" OFF)
option(IM_ENABLE_BRPC "Build brpc RPC integration targets" OFF)
option(IM_ENABLE_ETCD "Build Etcd service discovery targets" OFF)
option(IM_ENABLE_ES "Build Elasticsearch user index targets" OFF)
option(IM_ENABLE_REDIS "Build Redis temporary-state targets" OFF)
option(IM_ENABLE_RABBITMQ "Build RabbitMQ publishing targets" OFF)
option(IM_ENABLE_GATEWAY "Build HTTP and WebSocket gateway targets" OFF)
set(IM_BRPC_ROOT "" CACHE PATH "Path to the brpc build output directory")
set(IM_ES_ROOT "" CACHE PATH "Pinned elasticlient and CPR installation prefix")
set(IM_REDIS_ROOT "" CACHE PATH "Pinned redis-plus-plus installation prefix")
set(IM_RABBITMQ_ROOT "" CACHE PATH "Pinned AMQP-CPP installation prefix")
set(IM_HTTP_ROOT "" CACHE PATH "Pinned cpp-httplib 0.16.0 source or installation prefix")
set(IM_WEBSOCKETPP_ROOT "" CACHE PATH "Pinned websocketpp 0.8.2 source or installation prefix")

if(IM_ENABLE_BRPC AND NOT IM_ENABLE_PROTOBUF)
    message(FATAL_ERROR "IM_ENABLE_BRPC requires IM_ENABLE_PROTOBUF=ON")
endif()

if(IM_ENABLE_RABBITMQ AND (NOT IM_ENABLE_BRPC OR NOT IM_ENABLE_ETCD))
    message(FATAL_ERROR "IM_ENABLE_RABBITMQ requires IM_ENABLE_BRPC=ON and IM_ENABLE_ETCD=ON")
endif()

if(IM_ENABLE_GATEWAY AND
   (NOT IM_ENABLE_BRPC OR NOT IM_ENABLE_ETCD OR NOT IM_ENABLE_REDIS))
    message(FATAL_ERROR
        "IM_ENABLE_GATEWAY requires IM_ENABLE_BRPC=ON, IM_ENABLE_ETCD=ON and IM_ENABLE_REDIS=ON")
endif()

if(IM_ENABLE_GATEWAY)
    if(NOT IM_HTTP_ROOT OR NOT IM_WEBSOCKETPP_ROOT)
        message(FATAL_ERROR
            "IM_ENABLE_GATEWAY requires pinned IM_HTTP_ROOT and IM_WEBSOCKETPP_ROOT")
    endif()
    find_package(Threads REQUIRED)
    find_package(Boost 1.74 REQUIRED COMPONENTS system)
    find_path(IM_HTTPLIB_INCLUDE_DIR
        NAMES httplib.h
        PATHS "${IM_HTTP_ROOT}/include" "${IM_HTTP_ROOT}"
        NO_DEFAULT_PATH)
    find_path(IM_WEBSOCKETPP_INCLUDE_DIR
        NAMES websocketpp/version.hpp
        PATHS "${IM_WEBSOCKETPP_ROOT}/include" "${IM_WEBSOCKETPP_ROOT}"
        NO_DEFAULT_PATH)
    if(NOT IM_HTTPLIB_INCLUDE_DIR OR NOT IM_WEBSOCKETPP_INCLUDE_DIR)
        message(FATAL_ERROR
            "Gateway dependencies must provide httplib.h and websocketpp/version.hpp under the pinned roots")
    endif()
    file(STRINGS "${IM_HTTPLIB_INCLUDE_DIR}/httplib.h" IM_HTTPLIB_VERSION_LINE
        REGEX "^#define CPPHTTPLIB_VERSION ")
    if(NOT IM_HTTPLIB_VERSION_LINE MATCHES "0\\.16\\.0")
        message(FATAL_ERROR "cpp-httplib must be pinned to 0.16.0")
    endif()
    file(READ "${IM_WEBSOCKETPP_INCLUDE_DIR}/websocketpp/version.hpp"
        IM_WEBSOCKETPP_VERSION_CONTENT)
    if(NOT IM_WEBSOCKETPP_VERSION_CONTENT MATCHES
       "major_version[ \t]*=[ \t]*0[ \t]*;" OR
       NOT IM_WEBSOCKETPP_VERSION_CONTENT MATCHES
       "minor_version[ \t]*=[ \t]*8[ \t]*;" OR
       NOT IM_WEBSOCKETPP_VERSION_CONTENT MATCHES
       "patch_version[ \t]*=[ \t]*2[ \t]*;")
        message(FATAL_ERROR "websocketpp must be pinned to 0.8.2")
    endif()
    add_library(im_gateway_httplib INTERFACE)
    add_library(im::gateway_httplib ALIAS im_gateway_httplib)
    target_include_directories(
        im_gateway_httplib INTERFACE "${IM_HTTPLIB_INCLUDE_DIR}")
    add_library(im_gateway_websocketpp INTERFACE)
    add_library(im::gateway_websocketpp ALIAS im_gateway_websocketpp)
    target_include_directories(
        im_gateway_websocketpp INTERFACE "${IM_WEBSOCKETPP_INCLUDE_DIR}")
endif()

if(IM_ENABLE_BRPC AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "IM_ENABLE_BRPC is currently supported only on Linux")
endif()

find_package(spdlog CONFIG REQUIRED)

add_subdirectory(common/logging)
add_subdirectory(common/id)

# ODB 持久化层：自动检测编译器与库，检测通过则构建
find_program(IM_ODB_COMPILER odb)
find_path(IM_ODB_INCLUDE_DIR odb/database.hxx)
find_library(IM_ODB_LIBRARY odb)
find_library(IM_ODB_MYSQL_LIBRARY odb-mysql)
find_library(IM_MYSQLCLIENT_LIBRARY mysqlclient)

if(IM_ODB_COMPILER AND IM_ODB_INCLUDE_DIR AND IM_ODB_LIBRARY
   AND IM_ODB_MYSQL_LIBRARY AND IM_MYSQLCLIENT_LIBRARY)
    add_subdirectory(common/odb)
    set(IM_ODB_AVAILABLE ON)
else()
    message(STATUS "ODB 工具链未检测到，跳过 common/odb（Ubuntu: sudo apt install odb libodb-dev libodb-mysql-dev libmysqlclient-dev）")
endif()

if(IM_ENABLE_ES)
    if(NOT IM_ODB_AVAILABLE)
        message(FATAL_ERROR "IM_ENABLE_ES requires the ODB/MySQL user entity target")
    endif()
    if(NOT IM_ES_ROOT)
        message(FATAL_ERROR
            "IM_ENABLE_ES requires IM_ES_ROOT to select one pinned elasticlient/CPR installation")
    endif()

    find_path(IM_ELASTICLIENT_INCLUDE_DIR
        NAMES elasticlient/client.h
        PATHS "${IM_ES_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(IM_ELASTICLIENT_LIBRARY
        NAMES elasticlient
        PATHS "${IM_ES_ROOT}/lib" "${IM_ES_ROOT}/lib64"
        NO_DEFAULT_PATH)
    find_path(IM_CPR_INCLUDE_DIR
        NAMES cpr/cpr.h
        PATHS "${IM_ES_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(IM_CPR_LIBRARY
        NAMES cpr
        PATHS "${IM_ES_ROOT}/lib" "${IM_ES_ROOT}/lib64"
        NO_DEFAULT_PATH)

    find_package(Threads REQUIRED)
    find_package(jsoncpp CONFIG QUIET)
    if(TARGET JsonCpp::JsonCpp)
        set(IM_JSONCPP_LINK_TARGET JsonCpp::JsonCpp)
    elseif(TARGET jsoncpp_lib)
        set(IM_JSONCPP_LINK_TARGET jsoncpp_lib)
    elseif(TARGET jsoncpp_static)
        set(IM_JSONCPP_LINK_TARGET jsoncpp_static)
    else()
        find_path(IM_JSONCPP_INCLUDE_DIR NAMES json/json.h PATH_SUFFIXES jsoncpp)
        find_library(IM_JSONCPP_LIBRARY NAMES jsoncpp)
        if(IM_JSONCPP_INCLUDE_DIR AND IM_JSONCPP_LIBRARY)
            add_library(im_es_jsoncpp UNKNOWN IMPORTED)
            set_target_properties(im_es_jsoncpp PROPERTIES
                IMPORTED_LOCATION "${IM_JSONCPP_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${IM_JSONCPP_INCLUDE_DIR}")
            set(IM_JSONCPP_LINK_TARGET im_es_jsoncpp)
        endif()
    endif()

    if(NOT IM_ELASTICLIENT_INCLUDE_DIR OR NOT IM_ELASTICLIENT_LIBRARY
       OR NOT IM_CPR_INCLUDE_DIR OR NOT IM_CPR_LIBRARY
       OR NOT IM_JSONCPP_LINK_TARGET)
        message(FATAL_ERROR
            "IM_ENABLE_ES requires pinned elasticlient/CPR under IM_ES_ROOT and jsoncpp; "
            "see docs/user-service-es.md")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
       (IM_ELASTICLIENT_LIBRARY MATCHES "\\.a$" OR
        IM_CPR_LIBRARY MATCHES "\\.a$"))
        message(FATAL_ERROR
            "IM_ES_ROOT must contain the documented shared elasticlient/CPR build; "
            "static archives do not carry all transitive CURL dependencies")
    endif()

    add_library(im_es_cpr UNKNOWN IMPORTED)
    set_target_properties(im_es_cpr PROPERTIES
        IMPORTED_LOCATION "${IM_CPR_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${IM_CPR_INCLUDE_DIR}")
    set(IM_CPR_LINK_TARGET im_es_cpr)

    add_library(im_es_elasticlient UNKNOWN IMPORTED)
    set_target_properties(im_es_elasticlient PROPERTIES
        IMPORTED_LOCATION "${IM_ELASTICLIENT_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${IM_ELASTICLIENT_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES im_es_cpr)
    add_library(elasticlient::elasticlient ALIAS im_es_elasticlient)

    add_subdirectory(common/es)
endif()

if(IM_ENABLE_REDIS)
    if(NOT IM_REDIS_ROOT)
        message(FATAL_ERROR
            "IM_ENABLE_REDIS requires IM_REDIS_ROOT to select one pinned redis-plus-plus installation")
    endif()

    find_package(Threads REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(IM_HIREDIS REQUIRED IMPORTED_TARGET hiredis=0.14.1)

    find_path(IM_REDIS_PLUS_PLUS_INCLUDE_DIR
        NAMES sw/redis++/redis++.h
        PATHS "${IM_REDIS_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(IM_REDIS_PLUS_PLUS_LIBRARY
        NAMES redis++
        PATHS "${IM_REDIS_ROOT}/lib" "${IM_REDIS_ROOT}/lib64"
        NO_DEFAULT_PATH)

    if(NOT IM_REDIS_PLUS_PLUS_INCLUDE_DIR OR NOT IM_REDIS_PLUS_PLUS_LIBRARY)
        message(FATAL_ERROR
            "IM_ENABLE_REDIS requires pkg-config hiredis and pinned redis-plus-plus under IM_REDIS_ROOT; "
            "see docs/user-service-redis.md")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
       IM_REDIS_PLUS_PLUS_LIBRARY MATCHES "\\.a$")
        message(FATAL_ERROR
            "IM_REDIS_ROOT must contain the documented shared redis-plus-plus build")
    endif()

    add_library(im_redis_plus_plus_dependency UNKNOWN IMPORTED)
    set_target_properties(im_redis_plus_plus_dependency PROPERTIES
        IMPORTED_LOCATION "${IM_REDIS_PLUS_PLUS_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${IM_REDIS_PLUS_PLUS_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "PkgConfig::IM_HIREDIS;Threads::Threads")

    add_subdirectory(common/redis)
endif()

if(IM_ENABLE_RABBITMQ)
    if(NOT IM_ODB_AVAILABLE)
        message(FATAL_ERROR "IM_ENABLE_RABBITMQ requires the ODB/MySQL target")
    endif()
    if(NOT IM_RABBITMQ_ROOT)
        message(FATAL_ERROR
            "IM_ENABLE_RABBITMQ requires IM_RABBITMQ_ROOT to select the prepared AMQP-CPP installation")
    endif()

    find_package(Threads REQUIRED)
    find_package(OpenSSL REQUIRED)
    find_path(IM_AMQP_CPP_INCLUDE_DIR
        NAMES amqpcpp.h
        PATHS "${IM_RABBITMQ_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(IM_AMQP_CPP_LIBRARY
        NAMES amqpcpp
        PATHS "${IM_RABBITMQ_ROOT}/lib" "${IM_RABBITMQ_ROOT}/lib64"
        NO_DEFAULT_PATH)
    find_library(IM_LIBEV_LIBRARY NAMES ev)
    if(NOT IM_AMQP_CPP_INCLUDE_DIR OR NOT IM_AMQP_CPP_LIBRARY OR NOT IM_LIBEV_LIBRARY)
        message(FATAL_ERROR
            "IM_ENABLE_RABBITMQ requires AMQP-CPP under IM_RABBITMQ_ROOT and the system libev library")
    endif()
endif()

add_subdirectory(common/rabbitmq)

if(IM_ENABLE_PROTOBUF)
    find_package(Protobuf REQUIRED)
    add_subdirectory(proto)
endif()

if(IM_ENABLE_ETCD)
    add_subdirectory(common/etcd)
endif()

if(IM_ENABLE_BRPC)
    list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
    find_package(brpc REQUIRED)
    add_subdirectory(common/config)
    add_subdirectory(common/channel)
    add_subdirectory(services/user)
endif()

if(IM_ENABLE_BRPC AND IM_ENABLE_ETCD)
    add_subdirectory(common/service)
    add_subdirectory(services/transmit)
    add_subdirectory(common/speech)
    add_subdirectory(common/storage)
    add_subdirectory(services/speech)
    add_subdirectory(services/file)
endif()

if(IM_ENABLE_BRPC AND IM_ENABLE_ETCD AND IM_ENABLE_ES)
    add_subdirectory(services/friend)
    add_subdirectory(services/message)
endif()

if(IM_ENABLE_GATEWAY)
    add_subdirectory(services/gateway)
endif()

add_subdirectory(apps/bootstrap)

if(IM_ENABLE_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_test(NAME bootstrap_runs COMMAND im_bootstrap)
    add_subdirectory(tests)
endif()
