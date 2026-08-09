#pragma once

#include <memory>
#include <optional>
#include <string>

namespace sw::redis {
class Redis;
} // namespace sw::redis

namespace im::redis {

class SessionStore {
public:
    explicit SessionStore(std::shared_ptr<::sw::redis::Redis> client);

    bool Save(const std::string& session_id, const std::string& user_id);
    std::optional<std::string> FindUserId(const std::string& session_id);
    bool Remove(const std::string& session_id);

private:
    std::shared_ptr<::sw::redis::Redis> _client;
};

} // namespace im::redis
