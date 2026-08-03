add_library(im_rpc_config STATIC
    src/rpc_server_config.cpp
)

add_library(im::rpc_config ALIAS im_rpc_config)

target_include_directories(im_rpc_config
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_rpc_config
    PUBLIC
        gflags::gflags
)

target_compile_options(im_rpc_config PRIVATE -Wall -Wextra -Wpedantic)
