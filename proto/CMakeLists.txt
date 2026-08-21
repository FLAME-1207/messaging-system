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

set(IM_RPC_USER_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/user.pb.cc"
)

set(IM_RPC_USER_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/user.pb.h"
)

# user.proto 使用 proto3 optional；显式传入实验开关以兼容固定的 Protobuf 3.12.4。
add_custom_command(
    OUTPUT
        ${IM_RPC_USER_PROTO_SOURCES}
        ${IM_RPC_USER_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_USER_PROTO}"
    DEPENDS
        "${IM_RPC_USER_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/user.proto"
    VERBATIM
)

add_library(im_rpc_user_proto STATIC
    ${IM_RPC_USER_PROTO_SOURCES}
    ${IM_RPC_USER_PROTO_HEADERS}
)

add_library(im::rpc_user_proto ALIAS im_rpc_user_proto)

# user.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_user_proto im_base_proto)

target_include_directories(im_rpc_user_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_user_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_RPC_FILE_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/file.proto"
)

set(IM_RPC_FILE_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/file.pb.cc"
)

set(IM_RPC_FILE_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/file.pb.h"
)

# file.proto 使用 proto3 optional；显式传入实验开关以兼容固定的 Protobuf 3.12.4。
add_custom_command(
    OUTPUT
        ${IM_RPC_FILE_PROTO_SOURCES}
        ${IM_RPC_FILE_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_FILE_PROTO}"
    DEPENDS
        "${IM_RPC_FILE_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/file.proto"
    VERBATIM
)

add_library(im_rpc_file_proto STATIC
    ${IM_RPC_FILE_PROTO_SOURCES}
    ${IM_RPC_FILE_PROTO_HEADERS}
)

add_library(im::rpc_file_proto ALIAS im_rpc_file_proto)

# file.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_file_proto im_base_proto)

target_include_directories(im_rpc_file_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_file_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_RPC_SPEECH_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/speech.proto"
)

set(IM_RPC_SPEECH_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/speech.pb.cc"
)

set(IM_RPC_SPEECH_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/speech.pb.h"
)

# speech.proto 使用 proto3 optional；显式传入实验开关以兼容固定的 Protobuf 3.12.4。
add_custom_command(
    OUTPUT
        ${IM_RPC_SPEECH_PROTO_SOURCES}
        ${IM_RPC_SPEECH_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_SPEECH_PROTO}"
    DEPENDS
        "${IM_RPC_SPEECH_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/speech.proto"
    VERBATIM
)

add_library(im_rpc_speech_proto STATIC
    ${IM_RPC_SPEECH_PROTO_SOURCES}
    ${IM_RPC_SPEECH_PROTO_HEADERS}
)

add_library(im::rpc_speech_proto ALIAS im_rpc_speech_proto)

target_include_directories(im_rpc_speech_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_speech_proto
    PUBLIC
        protobuf::libprotobuf
)

set(IM_RPC_TRANSMITE_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/transmite.proto"
)

set(IM_RPC_TRANSMITE_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/transmite.pb.cc"
)

set(IM_RPC_TRANSMITE_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/transmite.pb.h"
)

# transmite.proto 导入 base.proto 且使用 proto3 optional；固定 Protobuf 3.12.4 需要实验开关。
add_custom_command(
    OUTPUT
        ${IM_RPC_TRANSMITE_PROTO_SOURCES}
        ${IM_RPC_TRANSMITE_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_TRANSMITE_PROTO}"
    DEPENDS
        "${IM_RPC_TRANSMITE_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/transmite.proto"
    VERBATIM
)

add_library(im_rpc_transmite_proto STATIC
    ${IM_RPC_TRANSMITE_PROTO_SOURCES}
    ${IM_RPC_TRANSMITE_PROTO_HEADERS}
)

add_library(im::rpc_transmite_proto ALIAS im_rpc_transmite_proto)

# transmite.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_transmite_proto im_base_proto)

target_include_directories(im_rpc_transmite_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_transmite_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_RPC_MESSAGE_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/message.proto"
)

set(IM_RPC_MESSAGE_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/message.pb.cc"
)

set(IM_RPC_MESSAGE_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/message.pb.h"
)

