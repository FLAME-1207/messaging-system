#include "im/user/odb_user_repository.h"

#include "im/user/user.hxx"
#include "im/user/user_table.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace im::user {

OdbUserRepository::OdbUserRepository(std::shared_ptr<UserTable> user_table)
    : _user_table(std::move(user_table)) {
    if (_user_table == nullptr) {
        throw std::invalid_argument("user table must not be null");
    }
} // OdbUserRepository：绑定用户表并拒绝缺失数据层的无效仓储实例

NicknameLookupResult OdbUserRepository::CheckNickname(const std::string& nickname) {
    std::shared_ptr<User> user;
    switch (_user_table->TrySelectByNickname(nickname, &user)) {
    case UserLookupResult::found:
        return NicknameLookupResult::already_exists;
    case UserLookupResult::not_found:
        return NicknameLookupResult::available;
    case UserLookupResult::storage_error:
        return NicknameLookupResult::storage_error;
    }
    return NicknameLookupResult::storage_error;
} // CheckNickname：通过 ODB 预查询昵称并保留数据库故障语义

CreateUserResult OdbUserRepository::CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) {
    auto user = std::make_shared<User>(user_id, nickname, password_value);
    if (_user_table->Insert(user)) {
        return CreateUserResult::created;
    }

    std::shared_ptr<User> conflicting_user;
    const auto lookup_result =
        _user_table->TrySelectByNickname(nickname, &conflicting_user);
    return lookup_result == UserLookupResult::found
        ? CreateUserResult::already_exists
        : CreateUserResult::storage_error;
} // CreateUser：持久化完整用户并在插入失败后复查昵称以识别唯一约束冲突

UserAuthLookupResult OdbUserRepository::FindAuthByNickname(
    const std::string& nickname,
    UserAuthRecord* auth_record) {
    if (auth_record == nullptr) {
        return UserAuthLookupResult::storage_error;
    }

    std::shared_ptr<User> user;
    switch (_user_table->TrySelectByNickname(nickname, &user)) {
    case UserLookupResult::found:
        if (user == nullptr) {
            return UserAuthLookupResult::storage_error;
        }
        auth_record->user_id = user->user_id();
        auth_record->password_value = user->password();
        return UserAuthLookupResult::found;
    case UserLookupResult::not_found:
        return UserAuthLookupResult::not_found;
    case UserLookupResult::storage_error:
        return UserAuthLookupResult::storage_error;
    }
    return UserAuthLookupResult::storage_error;
} // FindAuthByNickname：通过 ODB 按昵称读取登录校验所需的用户 ID 与密码表示

} // namespace im::user
