#pragma once

#include <string>
#include <vector>

namespace im::user {

enum class NicknameLookupResult {
    available,
    already_exists,
    storage_error,
};

enum class CreateUserResult {
    created,
    already_exists,
    storage_error,
};

struct UserAuthRecord {
    std::string user_id;
    std::string password_value;
};

enum class UserAuthLookupResult {
    found,
    not_found,
    storage_error,
};

struct UserProfileRecord {
    std::string user_id;
    std::string nickname;
    std::string description;
    std::string phone;
    std::string avatar_id;
};

enum class UserProfileLookupResult {
    found,
    not_found,
    storage_error,
};

enum class UserProfileUpdateResult {
    updated,
    not_found,
    already_exists,
    storage_error,
};

class UserRepository {
public:
    virtual ~UserRepository() = default; // ~UserRepository：允许通过仓储接口安全销毁具体实现

    virtual NicknameLookupResult CheckNickname(const std::string& nickname) = 0;

    virtual CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) = 0;

    virtual CreateUserResult CreateUserByPhone(
        const std::string& user_id,
        const std::string& phone,
        UserProfileRecord* created_profile) = 0;

    virtual UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        UserAuthRecord* auth_record) = 0;

    virtual UserProfileLookupResult FindProfileByPhone(
        const std::string& phone,
        UserProfileRecord* profile) = 0;

    virtual UserProfileLookupResult FindProfileById(
        const std::string& user_id,
        UserProfileRecord* profile) = 0;

    virtual UserProfileLookupResult FindProfilesByIds(
        const std::vector<std::string>& user_ids,
        std::vector<UserProfileRecord>* profiles) = 0;

    virtual UserProfileUpdateResult UpdateNickname(
        const std::string& user_id,
        const std::string& nickname,
        UserProfileRecord* updated_profile) = 0;

    virtual UserProfileUpdateResult UpdateDescription(
        const std::string& user_id,
        const std::string& description,
        UserProfileRecord* updated_profile) = 0;

    virtual UserProfileUpdateResult UpdateAvatarId(
        const std::string& user_id,
        const std::string& avatar_id,
        UserProfileRecord* updated_profile) = 0;

    virtual UserProfileUpdateResult UpdatePhone(
        const std::string& user_id,
        const std::string& phone,
        UserProfileRecord* updated_profile) = 0;
};

} // namespace im::user
