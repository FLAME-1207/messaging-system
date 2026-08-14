add_library(im_es STATIC
    src/es_client_factory.cpp
    src/message_index.cpp
    src/user_index.cpp
)

add_library(im::es ALIAS im_es)

target_include_directories(im_es
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_es
    PUBLIC
        im::odb
        elasticlient::elasticlient
    PRIVATE
        im::logging
        Threads::Threads
        ${IM_CPR_LINK_TARGET}
        ${IM_JSONCPP_LINK_TARGET}
)

target_compile_options(im_es PRIVATE -Wall -Wextra -Wpedantic)
