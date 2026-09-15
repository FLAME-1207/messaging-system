cmake_minimum_required(VERSION 3.21)

project(im_qt_client VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Multimedia Network Protobuf WebSockets Widgets)
qt_standard_project_setup(REQUIRES 6.8)
set(CMAKE_AUTORCC ON)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
endif()

file(GLOB QT_PROTO_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/proto/*.proto"
)

add_library(im_qt_proto STATIC)
qt_add_protobuf(im_qt_proto PROTO_FILES ${QT_PROTO_FILES})
target_include_directories(im_qt_proto PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(im_qt_proto PUBLIC Qt6::Protobuf)

add_library(im_qt_client_core STATIC
    include/im/qt/app_config.h
    include/im/qt/app_window.h
    include/im/qt/audio_format_converter.h
    include/im/qt/audio_device_service.h
    include/im/qt/attachment_controller.h
    include/im/qt/attachment_policy.h
    include/im/qt/attachment_service.h
    include/im/qt/attachment_utils.h
    include/im/qt/auth_controller.h
    include/im/qt/auth_page.h
    include/im/qt/auth_service.h
    include/im/qt/client_error.h
    include/im/qt/chat_session_list_model.h
    include/im/qt/create_group_dialog.h
    include/im/qt/friend_api.h
    include/im/qt/friend_controller.h
    include/im/qt/friend_notification_router.h
    include/im/qt/friend_page.h
    include/im/qt/friend_search_dialog.h
    include/im/qt/friend_service.h
    include/im/qt/file_api.h
    include/im/qt/http_transport.h
    include/im/qt/image_preview_dialog.h
    include/im/qt/message_api.h
    include/im/qt/message_controller.h
    include/im/qt/message_history_controller.h
    include/im/qt/message_history_dialog.h
    include/im/qt/message_item_delegate.h
    include/im/qt/message_list_model.h
    include/im/qt/message_notification_router.h
    include/im/qt/message_proto_mapper.h
    include/im/qt/message_service.h
    include/im/qt/protobuf_http_client.h
    include/im/qt/profile_controller.h
    include/im/qt/profile_edit_dialog.h
    include/im/qt/profile_service.h
    include/im/qt/privacy_logger.h
    include/im/qt/qt_http_transport.h
    include/im/qt/qt_audio_device_service.h
    include/im/qt/qt_websocket_transport.h
    include/im/qt/realtime_controller.h
    include/im/qt/session_api.h
    include/im/qt/session_controller.h
    include/im/qt/session_notification_router.h
    include/im/qt/session_page.h
    include/im/qt/session_proto_mapper.h
    include/im/qt/session_service.h
    include/im/qt/speech_api.h
    include/im/qt/speech_service.h
    include/im/qt/user_api.h
    include/im/qt/user_detail_dialog.h
    include/im/qt/user_list_model.h
    include/im/qt/voice_controller.h
    include/im/qt/voice_policy.h
    include/im/qt/websocket_transport.h
    src/app_config.cpp
    src/app_window.cpp
    src/audio_format_converter.cpp
    src/attachment_controller.cpp
    src/attachment_utils.cpp
    src/auth_controller.cpp
    src/auth_page.cpp
    src/chat_session_list_model.cpp
    src/create_group_dialog.cpp
    src/friend_api.cpp
    src/friend_controller.cpp
    src/friend_notification_router.cpp
    src/friend_page.cpp
    src/friend_search_dialog.cpp
    src/file_api.cpp
    src/image_preview_dialog.cpp
    src/message_api.cpp
    src/message_controller.cpp
    src/message_history_controller.cpp
    src/message_history_dialog.cpp
    src/message_item_delegate.cpp
    src/message_list_model.cpp
    src/message_notification_router.cpp
    src/message_proto_mapper.cpp
    src/message_service.cpp
    src/protobuf_http_client.cpp
    src/profile_controller.cpp
    src/profile_edit_dialog.cpp
    src/privacy_logger.cpp
    src/qt_audio_device_service.cpp
    src/qt_http_transport.cpp
    src/qt_websocket_transport.cpp
    src/realtime_controller.cpp
    src/session_api.cpp
    src/session_controller.cpp
    src/session_notification_router.cpp
    src/session_page.cpp
    src/session_proto_mapper.cpp
    src/speech_api.cpp
    src/user_api.cpp
    src/user_detail_dialog.cpp
    src/user_list_model.cpp
    src/voice_controller.cpp
)
target_include_directories(im_qt_client_core PUBLIC include)
target_link_libraries(im_qt_client_core PUBLIC
    im_qt_proto
    Qt6::Network
    Qt6::Multimedia
    Qt6::Protobuf
    Qt6::WebSockets
    Qt6::Widgets
)

qt_add_executable(im_qt_client
    resources/client.qrc
    src/main.cpp
)
target_link_libraries(im_qt_client PRIVATE im_qt_client_core im_qt_proto)

if(BUILD_TESTING)
    function(add_im_qt_test target source)
        qt_add_executable(${target} ${source})
        target_link_libraries(${target} PRIVATE
            im_qt_client_core
            im_qt_proto
            Qt6::Test
        )
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        )
    endfunction()

    add_im_qt_test(im_qt_app_config_test tests/app_config_test.cpp)
    add_im_qt_test(im_qt_app_window_test tests/app_window_test.cpp)
    add_im_qt_test(im_qt_attachment_controller_test tests/attachment_controller_test.cpp)
    add_im_qt_test(im_qt_attachment_utils_test tests/attachment_utils_test.cpp)
    add_im_qt_test(im_qt_file_api_test tests/file_api_test.cpp)
    add_im_qt_test(im_qt_http_transport_test tests/http_transport_test.cpp)
    add_im_qt_test(im_qt_protobuf_http_client_test tests/protobuf_http_client_test.cpp)
    add_im_qt_test(im_qt_protocol_roundtrip_test tests/protocol_roundtrip_test.cpp)
    add_im_qt_test(im_qt_user_api_test tests/user_api_test.cpp)
    add_im_qt_test(im_qt_auth_flow_test tests/auth_flow_test.cpp)
    target_sources(im_qt_auth_flow_test PRIVATE resources/client.qrc)
    add_im_qt_test(im_qt_phone_auth_flow_test tests/phone_auth_flow_test.cpp)
    add_im_qt_test(im_qt_realtime_controller_test tests/realtime_controller_test.cpp)
    add_im_qt_test(im_qt_profile_controller_test tests/profile_controller_test.cpp)
    add_im_qt_test(im_qt_profile_edit_dialog_test tests/profile_edit_dialog_test.cpp)
    add_im_qt_test(im_qt_privacy_logger_test tests/privacy_logger_test.cpp)
    add_im_qt_test(im_qt_websocket_transport_test tests/websocket_transport_test.cpp)
    add_im_qt_test(im_qt_friend_api_test tests/friend_api_test.cpp)
    add_im_qt_test(im_qt_friend_controller_test tests/friend_controller_test.cpp)
    add_im_qt_test(im_qt_friend_notification_router_test tests/friend_notification_router_test.cpp)
    add_im_qt_test(im_qt_friend_ui_test tests/friend_ui_test.cpp)
    target_sources(im_qt_friend_ui_test PRIVATE resources/client.qrc)
    add_im_qt_test(im_qt_session_api_test tests/session_api_test.cpp)
    add_im_qt_test(im_qt_session_controller_test tests/session_controller_test.cpp)
    add_im_qt_test(im_qt_session_notification_router_test tests/session_notification_router_test.cpp)
    add_im_qt_test(im_qt_session_ui_test tests/session_ui_test.cpp)
    target_sources(im_qt_session_ui_test PRIVATE resources/client.qrc)
    add_im_qt_test(im_qt_speech_api_test tests/speech_api_test.cpp)
    add_im_qt_test(im_qt_message_api_test tests/message_api_test.cpp)
    add_im_qt_test(im_qt_message_controller_test tests/message_controller_test.cpp)
    add_im_qt_test(im_qt_message_history_controller_test tests/message_history_controller_test.cpp)
    add_im_qt_test(im_qt_message_history_ui_test tests/message_history_ui_test.cpp)
    target_sources(im_qt_message_history_ui_test PRIVATE resources/client.qrc)
    add_im_qt_test(im_qt_message_notification_router_test tests/message_notification_router_test.cpp)
    add_im_qt_test(im_qt_message_model_test tests/message_model_test.cpp)
    add_im_qt_test(im_qt_message_ui_test tests/message_ui_test.cpp)
    target_sources(im_qt_message_ui_test PRIVATE resources/client.qrc)
    add_im_qt_test(im_qt_voice_controller_test tests/voice_controller_test.cpp)
    add_im_qt_test(im_qt_voice_policy_test tests/voice_policy_test.cpp)
endif()
