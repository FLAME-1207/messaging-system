#include "im/gateway/gateway_session.h"

#include "im/redis/online_status_store.h"
#include "im/redis/session_store.h"

#include <utility>

namespace im::gateway {

RedisGatewaySession::RedisGatewaySession(
    std::shared_ptr<im::redis::SessionStore> sessions,
    std::shared_ptr<im::redis::OnlineStatusStore> statuses)
    : _sessions(std::move(sessions)),
      _statuses(std::move(statuses)) {
} // RedisGatewaySession：组合 Redis 会话与在线状态数据层供网关鉴权和注销

GatewaySessionResult RedisGatewaySession::Lookup(const std::string& session_id) {
    if (_sessions == nullptr) {
        return {GatewaySessionStatus::storage_error, {}};
    }
    const auto result = _sessions->Lookup(session_id);
    if (result.status == im::redis::SessionLookupStatus::found) {
        return {GatewaySessionStatus::found, result.user_id};
    }
    if (result.status == im::redis::SessionLookupStatus::not_found) {
        return {GatewaySessionStatus::not_found, {}};
    }
    return {GatewaySessionStatus::storage_error, {}};
} // Lookup：把 Redis 会话查询结果转换成网关命中、缺失和故障三态

bool RedisGatewaySession::Close(
    const std::string& session_id,
    const std::string& user_id) {
    if (_sessions == nullptr || _statuses == nullptr ||
        session_id.empty() || user_id.empty()) {
        return false;
    }
    const bool session_removed = _sessions->Remove(session_id);
    const bool status_removed = _statuses->MarkOffline(user_id);
    return session_removed && status_removed;
} // Close：尽力删除当前连接拥有的 Session 与在线状态并汇总清理结果

} // namespace im::gateway
