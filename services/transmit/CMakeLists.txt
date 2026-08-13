if(NOT TARGET im_odb)
    message(FATAL_ERROR "The message transmit service requires the ODB/MySQL target")
endif()

add_library(im_message_transmit_service STATIC
    src/brpc_user_profile_reader.cpp
    src/message_transmit_service_impl.cpp
    src/odb_chat_session_member_repository.cpp
)

add_library(im::message_transmit_service ALIAS im_message_transmit_service)

target_include_directories(im_message_transmit_service
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(im_message_transmit_service
    PUBLIC
        im::common_id
        im::channel
        im::odb
        im::rabbitmq_api
        im::rpc_transmite_proto
        im::rpc_user_proto
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(
    im_message_transmit_service PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET im_rabbitmq AND TARGET im_etcd AND TARGET im_service)
    add_executable(im_message_transmit_service_server src/main.cpp)
    target_link_libraries(im_message_transmit_service_server
        PRIVATE
            im::message_transmit_service
            im::rabbitmq
            im::service
            im::etcd
            im::channel
            im::odb
            im::logging
            brpc::brpc)
    target_compile_options(
        im_message_transmit_service_server PRIVATE -Wall -Wextra -Wpedantic)
else()
    message(STATUS
        "Skipping im_message_transmit_service_server because RabbitMQ or Etcd service targets are unavailable")
endif()
