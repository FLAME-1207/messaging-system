set(IM_RPC_ECHO_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/echo.proto"
)

set(PROTOBUF_GENERATE_CPP_APPEND_PATH TRUE)

protobuf_generate_cpp(
    IM_RPC_ECHO_PROTO_SOURCES
    IM_RPC_ECHO_PROTO_HEADERS
    "${IM_RPC_ECHO_PROTO}"
)

add_library(im_rpc_echo_proto STATIC
    ${IM_RPC_ECHO_PROTO_SOURCES}
    ${IM_RPC_ECHO_PROTO_HEADERS}
)

add_library(im::rpc_echo_proto ALIAS im_rpc_echo_proto)

target_include_directories(im_rpc_echo_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_echo_proto
    PUBLIC
        protobuf::libprotobuf
)

set(IM_RPC_USER_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/user.proto"
)

protobuf_generate_cpp(
    IM_RPC_USER_PROTO_SOURCES
    IM_RPC_USER_PROTO_HEADERS
    "${IM_RPC_USER_PROTO}"
)

add_library(im_rpc_user_proto STATIC
    ${IM_RPC_USER_PROTO_SOURCES}
    ${IM_RPC_USER_PROTO_HEADERS}
)

add_library(im::rpc_user_proto ALIAS im_rpc_user_proto)

target_include_directories(im_rpc_user_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_user_proto
    PUBLIC
        protobuf::libprotobuf
)
