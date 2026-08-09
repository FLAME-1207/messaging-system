#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>

namespace sw::redis {
class Redis;
} // namespace sw::redis

namespace im::redis {

class VerificationCodeStore {
public:
    static constexpr std::chrono::milliseconds kDefaultTtl{300000};

    explicit VerificationCodeStore(std::shared_ptr<::sw::redis::Redis> client);

    bool Save(
        const std::string& code_id,
        const std::string& code,
        std::chrono::milliseconds ttl = kDefaultTtl);
    std::optional<std::string> FindCode(const std::string& code_id);
    bool Remove(const std::string& code_id);

private:
    std::shared_ptr<::sw::redis::Redis> _client;
};

} // namespace im::redis
