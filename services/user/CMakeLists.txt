if(NOT TARGET im_odb)
    message(FATAL_ERROR "The real user registration service requires the ODB/MySQL target")
endif()

add_library(im_user_service STATIC
    src/development_phone_code.cpp
    src/in_memory_user_repository.cpp
    src/mock_sms_sender.cpp
    src/odb_user_repository.cpp
    src/password_hasher.cpp
    src/user_service_impl.cpp
)

add_library(im::user_service ALIAS im_user_service)

target_include_directories(im_user_service
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_user_service
    PUBLIC
        im::common_id
        im::rpc_user_proto
        OpenSSL::Crypto
        im::odb
    PRIVATE
        im::logging
        brpc::brpc
)

target_compile_options(im_user_service PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET im_etcd AND TARGET im_channel AND TARGET im_rpc_file_proto)
    add_library(im_user_avatar_file STATIC
        src/brpc_user_avatar_storage.cpp
    )

    add_library(im::user_avatar_file ALIAS im_user_avatar_file)

    target_include_directories(im_user_avatar_file
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )

    target_link_libraries(im_user_avatar_file
        PUBLIC
            im::user_service
            im::channel
            im::rpc_file_proto
        PRIVATE
            im::logging
            brpc::brpc
    )

    target_compile_options(im_user_avatar_file PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(TARGET im_redis)
    add_library(im_user_login_redis STATIC
        src/redis_phone_verification.cpp
        src/redis_user_login_state.cpp
    )

    add_library(im::user_login_redis ALIAS im_user_login_redis)

    target_include_directories(im_user_login_redis
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )

    target_link_libraries(im_user_login_redis
        PUBLIC
            im::user_service
            im::redis
        PRIVATE
            im::logging
    )

    target_compile_options(im_user_login_redis PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(TARGET im_es AND TARGET im_user_login_redis AND TARGET im_user_avatar_file)
    add_executable(im_user_service_server
        src/main.cpp
    )

    target_link_libraries(im_user_service_server
        PRIVATE
            im::user_service
            im::es
            im::user_login_redis
            im::user_avatar_file
            im::etcd
            im::service
            im::rpc_config
            im::logging
            brpc::brpc
    )

    target_compile_options(im_user_service_server PRIVATE -Wall -Wextra -Wpedantic)
else()
    message(STATUS
        "Skipping im_user_service_server because the formal service requires IM_ENABLE_ETCD=ON, IM_ENABLE_ES=ON and IM_ENABLE_REDIS=ON")
endif()
