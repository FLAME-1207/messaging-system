#pragma once

#include "im/user/user_repository.h"

#include <mutex>
#include <string>
#include <unordered_map>

namespace im::user {

class InMemoryUserRepository final : public UserRepository {
public:
    NicknameLookupResult CheckNickname(const std::string& nickname) override;

    CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) override;

    UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        UserAuthRecord* auth_record) override;

private:
    std::mutex _mutex;
    std::unordered_map<std::string, UserAuthRecord> _users;
};

} // namespace im::user
