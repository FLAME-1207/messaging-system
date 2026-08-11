#pragma once

#include "im/user/user_login_state.h"

#include <memory>

namespace im::redis {
class OnlineStatusStore;
class SessionStore;
} // namespace im::redis

namespace im::user {

class RedisUserLoginState final : public UserLoginState {
public:
    RedisUserLoginState(
        std::shared_ptr<::im::redis::SessionStore> sessions,
        std::shared_ptr<::im::redis::OnlineStatusStore> statuses);

    CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) override;

private:
    std::shared_ptr<::im::redis::SessionStore> _sessions;
    std::shared_ptr<::im::redis::OnlineStatusStore> _statuses;
};

} // namespace im::user
