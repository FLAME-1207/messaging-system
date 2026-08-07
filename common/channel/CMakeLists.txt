add_library(im_channel INTERFACE)
add_library(im::channel ALIAS im_channel)

target_include_directories(im_channel
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_channel
    INTERFACE
        im::logging
        brpc::brpc
)
