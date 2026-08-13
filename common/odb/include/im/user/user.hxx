#pragma once

#include <cstddef>
#include <string>
#include <utility>

#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace im::user {

// User：用户持久化实体，映射 user 表
#pragma db object table("user") optimistic
class User {
public:
    User() = default; // User：为 ODB 加载用户实体提供默认构造

    // User：用户名注册方式构造（用户 ID + 昵称 + 密码）
    User(std::string user_id, std::string nickname, std::string password)
        : _user_id(std::move(user_id)),
          _nickname(std::move(nickname)),
          _password(std::move(password)) {
    } // User：使用用户 ID、昵称和密码表示构造用户名注册实体

    // User：手机号注册方式构造（用户 ID + 手机号，昵称初始为用户 ID）
    User(std::string user_id, std::string phone)
        : _user_id(std::move(user_id)),
          _nickname(_user_id),
          _phone(std::move(phone)) {
    } // User：使用用户 ID 和手机号构造手机号注册实体

    void user_id(const std::string& val) {
        _user_id = val;
    } // user_id：修改用户实体的业务用户 ID

    std::string user_id() const {
        return _user_id;
    } // user_id：返回用户实体的业务用户 ID

    void nickname(const std::string& val) {
        _nickname = val;
    } // nickname：修改用户实体的昵称

    std::string nickname() const {
        if (_nickname) return *_nickname;
        return std::string();
    } // nickname：返回用户昵称并把数据库空值转换为空字符串

    void description(const std::string& val) {
        _description = val;
    } // description：修改用户实体的个性签名

    std::string description() const {
        if (!_description) return std::string();
        return *_description;
    } // description：返回用户签名并把数据库空值转换为空字符串

    void password(const std::string& val) {
        _password = val;
    } // password：修改用户实体的密码表示

    std::string password() const {
        if (!_password) return std::string();
        return *_password;
    } // password：返回密码表示并把数据库空值转换为空字符串

    void phone(const std::string& val) {
        _phone = val;
    } // phone：修改用户实体的手机号

    std::string phone() const {
        if (!_phone) return std::string();
        return *_phone;
    } // phone：返回手机号并把数据库空值转换为空字符串

    void avatar_id(const std::string& val) {
        _avatar_id = val;
    } // avatar_id：修改用户实体的头像文件 ID

    std::string avatar_id() const {
        if (!_avatar_id) return std::string();
        return *_avatar_id;
    } // avatar_id：返回头像文件 ID 并把数据库空值转换为空字符串

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

    #pragma db version
    unsigned long _version = 0;

    #pragma db type("varchar(64)") index unique
    std::string _user_id;

    #pragma db type("varchar(64)") index unique
    ::odb::nullable<std::string> _nickname; // 昵称 - 不一定存在

    #pragma db type("varchar(64)")
    ::odb::nullable<std::string> _description; // 签名 - 不一定存在

    #pragma db type("varchar(255)")
    ::odb::nullable<std::string> _password; // 带算法参数和随机盐的密码表示 - 不一定存在

    #pragma db type("varchar(64)") index unique
    ::odb::nullable<std::string> _phone; // 手机号 - 不一定存在

    #pragma db type("varchar(64)")
    ::odb::nullable<std::string> _avatar_id; // 头像文件 ID - 不一定存在
};

} // namespace im::user

namespace im::chat {

// ChatSessionMember：聊天会话与用户的成员关系持久化实体
#pragma db object table("chat_session_member")
class ChatSessionMember {
public:
    ChatSessionMember() = default; // ChatSessionMember：为 ODB 加载会话成员实体提供默认构造

    ChatSessionMember(std::string chat_session_id, std::string user_id)
        : _chat_session_id(std::move(chat_session_id)),
          _user_id(std::move(user_id)) {
    } // ChatSessionMember：使用会话 ID 与用户 ID 构造成员关系实体

    std::string chat_session_id() const {
        return _chat_session_id;
    } // chat_session_id：返回成员关系所属的聊天会话 ID

    std::string user_id() const {
        return _user_id;
    } // user_id：返回成员关系中的用户 ID

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

    #pragma db type("varchar(64)") index
    std::string _chat_session_id;

    #pragma db type("varchar(64)")
    std::string _user_id;
};

} // namespace im::chat
