add_library(im_rabbitmq_api INTERFACE)
add_library(im::rabbitmq_api ALIAS im_rabbitmq_api)
target_include_directories(im_rabbitmq_api
    INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(IM_ENABLE_RABBITMQ)
    add_library(im_rabbitmq STATIC
        src/amqp_message_consumer.cpp
        src/amqp_message_publisher.cpp
    )

    add_library(im::rabbitmq ALIAS im_rabbitmq)

    target_include_directories(im_rabbitmq
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${IM_AMQP_CPP_INCLUDE_DIR}"
    )

    target_link_libraries(im_rabbitmq
        PUBLIC
            im::rabbitmq_api
        PRIVATE
            im::logging
            "${IM_AMQP_CPP_LIBRARY}"
            "${IM_LIBEV_LIBRARY}"
            OpenSSL::SSL
            OpenSSL::Crypto
            Threads::Threads
    )

    target_compile_options(im_rabbitmq PRIVATE -Wall -Wextra -Wpedantic)
endif()
