add_executable(im_unit_tests
    gtest_smoke_test.cpp
    logging_test.cpp
    uuid_test.cpp
)

target_link_libraries(im_unit_tests
    PRIVATE
        im::common_id
        im::logging
        GTest::gtest_main
)

if(MSVC)
    target_compile_options(im_unit_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GoogleTest)
gtest_discover_tests(im_unit_tests DISCOVERY_MODE PRE_TEST)

if(TARGET im_base_proto AND TARGET im_rpc_echo_proto AND TARGET im_rpc_user_proto
   AND TARGET im_rpc_file_proto AND TARGET im_rpc_speech_proto
   AND TARGET im_rpc_transmite_proto AND TARGET im_rpc_message_proto
   AND TARGET im_rpc_friend_proto AND TARGET im_rpc_notify_proto
   AND TARGET im_gateway_proto)
    add_executable(im_proto_tests
        base_proto_test.cpp
        file_proto_contract_test.cpp
        friend_proto_contract_test.cpp
        gateway_proto_contract_test.cpp
        message_proto_contract_test.cpp
        notify_proto_contract_test.cpp
        protobuf_echo_test.cpp
        speech_proto_contract_test.cpp
        transmite_proto_contract_test.cpp
        user_proto_contract_test.cpp
    )

    target_link_libraries(im_proto_tests
        PRIVATE
            im::base_proto
            im::rpc_echo_proto
            im::rpc_file_proto
            im::rpc_friend_proto
            im::gateway_proto
            im::rpc_message_proto
            im::rpc_notify_proto
            im::rpc_speech_proto
            im::rpc_transmite_proto
            im::rpc_user_proto
            GTest::gtest_main
    )

    if(MSVC)
        target_compile_options(im_proto_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(im_proto_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    gtest_discover_tests(im_proto_tests DISCOVERY_MODE PRE_TEST)
endif()

if(TARGET im_gateway_transport)
    add_executable(im_gateway_tests
        gateway_service_test.cpp
    )

    target_link_libraries(im_gateway_tests
        PRIVATE
            im::gateway_transport
            im::gateway_core
            im::gateway_proto
            im::rpc_file_proto
            im::rpc_friend_proto
            im::rpc_message_proto
            im::rpc_notify_proto
            im::rpc_speech_proto
            im::rpc_transmite_proto
            im::rpc_user_proto
            im::gateway_httplib
            im::gateway_websocketpp
            Boost::system
            Threads::Threads
            GTest::gtest_main
    )

    target_compile_options(
        im_gateway_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_gateway_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "gateway;http;websocket;brpc;rpc")
endif()

if(IM_ENABLE_BRPC)
    add_executable(im_rpc_config_tests
        rpc_server_config_test.cpp
    )

    target_link_libraries(im_rpc_config_tests
        PRIVATE
            im::rpc_config
            GTest::gtest_main
    )

    target_compile_options(im_rpc_config_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_rpc_config_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "config;gflags;rpc"
    )

    add_executable(im_brpc_tests
        brpc_echo_integration_test.cpp
    )

    target_link_libraries(im_brpc_tests
        PRIVATE
            im::rpc_echo_proto
            brpc::brpc
            GTest::gtest_main
    )

    target_compile_options(im_brpc_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_brpc_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc"
    )

    add_executable(im_user_registration_rpc_tests
        password_hasher_test.cpp
        user_phone_rpc_test.cpp
        user_registration_rpc_test.cpp
        user_registration_mysql_test.cpp
    )

    target_link_libraries(im_user_registration_rpc_tests
        PRIVATE
            im::user_service
            brpc::brpc
            GTest::gtest_main
    )

    target_compile_options(im_user_registration_rpc_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_user_registration_rpc_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc;user"
    )

    add_executable(im_channel_tests
        channel_manager_test.cpp
    )

    target_link_libraries(im_channel_tests
        PRIVATE
            im::channel
            im::rpc_echo_proto
            brpc::brpc
            GTest::gtest
    )

    target_compile_options(im_channel_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_channel_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc;channel"
    )
endif()

if(IM_ENABLE_ETCD)
    add_executable(im_etcd_tests
        etcd_registry_discovery_test.cpp
    )

    target_link_libraries(im_etcd_tests
        PRIVATE
            im::etcd
            GTest::gtest_main
    )

    target_compile_options(im_etcd_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_etcd_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "etcd"
    )
endif()

if(IM_ENABLE_BRPC AND IM_ENABLE_ETCD)
    add_executable(im_service_tests
        service_skeleton_test.cpp
    )

    target_link_libraries(im_service_tests
        PRIVATE
            im::service
            im::rpc_echo_proto
            GTest::gtest
    )

    target_compile_options(im_service_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_service_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc;etcd;service"
    )

    add_executable(im_speech_tests
        speech_service_test.cpp
    )

    target_link_libraries(im_speech_tests
        PRIVATE
            im::speech
            im::speech_service
            im::service
            im::rpc_speech_proto
            GTest::gtest
    )

    target_compile_options(im_speech_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_speech_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc;etcd;speech"
    )

    add_executable(im_file_tests
        file_service_test.cpp
    )

    target_link_libraries(im_file_tests
        PRIVATE
            im::storage
            im::file_service
            im::service
            im::rpc_file_proto
            im::common_id
            GTest::gtest
    )

    target_compile_options(im_file_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_file_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "brpc;rpc;etcd;file"
    )

    if(TARGET im_user_avatar_file)
        add_executable(im_user_avatar_file_tests
            user_avatar_file_integration_test.cpp
        )

        target_link_libraries(im_user_avatar_file_tests
            PRIVATE
                im::user_avatar_file
                im::file_service
                im::storage
                im::service
                im::etcd
                im::rpc_file_proto
                im::logging
                GTest::gtest
        )

        target_compile_options(
            im_user_avatar_file_tests PRIVATE -Wall -Wextra -Wpedantic)

        gtest_discover_tests(im_user_avatar_file_tests
            DISCOVERY_MODE PRE_TEST
            PROPERTIES LABELS "brpc;rpc;etcd;file;user;avatar"
        )
    endif()

    if(TARGET im_message_transmit_service)
        add_executable(im_message_transmit_rpc_tests
            message_transmit_rpc_test.cpp
        )

        target_link_libraries(im_message_transmit_rpc_tests
            PRIVATE
                im::message_transmit_service
                brpc::brpc
                GTest::gtest_main
        )

        target_compile_options(
            im_message_transmit_rpc_tests PRIVATE -Wall -Wextra -Wpedantic)

        gtest_discover_tests(im_message_transmit_rpc_tests
            DISCOVERY_MODE PRE_TEST
            PROPERTIES LABELS "brpc;rpc;transmit"
        )
    endif()

    if(TARGET im_message_storage_service)
        add_executable(im_message_storage_tests
            message_storage_service_test.cpp
        )

        target_link_libraries(im_message_storage_tests
            PRIVATE
                im::message_storage_service
                im::file_service
                im::storage
                brpc::brpc
                GTest::gtest_main
        )

        target_compile_options(
            im_message_storage_tests PRIVATE -Wall -Wextra -Wpedantic)

        gtest_discover_tests(im_message_storage_tests
            DISCOVERY_MODE PRE_TEST
            PROPERTIES LABELS "brpc;rpc;message;file;user")
    endif()

    if(TARGET im_friend_service)
        add_executable(im_friend_service_tests
            friend_service_test.cpp
        )

        target_link_libraries(im_friend_service_tests
            PRIVATE
                im::friend_service
                brpc::brpc
                GTest::gtest_main
        )

        target_compile_options(
            im_friend_service_tests PRIVATE -Wall -Wextra -Wpedantic)

        gtest_discover_tests(im_friend_service_tests
            DISCOVERY_MODE PRE_TEST
            PROPERTIES LABELS "brpc;rpc;friend;user;message")
    endif()
endif()

if(IM_ODB_AVAILABLE)
    add_executable(im_odb_tests
        odb_friend_test.cpp
        odb_message_test.cpp
        odb_user_test.cpp
    )

    target_link_libraries(im_odb_tests
        PRIVATE
            im::odb
            im::logging
            GTest::gtest
    )

    target_compile_options(im_odb_tests PRIVATE -Wall -Wextra)

    gtest_discover_tests(im_odb_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "odb;mysql"
    )
endif()

if(TARGET im_rabbitmq)
    add_executable(im_rabbitmq_tests
        rabbitmq_message_consumer_test.cpp
        rabbitmq_message_publisher_test.cpp
    )

    target_include_directories(im_rabbitmq_tests
        PRIVATE "${IM_AMQP_CPP_INCLUDE_DIR}")

    target_link_libraries(im_rabbitmq_tests
        PRIVATE
            im::rabbitmq
            im::base_proto
            "${IM_AMQP_CPP_LIBRARY}"
            "${IM_LIBEV_LIBRARY}"
            OpenSSL::SSL
            OpenSSL::Crypto
            Threads::Threads
            GTest::gtest_main
    )

    target_compile_options(
        im_rabbitmq_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_rabbitmq_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "rabbitmq"
    )
endif()

if(TARGET im_es)
    add_executable(im_es_tests
        es_message_index_test.cpp
        es_user_index_test.cpp
    )

    target_link_libraries(im_es_tests
        PRIVATE
            im::es
            im::logging
            Threads::Threads
            ${IM_CPR_LINK_TARGET}
            ${IM_JSONCPP_LINK_TARGET}
            GTest::gtest
    )

    target_compile_options(im_es_tests PRIVATE -Wall -Wextra -Wpedantic)

    gtest_discover_tests(im_es_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "es;elasticsearch"
    )
endif()

if(TARGET im_redis)
    add_executable(im_redis_tests
        redis_user_state_test.cpp
    )

    target_link_libraries(im_redis_tests
        PRIVATE
            im::redis
            im::logging
            Threads::Threads
            GTest::gtest
    )

    if(TARGET im_user_login_redis)
        target_link_libraries(im_redis_tests PRIVATE im::user_login_redis)
        target_compile_definitions(
            im_redis_tests PRIVATE IM_USER_LOGIN_REDIS_AVAILABLE=1)
    endif()

    if(MSVC)
        target_compile_options(im_redis_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(im_redis_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    gtest_discover_tests(im_redis_tests
        DISCOVERY_MODE PRE_TEST
        PROPERTIES LABELS "redis"
    )
endif()
