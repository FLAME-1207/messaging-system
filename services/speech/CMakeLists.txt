add_library(im_speech_service STATIC
    src/speech_service_impl.cpp
)

add_library(im::speech_service ALIAS im_speech_service)

target_include_directories(im_speech_service
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_speech_service
    PUBLIC
        im::rpc_speech_proto
        im::speech
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(im_speech_service PRIVATE -Wall -Wextra -Wpedantic)

add_executable(im_speech_service_server
    src/main.cpp
)

target_link_libraries(im_speech_service_server
    PRIVATE
        im::speech_service
        im::speech
        im::service
        im::rpc_speech_proto
        im::logging
        brpc::brpc
)

target_compile_options(im_speech_service_server PRIVATE -Wall -Wextra -Wpedantic)
