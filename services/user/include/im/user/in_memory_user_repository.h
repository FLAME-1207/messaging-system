#pragma once

#include "im/user/user_repository.h"

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace im::user {

class InMemoryUserRepository final : public UserRepository {
public:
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
    struct StoredUser {
        UserProfileRecord profile;
        std::string password_value;
    };

    std::mutex _mutex;
    std::unordered_map<std::string, std::string> _user_ids_by_nickname;
    std::unordered_map<std::string, std::string> _user_ids_by_phone;
    std::unordered_map<std::string, StoredUser> _users_by_id;
};

} // namespace im::user
