#pragma once

#include "im/user/user_repository.h"

#include <mutex>
#include <string>
#include <unordered_set>

namespace im::user {

class InMemoryUserRepository final : public UserRepository {
public:
    InsertNicknameResult InsertNickname(const std::string& nickname) override;

private:
    std::mutex _mutex;
    std::unordered_set<std::string> _nicknames;
};

} // namespace im::user
