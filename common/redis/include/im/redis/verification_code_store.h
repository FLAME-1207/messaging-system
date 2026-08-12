#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>

namespace sw::redis {
class Redis;
} // namespace sw::redis

namespace im::redis {

enum class VerificationIssueResult {
    created,
    cooldown,
    id_collision,
    storage_error,
};

enum class VerificationActivationResult {
    activated,
    superseded,
    missing,
    storage_error,
};

enum class VerificationConsumeResult {
    consumed,
    mismatch,
    missing,
    storage_error,
};

class VerificationCodeStore {
public:
    static constexpr std::chrono::milliseconds kDefaultTtl{300000};
    static constexpr std::chrono::milliseconds kDefaultCooldown{60000};
    static constexpr int kDefaultMaximumAttempts = 5;

    explicit VerificationCodeStore(std::shared_ptr<::sw::redis::Redis> client);

    bool Save(
        const std::string& code_id,
        const std::string& code,
        std::chrono::milliseconds ttl = kDefaultTtl);
    std::optional<std::string> FindCode(const std::string& code_id);
    bool Remove(const std::string& code_id);

    VerificationIssueResult BeginIssue(
        const std::string& phone,
        const std::string& code_id,
        const std::string& code_digest,
        std::chrono::milliseconds ttl = kDefaultTtl,
        std::chrono::milliseconds cooldown = kDefaultCooldown);

    VerificationActivationResult Activate(
        const std::string& phone,
        const std::string& code_id);

    bool CancelPending(
        const std::string& phone,
        const std::string& code_id);

    VerificationConsumeResult Consume(
        const std::string& phone,
        const std::string& code_id,
        const std::string& code_digest,
        int maximum_attempts = kDefaultMaximumAttempts);

private:
    std::shared_ptr<::sw::redis::Redis> _client;
};

} // namespace im::redis