# message.proto 导入 base.proto 且使用 proto3 optional；固定 Protobuf 3.12.4 需要实验开关。
add_custom_command(
    OUTPUT
        ${IM_RPC_MESSAGE_PROTO_SOURCES}
        ${IM_RPC_MESSAGE_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_MESSAGE_PROTO}"
    DEPENDS
        "${IM_RPC_MESSAGE_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/message.proto"
    VERBATIM
)

add_library(im_rpc_message_proto STATIC
    ${IM_RPC_MESSAGE_PROTO_SOURCES}
    ${IM_RPC_MESSAGE_PROTO_HEADERS}
)

add_library(im::rpc_message_proto ALIAS im_rpc_message_proto)

# message.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_message_proto im_base_proto)

target_include_directories(im_rpc_message_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_message_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_RPC_FRIEND_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/friend.proto"
)

set(IM_RPC_FRIEND_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/friend.pb.cc"
)

set(IM_RPC_FRIEND_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/friend.pb.h"
)

# friend.proto 导入 base.proto 且使用 proto3 optional；固定 Protobuf 3.12.4 需要实验开关。
add_custom_command(
    OUTPUT
        ${IM_RPC_FRIEND_PROTO_SOURCES}
        ${IM_RPC_FRIEND_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_FRIEND_PROTO}"
    DEPENDS
        "${IM_RPC_FRIEND_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/friend.proto"
    VERBATIM
)

add_library(im_rpc_friend_proto STATIC
    ${IM_RPC_FRIEND_PROTO_SOURCES}
    ${IM_RPC_FRIEND_PROTO_HEADERS}
)

add_library(im::rpc_friend_proto ALIAS im_rpc_friend_proto)

# friend.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_friend_proto im_base_proto)

target_include_directories(im_rpc_friend_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_friend_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_RPC_NOTIFY_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/rpc/notify.proto"
)

set(IM_RPC_NOTIFY_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/notify.pb.cc"
)

set(IM_RPC_NOTIFY_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/notify.pb.h"
)

# notify.proto 导入 base.proto 且使用 proto3 optional；固定 Protobuf 3.12.4 需要实验开关。
add_custom_command(
    OUTPUT
        ${IM_RPC_NOTIFY_PROTO_SOURCES}
        ${IM_RPC_NOTIFY_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/rpc"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "--experimental_allow_proto3_optional"
        "${IM_RPC_NOTIFY_PROTO}"
    DEPENDS
        "${IM_RPC_NOTIFY_PROTO}"
        "${IM_BASE_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for rpc/notify.proto"
    VERBATIM
)

add_library(im_rpc_notify_proto STATIC
    ${IM_RPC_NOTIFY_PROTO_SOURCES}
    ${IM_RPC_NOTIFY_PROTO_HEADERS}
)

add_library(im::rpc_notify_proto ALIAS im_rpc_notify_proto)

# notify.pb.h 会包含生成的 base.pb.h，显式保证公共协议先完成生成。
add_dependencies(im_rpc_notify_proto im_base_proto)

target_include_directories(im_rpc_notify_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_rpc_notify_proto
    PUBLIC
        im::base_proto
        protobuf::libprotobuf
)

set(IM_GATEWAY_PROTO
    "${CMAKE_CURRENT_SOURCE_DIR}/gateway.proto"
)

set(IM_GATEWAY_PROTO_SOURCES
    "${CMAKE_CURRENT_BINARY_DIR}/gateway.pb.cc"
)

set(IM_GATEWAY_PROTO_HEADERS
    "${CMAKE_CURRENT_BINARY_DIR}/gateway.pb.h"
)

add_custom_command(
    OUTPUT
        ${IM_GATEWAY_PROTO_SOURCES}
        ${IM_GATEWAY_PROTO_HEADERS}
    COMMAND protobuf::protoc
    ARGS
        "--cpp_out=${CMAKE_CURRENT_BINARY_DIR}"
        "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}"
        "${IM_GATEWAY_PROTO}"
    DEPENDS
        "${IM_GATEWAY_PROTO}"
        protobuf::protoc
    COMMENT "Generating C++ sources for gateway.proto"
    VERBATIM
)

add_library(im_gateway_proto STATIC
    ${IM_GATEWAY_PROTO_SOURCES}
    ${IM_GATEWAY_PROTO_HEADERS}
)

add_library(im::gateway_proto ALIAS im_gateway_proto)

target_include_directories(im_gateway_proto
    PUBLIC
        "${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(im_gateway_proto
    PUBLIC
        protobuf::libprotobuf
)
