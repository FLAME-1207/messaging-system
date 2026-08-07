cmake_minimum_required(VERSION 3.16)

project(im_qt_proto VERSION 0.1 LANGUAGES CXX)

# 客户端公共协议生成入口
# 说明：qt_add_protobuf 会把 proto/ 目录下全部 .proto 生成 C++ 类并编入 im_qt_proto。
#       未来 Qt 客户端工程通过 add_subdirectory 引入本目录，再 target_link_libraries(客户端 im_qt_proto)
#       即可获得网关 HTTP 请求/响应与 WebSocket 通知的协议类。
# 用法：本目录与服务器根构建解耦，根 CMake 不会 add_subdirectory 它；
#       在装有 Qt 6（含 Protobuf 组件）的环境中单独配置本目录进行正式构建验证。

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Protobuf)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Protobuf)

file(GLOB QT_PROTO_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/proto/*.proto")

add_library(im_qt_proto STATIC)
qt_add_protobuf(im_qt_proto PROTO_FILES ${QT_PROTO_SRCS})
target_include_directories(im_qt_proto PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(im_qt_proto PUBLIC Qt${QT_VERSION_MAJOR}::Protobuf)
