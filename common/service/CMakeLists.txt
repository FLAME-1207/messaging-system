add_library(im_service STATIC
    src/options.cpp
    src/server.cpp
)

add_library(im::service ALIAS im_service)

target_include_directories(im_service
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_service
    PUBLIC
        im::etcd
        im::logging
        gflags::gflags
        brpc::brpc
)

target_compile_options(im_service PRIVATE -Wall -Wextra -Wpedantic)
