if(NOT TARGET im_odb OR NOT TARGET im_es)
    message(FATAL_ERROR "The friend service requires ODB/MySQL and Elasticsearch targets")
endif()

add_library(im_friend_service STATIC
    src/brpc_friend_user_reader.cpp
    src/brpc_recent_message_reader.cpp
    src/elasticsearch_friend_user_search.cpp
    src/friend_service_impl.cpp
    src/odb_friend_repository.cpp
)

add_library(im::friend_service ALIAS im_friend_service)

target_include_directories(im_friend_service
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(im_friend_service
    PUBLIC
        im::common_id
        im::channel
        im::es
        im::odb
        im::rpc_friend_proto
        im::rpc_message_proto
        im::rpc_user_proto
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(im_friend_service PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET im_etcd AND TARGET im_service)
    add_executable(im_friend_service_server src/main.cpp)
    target_link_libraries(im_friend_service_server
        PRIVATE
            im::friend_service
            im::service
            im::etcd
            im::channel
            im::es
            im::odb
            im::logging
            brpc::brpc)
    target_compile_options(
        im_friend_service_server PRIVATE -Wall -Wextra -Wpedantic)
endif()
