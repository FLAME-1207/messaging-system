set(IM_BASE_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/base.proto"
)

set(IM_BASE_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/base.pb.cc"
)

set(IM_BASE_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/base.pb.h"
)

# Protobuf 3.12.4 的 proto3 optional 仍处于实验阶段，必须显式传入生成开关。
add_custom_command(
    OUTPUT
        ${IM_BASE_PROTO_SOURCES}
        ${IM_BASE_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_BASE_PROTO}"
    DEPENDS
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for base.proto"
    VERBATIM
)

add_library(im_base_proto STATIC
    ${IM_BASE_PROTO_SOURCES}
    ${IM_BASE_PROTO_HEADERS}
)

add_library(im::base_proto ALIAS im_base_proto)

target_include_directories(im_base_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_base_proto
    PUBLIC
        protobuf::libprotobuf
)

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
