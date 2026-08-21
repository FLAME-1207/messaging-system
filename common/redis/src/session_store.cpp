#include "im/redis/session_store.h"

#include "im/logging/logger.h"

#include <sw/redis++/redis++.h>

#include <utility>

namespace im::redis {

SessionStore::SessionStore(std::shared_ptr<::sw::redis::Redis> client)
    : _client(std::move(client)) {
} // SessionStore：保存可共享的 Redis 客户端供会话操作复用

bool SessionStore::Save(
    const std::string& session_id,
    const std::string& user_id) {
    if (_client == nullptr || session_id.empty() || user_id.empty()) {
        return false;
    }
    try {
        return _client->set(session_id, user_id);
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 保存登录会话失败: {}", exception.what());
        return false;
    }
} // Save：保存会话 ID 到用户 ID 的无过期映射并隔离 Redis 异常

std::optional<std::string> SessionStore::FindUserId(
    const std::string& session_id) {
    const auto result = Lookup(session_id);
    if (result.status != SessionLookupStatus::found) {
        return std::nullopt;
    }
    return result.user_id;
} // FindUserId：兼容旧调用方并把会话缺失或存储故障折叠为空结果

SessionLookupResult SessionStore::Lookup(const std::string& session_id) {
    if (_client == nullptr || session_id.empty()) {
        return {SessionLookupStatus::storage_error, {}};
    }
    try {
        const auto user_id = _client->get(session_id);
        if (!user_id) {
            return {SessionLookupStatus::not_found, {}};
        }
        return {SessionLookupStatus::found, *user_id};
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 查询登录会话失败: {}", exception.what());
        return {SessionLookupStatus::storage_error, {}};
    }
} // Lookup：按会话 ID 明确区分命中、缺失与 Redis 存储故障

bool SessionStore::Remove(const std::string& session_id) {
    if (_client == nullptr || session_id.empty()) {
        return false;
    }
    try {
        _client->del(session_id);
        return true;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 删除登录会话失败: {}", exception.what());
        return false;
    }
} // Remove：幂等删除指定登录会话并隔离 Redis 异常

} // namespace im::redis
