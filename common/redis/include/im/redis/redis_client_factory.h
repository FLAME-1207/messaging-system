#pragma once

#include <memory>
#include <string>

namespace sw::redis {
class Redis;
} // namespace sw::redis

namespace im::redis {

class RedisClientFactory {
public:
    static std::shared_ptr<::sw::redis::Redis> Create(
        const std::string& host,
        int port = 6379,
        int database = 0,
        bool keep_alive = true);
};

} // namespace im::redis
