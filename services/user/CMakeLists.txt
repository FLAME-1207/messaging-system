add_library(im_user_service STATIC
    src/in_memory_user_repository.cpp
    src/user_service_impl.cpp
)

add_library(im::user_service ALIAS im_user_service)

target_include_directories(im_user_service
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_user_service
    PUBLIC
        im::rpc_user_proto
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(im_user_service PRIVATE -Wall -Wextra -Wpedantic)

add_executable(im_user_service_server
    src/main.cpp
)

target_link_libraries(im_user_service_server
    PRIVATE
        im::user_service
        im::rpc_config
        im::logging
        brpc::brpc
)

target_compile_options(im_user_service_server PRIVATE -Wall -Wextra -Wpedantic)
