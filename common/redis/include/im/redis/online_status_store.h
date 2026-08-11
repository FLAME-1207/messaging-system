#pragma once

#include <memory>
#include <optional>
#include <string>

namespace sw::redis {
class Redis;
} // namespace sw::redis

namespace im::redis {

enum class OnlineClaimResult {
    claimed,
    already_online,
    storage_error,
};

class OnlineStatusStore {
public:
    explicit OnlineStatusStore(std::shared_ptr<::sw::redis::Redis> client);

    bool MarkOnline(const std::string& user_id);
    OnlineClaimResult TryMarkOnline(const std::string& user_id);
    std::optional<bool> IsOnline(const std::string& user_id);
    bool MarkOffline(const std::string& user_id);

private:
    std::shared_ptr<::sw::redis::Redis> _client;
};

} // namespace im::redis
