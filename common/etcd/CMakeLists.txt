find_path(IM_ETCD_CPP_API_INCLUDE_DIR
    NAMES etcd/Client.hpp
)

find_library(IM_ETCD_CPP_API_LIBRARY
    NAMES etcd-cpp-api
)

add_library(im_etcd
    src/registry.cpp
    src/discovery.cpp
)

add_library(im::etcd ALIAS im_etcd)

target_include_directories(im_etcd
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    SYSTEM PUBLIC
        "${IM_ETCD_CPP_API_INCLUDE_DIR}"
)

target_link_libraries(im_etcd
    PUBLIC
        "${IM_ETCD_CPP_API_LIBRARY}"
)

if(MSVC)
    target_compile_options(im_etcd PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_etcd PRIVATE -Wall -Wextra -Wpedantic)
endif()
