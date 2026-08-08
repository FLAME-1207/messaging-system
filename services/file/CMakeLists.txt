add_library(im_file_service STATIC
    src/file_service_impl.cpp
)

add_library(im::file_service ALIAS im_file_service)

target_include_directories(im_file_service
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_file_service
    PUBLIC
        im::rpc_file_proto
        im::storage
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(im_file_service PRIVATE -Wall -Wextra -Wpedantic)

add_executable(im_file_service_server
    src/main.cpp
)

target_link_libraries(im_file_service_server
    PRIVATE
        im::file_service
        im::storage
        im::service
        im::rpc_file_proto
        im::logging
        brpc::brpc
)

target_compile_options(im_file_service_server PRIVATE -Wall -Wextra -Wpedantic)
