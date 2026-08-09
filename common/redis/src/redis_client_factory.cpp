#include "im/redis/redis_client_factory.h"

#include <sw/redis++/redis++.h>

#include <chrono>
#include <stdexcept>

namespace im::redis {

std::shared_ptr<::sw::redis::Redis> RedisClientFactory::Create(
    const std::string& host,
    int port,
    int database,
    bool keep_alive) {
    if (host.find_first_not_of(" \t\r\n") == std::string::npos) {
        throw std::invalid_argument("Redis host must not be empty");
    }
    if (port < 1 || port > 65535) {
        throw std::invalid_argument("Redis port must be between 1 and 65535");
    }
    if (database < 0) {
        throw std::invalid_argument("Redis database must not be negative");
    }

    ::sw::redis::ConnectionOptions options;
    options.host = host;
    options.port = port;
    options.db = database;
    options.keep_alive = keep_alive;
    options.connect_timeout = std::chrono::milliseconds{2000};
    options.socket_timeout = std::chrono::milliseconds{2000};
    return std::make_shared<::sw::redis::Redis>(options);
} // Create：校验课程 Redis 连接参数并创建采用有限超时的懒连接客户端

} // namespace im::redis
