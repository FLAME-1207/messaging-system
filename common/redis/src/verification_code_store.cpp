#include "im/redis/verification_code_store.h"

#include "im/logging/logger.h"

#include <sw/redis++/redis++.h>

#include <chrono>
#include <string>
#include <utility>
#include <vector>

namespace im::redis {
namespace {

std::string CredentialKey(const std::string& code_id) {
    return "code:credential:" + code_id;
} // CredentialKey：生成验证码凭证专用 Redis Key 并隔离其他临时状态

std::string CurrentIssueKey(const std::string& phone) {
    return "code:current:" + phone;
} // CurrentIssueKey：生成手机号当前有效签发记录的 Redis Key

std::string CooldownKey(const std::string& phone) {
    return "code:cooldown:" + phone;
} // CooldownKey：生成手机号验证码发送冷却的 Redis Key

constexpr const char* kBeginIssueScript = R"lua(
if redis.call('EXISTS', KEYS[1]) == 1 then
    return 2
end
if redis.call('EXISTS', KEYS[3]) == 1 then
    return 1
end
local previous = redis.call('GET', KEYS[2])
redis.call('HSET', KEYS[1],
    'state', 'pending',
    'phone', ARGV[1],
    'digest', ARGV[2],
    'attempts', '0')
redis.call('PEXPIRE', KEYS[1], ARGV[3])
redis.call('SET', KEYS[2], ARGV[4], 'PX', ARGV[3])
redis.call('SET', KEYS[3], '1', 'PX', ARGV[5])
if previous and previous ~= ARGV[4] then
    redis.call('DEL', 'code:credential:' .. previous)
end
return 0
)lua";

constexpr const char* kActivateScript = R"lua(
if redis.call('GET', KEYS[2]) ~= ARGV[1] then
    return 1
end
if redis.call('EXISTS', KEYS[1]) == 0 then
    return 2
end
if redis.call('HGET', KEYS[1], 'phone') ~= ARGV[2] then
    return 1
end
if redis.call('HGET', KEYS[1], 'state') ~= 'pending' then
    return 1
end
redis.call('HSET', KEYS[1], 'state', 'active')
return 0
)lua";

constexpr const char* kCancelPendingScript = R"lua(
if redis.call('GET', KEYS[2]) ~= ARGV[1] then
    return 1
end
if redis.call('HGET', KEYS[1], 'phone') ~= ARGV[2] then
    return 1
end
if redis.call('HGET', KEYS[1], 'state') ~= 'pending' then
    return 1
end
redis.call('DEL', KEYS[1])
redis.call('DEL', KEYS[2])
return 0
)lua";

constexpr const char* kConsumeScript = R"lua(
if redis.call('GET', KEYS[2]) ~= ARGV[1] then
    return 2
end
if redis.call('EXISTS', KEYS[1]) == 0 then
    return 2
end
if redis.call('HGET', KEYS[1], 'state') ~= 'active' then
    return 2
end
if redis.call('HGET', KEYS[1], 'phone') ~= ARGV[2] then
    return 2
end
local expected = redis.call('HGET', KEYS[1], 'digest')
if not expected or string.len(expected) ~= string.len(ARGV[3]) then
    return 2
end
local different = 0
for index = 1, string.len(expected) do
    if string.byte(expected, index) ~= string.byte(ARGV[3], index) then
        different = 1
    end
end
if different ~= 0 then
    local attempts = redis.call('HINCRBY', KEYS[1], 'attempts', 1)
    if attempts >= tonumber(ARGV[4]) then
        redis.call('DEL', KEYS[1])
        redis.call('DEL', KEYS[2])
    end
    return 1
end
redis.call('DEL', KEYS[1])
redis.call('DEL', KEYS[2])
return 0
)lua";

} // namespace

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
        return _client->set(CredentialKey(code_id), code, ttl);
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
        const auto code = _client->get(CredentialKey(code_id));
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
        _client->del(CredentialKey(code_id));
        return true;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 删除验证码失败: {}", exception.what());
        return false;
    }
} // Remove：幂等删除指定验证码并隔离 Redis 异常

