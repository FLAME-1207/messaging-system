#pragma once

#include "im/user/user_repository.h"

#include <memory>
#include <string>
#include <vector>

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

    CreateUserResult CreateUserByPhone(
        const std::string& user_id,
        const std::string& phone,
        UserProfileRecord* created_profile) override;

    UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        UserAuthRecord* auth_record) override;

    UserProfileLookupResult FindProfileByPhone(
        const std::string& phone,
        UserProfileRecord* profile) override;

    UserProfileLookupResult FindProfileById(
        const std::string& user_id,
        UserProfileRecord* profile) override;

    UserProfileLookupResult FindProfilesByIds(
        const std::vector<std::string>& user_ids,
        std::vector<UserProfileRecord>* profiles) override;

    UserProfileUpdateResult UpdateNickname(
        const std::string& user_id,
        const std::string& nickname,
        UserProfileRecord* updated_profile) override;

    UserProfileUpdateResult UpdateDescription(
        const std::string& user_id,
        const std::string& description,
        UserProfileRecord* updated_profile) override;

    UserProfileUpdateResult UpdateAvatarId(
        const std::string& user_id,
        const std::string& avatar_id,
        UserProfileRecord* updated_profile) override;

    UserProfileUpdateResult UpdatePhone(
        const std::string& user_id,
        const std::string& phone,
        UserProfileRecord* updated_profile) override;

private:
    std::shared_ptr<UserTable> _user_table;
};

} // namespace im::user
