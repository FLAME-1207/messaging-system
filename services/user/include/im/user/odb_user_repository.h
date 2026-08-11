#pragma once

#include "im/user/user_repository.h"

#include <memory>
#include <string>

namespace im::user {

class UserTable;

class OdbUserRepository final : public UserRepository {
public:
    explicit OdbUserRepository(std::shared_ptr<UserTable> user_table);

    NicknameLookupResult CheckNickname(const std::string& nickname) override;

    CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) override;

    UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        UserAuthRecord* auth_record) override;

private:
    std::shared_ptr<UserTable> _user_table;
};

} // namespace im::user
