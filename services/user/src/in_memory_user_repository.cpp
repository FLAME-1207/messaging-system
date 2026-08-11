#include "im/user/in_memory_user_repository.h"

#include <mutex>
#include <utility>

namespace im::user {

NicknameLookupResult InMemoryUserRepository::CheckNickname(const std::string& nickname) {
    std::lock_guard<std::mutex> lock(_mutex);
    return _users.find(nickname) == _users.end()
        ? NicknameLookupResult::available
        : NicknameLookupResult::already_exists;
} // CheckNickname：线程安全地预查询昵称是否已在内存仓储中登记

CreateUserResult InMemoryUserRepository::CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) {
    std::lock_guard<std::mutex> lock(_mutex);
    const auto [iterator, inserted] = _users.emplace(
        nickname, UserAuthRecord{user_id, password_value});
    static_cast<void>(iterator);
    return inserted
        ? CreateUserResult::created
        : CreateUserResult::already_exists;
} // CreateUser：线程安全地登记用户认证信息并用映射唯一性模拟数据库约束

UserAuthLookupResult InMemoryUserRepository::FindAuthByNickname(
    const std::string& nickname,
    UserAuthRecord* auth_record) {
    if (auth_record == nullptr) {
        return UserAuthLookupResult::storage_error;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    const auto iterator = _users.find(nickname);
    if (iterator == _users.end()) {
        return UserAuthLookupResult::not_found;
    }
    *auth_record = iterator->second;
    return UserAuthLookupResult::found;
} // FindAuthByNickname：线程安全地按昵称返回内存用户的 ID 与密码表示

} // namespace im::user
