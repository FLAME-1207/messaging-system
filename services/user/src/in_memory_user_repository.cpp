#include "im/user/in_memory_user_repository.h"

#include <mutex>
#include <utility>

namespace im::user {

InsertNicknameResult InMemoryUserRepository::InsertNickname(const std::string& nickname) {
    std::lock_guard<std::mutex> lock(_mutex);
    const auto [iterator, inserted] = _nicknames.insert(nickname);
    static_cast<void>(iterator);
    return inserted
        ? InsertNicknameResult::inserted
        : InsertNicknameResult::already_exists;
} // InsertNickname：线程安全地登记昵称并报告该昵称是否已经存在

} // namespace im::user
