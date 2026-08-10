#pragma once

#include <cstddef>
#include <string>

#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace im::user {

// User：用户持久化实体，映射 user 表
#pragma db object table("user")
class User {
public:
    User() = default;

    // User：用户名注册方式构造（用户 ID + 昵称 + 密码）
    User(std::string user_id, std::string nickname, std::string password)
        : _user_id(std::move(user_id)),
          _nickname(std::move(nickname)),
          _password(std::move(password)) {}

    // User：手机号注册方式构造（用户 ID + 手机号，昵称初始为用户 ID）
    User(std::string user_id, std::string phone)
        : _user_id(std::move(user_id)),
          _nickname(_user_id),
          _phone(std::move(phone)) {}

    void user_id(const std::string& val) { _user_id = val; }
    std::string user_id() const { return _user_id; }

    void nickname(const std::string& val) { _nickname = val; }
    std::string nickname() const {
        if (_nickname) return *_nickname;
        return std::string();
    }

    void description(const std::string& val) { _description = val; }
    std::string description() const {
        if (!_description) return std::string();
        return *_description;
    }

    void password(const std::string& val) { _password = val; }
    std::string password() const {
        if (!_password) return std::string();
        return *_password;
    }

    void phone(const std::string& val) { _phone = val; }
    std::string phone() const {
        if (!_phone) return std::string();
        return *_phone;
    }

    void avatar_id(const std::string& val) { _avatar_id = val; }
    std::string avatar_id() const {
        if (!_avatar_id) return std::string();
        return *_avatar_id;
    }

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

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
