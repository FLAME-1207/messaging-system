if(NOT TARGET im_redis OR NOT TARGET im_etcd OR NOT TARGET im_channel)
    message(FATAL_ERROR "The gateway service requires Redis, Etcd and Channel targets")
endif()

add_library(im_gateway_core STATIC
    src/connection_registry.cpp
    src/gateway_session.cpp
    src/http_processor.cpp
    src/rpc_caller.cpp
    src/websocket_core.cpp
)

add_library(im::gateway_core ALIAS im_gateway_core)

target_include_directories(im_gateway_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(im_gateway_core
    PUBLIC
        im::gateway_proto
        im::rpc_file_proto
        im::rpc_friend_proto
        im::rpc_message_proto
        im::rpc_notify_proto
        im::rpc_speech_proto
        im::rpc_transmite_proto
        im::rpc_user_proto
    PRIVATE
        im::channel
        im::redis
        im::logging
        brpc::brpc
)

target_compile_options(im_gateway_core PRIVATE -Wall -Wextra -Wpedantic)

add_library(im_gateway_transport STATIC
    src/http_server.cpp
    src/websocket_server.cpp
)

add_library(im::gateway_transport ALIAS im_gateway_transport)

target_include_directories(im_gateway_transport
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(im_gateway_transport
    PUBLIC
        im::gateway_core
        im::gateway_httplib
        im::gateway_websocketpp
        Boost::system
        Threads::Threads
    PRIVATE
        im::logging
)

target_compile_options(im_gateway_transport PRIVATE -Wall -Wextra -Wpedantic)

add_executable(im_gateway_server src/main.cpp)

target_link_libraries(im_gateway_server
    PRIVATE
        im::gateway_transport
        im::etcd
        im::service
        im::channel
        im::redis
        im::logging
        gflags::gflags
        Threads::Threads
)

target_compile_options(im_gateway_server PRIVATE -Wall -Wextra -Wpedantic)
