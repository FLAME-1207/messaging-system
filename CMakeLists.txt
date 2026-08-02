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

add_subdirectory(apps/bootstrap)

if(IM_ENABLE_TESTS)
    include(CTest)
    add_test(NAME bootstrap_runs COMMAND im_bootstrap)
endif()
