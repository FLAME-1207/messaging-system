#include "im/redis/verification_code_store.h"

#include "im/logging/logger.h"

#include <sw/redis++/redis++.h>

#include <utility>

namespace im::redis {

VerificationCodeStore::VerificationCodeStore(
    std::shared_ptr<::sw::redis::Redis> client)
    : _client(std::move(client)) {
} // VerificationCodeStore：保存可共享的 Redis 客户端供验证码操作复用

bool VerificationCodeStore::Save(
    const std::string& code_id,
    const std::string& code,
    std::chrono::milliseconds ttl) {
    if (_client == nullptr || code_id.empty() || code.empty() || ttl.count() <= 0) {
        return false;
    }
    try {
        return _client->set(code_id, code, ttl);
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 保存验证码失败: {}", exception.what());
        return false;
    }
} // Save：用原子带 TTL 写入保存验证码并隔离 Redis 异常

std::optional<std::string> VerificationCodeStore::FindCode(
    const std::string& code_id) {
    if (_client == nullptr || code_id.empty()) {
        return std::nullopt;
    }
    try {
        const auto code = _client->get(code_id);
        if (!code) {
            return std::nullopt;
        }
        return *code;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 查询验证码失败: {}", exception.what());
        return std::nullopt;
    }
} // FindCode：按验证码 ID 查询值并把缺失或故障转换为空结果

bool VerificationCodeStore::Remove(const std::string& code_id) {
    if (_client == nullptr || code_id.empty()) {
        return false;
    }
    try {
        _client->del(code_id);
        return true;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 删除验证码失败: {}", exception.what());
        return false;
    }
} // Remove：幂等删除指定验证码并隔离 Redis 异常

} // namespace im::redis
