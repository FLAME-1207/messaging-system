#include "im/redis/online_status_store.h"

#include "im/logging/logger.h"

#include <sw/redis++/redis++.h>

#include <chrono>
#include <utility>

namespace im::redis {

OnlineStatusStore::OnlineStatusStore(std::shared_ptr<::sw::redis::Redis> client)
    : _client(std::move(client)) {
} // OnlineStatusStore：保存可共享的 Redis 客户端供在线状态操作复用

bool OnlineStatusStore::MarkOnline(const std::string& user_id) {
    if (_client == nullptr || user_id.empty()) {
        return false;
    }
    try {
        return _client->set(user_id, "");
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 标记用户在线失败: {}", exception.what());
        return false;
    }
} // MarkOnline：用空字符串值写入无过期的课程在线标记

OnlineClaimResult OnlineStatusStore::TryMarkOnline(const std::string& user_id) {
    if (_client == nullptr || user_id.empty()) {
        return OnlineClaimResult::storage_error;
    }
    try {
        const bool claimed = _client->set(
            user_id,
            "",
            std::chrono::milliseconds{0},
            ::sw::redis::UpdateType::NOT_EXIST);
        return claimed
            ? OnlineClaimResult::claimed
            : OnlineClaimResult::already_online;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 原子抢占用户在线状态失败: {}", exception.what());
        return OnlineClaimResult::storage_error;
    }
} // TryMarkOnline：用 SET NX 原子区分首次上线、已在线与 Redis 故障

std::optional<bool> OnlineStatusStore::IsOnline(const std::string& user_id) {
    if (_client == nullptr || user_id.empty()) {
        return std::nullopt;
    }
    try {
        return _client->exists(user_id) != 0;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 查询用户在线状态失败: {}", exception.what());
        return std::nullopt;
    }
} // IsOnline：区分用户在线、确定离线与 Redis 故障三种状态

bool OnlineStatusStore::MarkOffline(const std::string& user_id) {
    if (_client == nullptr || user_id.empty()) {
        return false;
    }
    try {
        _client->del(user_id);
        return true;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 标记用户离线失败: {}", exception.what());
        return false;
    }
} // MarkOffline：幂等删除指定用户的在线标记并隔离 Redis 异常

} // namespace im::redis
