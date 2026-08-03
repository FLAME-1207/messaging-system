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

find_package(spdlog CONFIG REQUIRED)

add_subdirectory(common/logging)

if(IM_ENABLE_PROTOBUF)
    find_package(Protobuf REQUIRED)
    add_subdirectory(proto)
endif()

add_subdirectory(apps/bootstrap)

if(IM_ENABLE_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_test(NAME bootstrap_runs COMMAND im_bootstrap)
    add_subdirectory(tests)
endif()
