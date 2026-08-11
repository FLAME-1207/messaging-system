#pragma once

#include <string>

namespace im::user {

enum class CreateLoginResult {
    created,
    already_online,
    storage_error,
};

class UserLoginState {
public:
    virtual ~UserLoginState() = default; // ~UserLoginState：允许通过登录状态接口安全销毁具体实现

    virtual CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) = 0;
};

} // namespace im::user
