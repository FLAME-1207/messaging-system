#include "im/user/redis_user_login_state.h"

#include "im/logging/logger.h"
#include "im/redis/online_status_store.h"
#include "im/redis/session_store.h"

#include <stdexcept>
#include <utility>

namespace im::user {

RedisUserLoginState::RedisUserLoginState(
    std::shared_ptr<::im::redis::SessionStore> sessions,
    std::shared_ptr<::im::redis::OnlineStatusStore> statuses)
    : _sessions(std::move(sessions)),
      _statuses(std::move(statuses)) {
    if (_sessions == nullptr || _statuses == nullptr) {
        throw std::invalid_argument("Redis login stores must not be null");
    }
} // RedisUserLoginState：绑定会话与在线状态存储并拒绝不完整依赖

CreateLoginResult RedisUserLoginState::CreateLogin(
    const std::string& user_id,
    const std::string& session_id) {
    const auto claim_result = _statuses->TryMarkOnline(user_id);
    if (claim_result == ::im::redis::OnlineClaimResult::already_online) {
        return CreateLoginResult::already_online;
    }
    if (claim_result == ::im::redis::OnlineClaimResult::storage_error) {
        return CreateLoginResult::storage_error;
    }

    if (_sessions->Save(session_id, user_id)) {
        return CreateLoginResult::created;
    }

    if (!_statuses->MarkOffline(user_id)) {
        IM_LOG_ERROR("登录会话保存失败后回滚用户在线标记也失败，用户 ID={}", user_id);
    }
    return CreateLoginResult::storage_error;
} // CreateLogin：原子抢占在线状态并在会话写入失败时补偿删除状态标记

} // namespace im::user
