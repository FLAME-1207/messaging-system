#include "im/user/in_memory_user_repository.h"

#include <mutex>
#include <utility>

namespace im::user {

NicknameLookupResult InMemoryUserRepository::CheckNickname(const std::string& nickname) {
    std::lock_guard<std::mutex> lock(_mutex);
    return _nicknames.find(nickname) == _nicknames.end()
        ? NicknameLookupResult::available
        : NicknameLookupResult::already_exists;
} // CheckNickname：线程安全地预查询昵称是否已在内存仓储中登记

CreateUserResult InMemoryUserRepository::CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) {
    static_cast<void>(user_id);
    static_cast<void>(password_value);

    std::lock_guard<std::mutex> lock(_mutex);
    const auto [iterator, inserted] = _nicknames.insert(nickname);
    static_cast<void>(iterator);
    return inserted
        ? CreateUserResult::created
        : CreateUserResult::already_exists;
} // CreateUser：线程安全地登记用户昵称并用集合唯一性模拟数据库约束

} // namespace im::user
