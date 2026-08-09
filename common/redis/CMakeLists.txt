add_library(im_redis STATIC
    src/redis_client_factory.cpp
    src/session_store.cpp
    src/online_status_store.cpp
    src/verification_code_store.cpp
)

add_library(im::redis ALIAS im_redis)

target_include_directories(im_redis
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_redis
    PUBLIC
        im_redis_plus_plus_dependency
        Threads::Threads
    PRIVATE
        im::logging
)

if(MSVC)
    target_compile_options(im_redis PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_redis PRIVATE -Wall -Wextra -Wpedantic)
endif()
