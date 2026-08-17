set(odb_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(odb_source "${CMAKE_CURRENT_SOURCE_DIR}/include/im/user/user.hxx")
set(odb_header "${odb_generated_dir}/user-odb.hxx")
set(odb_cxx "${odb_generated_dir}/user-odb.cxx")
set(message_odb_source "${CMAKE_CURRENT_SOURCE_DIR}/include/im/message/message.hxx")
set(message_odb_header "${odb_generated_dir}/message-odb.hxx")
set(message_odb_cxx "${odb_generated_dir}/message-odb.cxx")
set(friend_odb_source "${CMAKE_CURRENT_SOURCE_DIR}/include/im/friend/friend.hxx")
set(friend_odb_header "${odb_generated_dir}/friend-odb.hxx")
set(friend_odb_cxx "${odb_generated_dir}/friend-odb.cxx")

# 用 ODB 编译器生成用户与会话成员映射，schema 以嵌入式方式随生成代码注册
add_custom_command(
    OUTPUT "${odb_header}" "${odb_cxx}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${odb_generated_dir}"
    COMMAND "${IM_ODB_COMPILER}" -d mysql --std c++11 --generate-query
            --generate-schema --schema-format embedded
            --output-dir "${odb_generated_dir}" "${odb_source}"
    DEPENDS "${odb_source}"
    COMMENT "生成用户与会话成员 ODB 映射代码"
    VERBATIM
)

# 用独立输入生成好友关系、申请与会话映射，成员实体继续复用用户 ODB 输入
add_custom_command(
    OUTPUT "${friend_odb_header}" "${friend_odb_cxx}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${odb_generated_dir}"
    COMMAND "${IM_ODB_COMPILER}" -d mysql --std c++11 --generate-query
            --generate-schema --schema-format embedded
            --output-dir "${odb_generated_dir}" "${friend_odb_source}"
    DEPENDS "${friend_odb_source}"
    COMMENT "生成好友关系、申请与会话 ODB 映射代码"
    VERBATIM
)

# 用独立输入生成消息表映射，避免把消息实体耦合进用户头文件
add_custom_command(
    OUTPUT "${message_odb_header}" "${message_odb_cxx}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${odb_generated_dir}"
    COMMAND "${IM_ODB_COMPILER}" -d mysql --std c++11 --generate-query
            --generate-schema --schema-format embedded
            --output-dir "${odb_generated_dir}" "${message_odb_source}"
    DEPENDS "${message_odb_source}"
    COMMENT "生成消息 ODB 映射代码"
    VERBATIM
)

add_library(im_odb STATIC
    src/chat_session_member_table.cpp
    src/database_factory.cpp
    src/friend_table.cpp
    src/message_table.cpp
    src/user_table.cpp
    "${odb_cxx}"
    "${friend_odb_cxx}"
    "${message_odb_cxx}"
)

add_library(im::odb ALIAS im_odb)

target_include_directories(im_odb
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/im/chat"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/im/friend"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/im/message"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/im/user"
        "${odb_generated_dir}"
)

target_link_libraries(im_odb
    PUBLIC
        im::logging
    PRIVATE
        "${IM_ODB_LIBRARY}"
        "${IM_ODB_MYSQL_LIBRARY}"
        "${IM_MYSQLCLIENT_LIBRARY}"
)

target_compile_options(im_odb PRIVATE -Wall -Wextra)
