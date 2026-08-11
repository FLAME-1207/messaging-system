#pragma once

#include <string>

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

class UserRepository {
public:
    virtual ~UserRepository() = default; // ~UserRepository：允许通过仓储接口安全销毁具体实现

    virtual NicknameLookupResult CheckNickname(const std::string& nickname) = 0;

    virtual CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) = 0;

    virtual UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        UserAuthRecord* auth_record) = 0;
};

} // namespace im::user
