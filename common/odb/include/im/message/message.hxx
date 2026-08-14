#pragma once

#include <cstdint>
#include <string>
#include <utility>

#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace im::message_data {

// Message：保存课程消息元数据、文本正文或附件引用的 ODB 持久化实体
#pragma db object table("message")
class Message {
public:
    Message() = default; // Message：为 ODB 加载消息实体提供默认构造

    Message(
        std::string message_id,
        std::string chat_session_id,
        std::string user_id,
        std::uint8_t message_type,
        std::int64_t create_time)
        : _message_id(std::move(message_id)),
          _chat_session_id(std::move(chat_session_id)),
          _user_id(std::move(user_id)),
          _message_type(message_type),
          _create_time(create_time) {
    } // Message：使用消息唯一标识、会话、发送者、类型和时间构造持久化实体

    const std::string& message_id() const {
        return _message_id;
    } // message_id：返回消息唯一标识

    const std::string& chat_session_id() const {
        return _chat_session_id;
    } // chat_session_id：返回消息所属聊天会话标识

    const std::string& user_id() const {
        return _user_id;
    } // user_id：返回消息发送者标识

    std::uint8_t message_type() const {
        return _message_type;
    } // message_type：返回课程消息类型数值

    std::int64_t create_time() const {
        return _create_time;
    } // create_time：返回 Unix 秒级消息时间戳

    void content(const std::string& value) {
        _content = value;
    } // content：设置文字消息正文

    std::string content() const {
        return _content ? *_content : std::string();
    } // content：返回文字正文并把数据库空值转换为空字符串

    void file_id(const std::string& value) {
        _file_id = value;
    } // file_id：设置附件在文件服务中的标识

    std::string file_id() const {
        return _file_id ? *_file_id : std::string();
    } // file_id：返回附件标识并把数据库空值转换为空字符串

    void file_name(const std::string& value) {
        _file_name = value;
    } // file_name：设置文件消息原始名称

    std::string file_name() const {
        return _file_name ? *_file_name : std::string();
    } // file_name：返回文件名并把数据库空值转换为空字符串

    void file_size(std::int64_t value) {
        _file_size = value;
    } // file_size：设置附件字节数并避免课程未初始化变量缺陷

    std::int64_t file_size() const {
        return _file_size ? *_file_size : 0;
    } // file_size：返回附件字节数并把数据库空值转换为零

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id{0};

    #pragma db type("varchar(64)") index unique
    std::string _message_id;

    #pragma db type("varchar(64)") index
    std::string _chat_session_id;

    #pragma db type("varchar(64)")
    std::string _user_id;

    std::uint8_t _message_type{0};

    #pragma db index
    std::int64_t _create_time{0};

    #pragma db type("text")
    ::odb::nullable<std::string> _content;

    #pragma db type("varchar(64)")
    ::odb::nullable<std::string> _file_id;

    #pragma db type("varchar(255)")
    ::odb::nullable<std::string> _file_name;

    ::odb::nullable<std::int64_t> _file_size;

    #pragma db index("message_session_time_id_i") members(_chat_session_id, _create_time, _message_id)
};

} // namespace im::message_data