VerificationIssueResult VerificationCodeStore::BeginIssue(
    const std::string& phone,
    const std::string& code_id,
    const std::string& code_digest,
    std::chrono::milliseconds ttl,
    std::chrono::milliseconds cooldown) {
    if (_client == nullptr || phone.empty() || code_id.empty() ||
        code_digest.empty() || ttl.count() <= 0 || cooldown.count() <= 0) {
        return VerificationIssueResult::storage_error;
    }

    const std::vector<std::string> keys{
        CredentialKey(code_id), CurrentIssueKey(phone), CooldownKey(phone)};
    const std::vector<std::string> arguments{
        phone,
        code_digest,
        std::to_string(ttl.count()),
        code_id,
        std::to_string(cooldown.count())};
    try {
        const auto result = _client->eval<long long>(
            kBeginIssueScript,
            keys.begin(),
            keys.end(),
            arguments.begin(),
            arguments.end());
        if (result == 0) {
            return VerificationIssueResult::created;
        }
        if (result == 1) {
            return VerificationIssueResult::cooldown;
        }
        if (result == 2) {
            return VerificationIssueResult::id_collision;
        }
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 原子签发验证码失败: {}", exception.what());
    }
    return VerificationIssueResult::storage_error;
} // BeginIssue：原子建立 pending 凭证、当前签发指针和手机号冷却并使旧凭证失效

VerificationActivationResult VerificationCodeStore::Activate(
    const std::string& phone,
    const std::string& code_id) {
    if (_client == nullptr || phone.empty() || code_id.empty()) {
        return VerificationActivationResult::storage_error;
    }

    const std::vector<std::string> keys{
        CredentialKey(code_id), CurrentIssueKey(phone)};
    const std::vector<std::string> arguments{code_id, phone};
    try {
        const auto result = _client->eval<long long>(
            kActivateScript,
            keys.begin(),
            keys.end(),
            arguments.begin(),
            arguments.end());
        if (result == 0) {
            return VerificationActivationResult::activated;
        }
        if (result == 1) {
            return VerificationActivationResult::superseded;
        }
        if (result == 2) {
            return VerificationActivationResult::missing;
        }
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 激活验证码失败: {}", exception.what());
    }
    return VerificationActivationResult::storage_error;
} // Activate：仅把仍是手机号当前签发的 pending 凭证原子切换为 active

bool VerificationCodeStore::CancelPending(
    const std::string& phone,
    const std::string& code_id) {
    if (_client == nullptr || phone.empty() || code_id.empty()) {
        return false;
    }

    const std::vector<std::string> keys{
        CredentialKey(code_id), CurrentIssueKey(phone)};
    const std::vector<std::string> arguments{code_id, phone};
    try {
        return _client->eval<long long>(
            kCancelPendingScript,
            keys.begin(),
            keys.end(),
            arguments.begin(),
            arguments.end()) == 0;
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 清理待发送验证码失败: {}", exception.what());
        return false;
    }
} // CancelPending：发送明确失败时只删除仍属于当前签发的 pending 凭证并保留冷却

VerificationConsumeResult VerificationCodeStore::Consume(
    const std::string& phone,
    const std::string& code_id,
    const std::string& code_digest,
    int maximum_attempts) {
    if (_client == nullptr || phone.empty() || code_id.empty() ||
        code_digest.empty() || maximum_attempts <= 0) {
        return VerificationConsumeResult::storage_error;
    }

    const std::vector<std::string> keys{
        CredentialKey(code_id), CurrentIssueKey(phone)};
    const std::vector<std::string> arguments{
        code_id, phone, code_digest, std::to_string(maximum_attempts)};
    try {
        const auto result = _client->eval<long long>(
            kConsumeScript,
            keys.begin(),
            keys.end(),
            arguments.begin(),
            arguments.end());
        if (result == 0) {
            return VerificationConsumeResult::consumed;
        }
        if (result == 1) {
            return VerificationConsumeResult::mismatch;
        }
        if (result == 2) {
            return VerificationConsumeResult::missing;
        }
    } catch (const ::sw::redis::Error& exception) {
        IM_LOG_ERROR("Redis 原子消费验证码失败: {}", exception.what());
    }
    return VerificationConsumeResult::storage_error;
} // Consume：原子校验手机号、状态和摘要并执行一次性删除或错误次数递增

} // namespace im::redis
