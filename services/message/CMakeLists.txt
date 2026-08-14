if(NOT TARGET im_odb OR NOT TARGET im_es)
    message(FATAL_ERROR "The message storage service requires ODB/MySQL and Elasticsearch targets")
endif()

add_library(im_message_storage_service STATIC
    src/brpc_message_file_storage.cpp
    src/brpc_message_user_reader.cpp
    src/elasticsearch_message_text_index.cpp
    src/message_persistence_handler.cpp
    src/message_storage_service_impl.cpp
    src/odb_message_repository.cpp
)

add_library(im::message_storage_service ALIAS im_message_storage_service)

target_include_directories(im_message_storage_service
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(im_message_storage_service
    PUBLIC
        im::channel
        im::es
        im::odb
        im::rabbitmq_api
        im::rpc_file_proto
        im::rpc_message_proto
        im::rpc_user_proto
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(
    im_message_storage_service PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET im_rabbitmq AND TARGET im_etcd AND TARGET im_service)
    add_executable(im_message_storage_service_server src/main.cpp)
    target_link_libraries(im_message_storage_service_server
        PRIVATE
            im::message_storage_service
            im::rabbitmq
            im::service
            im::etcd
            im::channel
            im::es
            im::odb
            im::logging
            brpc::brpc)
    target_compile_options(
        im_message_storage_service_server PRIVATE -Wall -Wextra -Wpedantic)
else()
    message(STATUS
        "Skipping im_message_storage_service_server because RabbitMQ or Etcd service targets are unavailable")
endif()
