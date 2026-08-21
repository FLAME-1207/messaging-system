#pragma once

#include <memory>
#include <string>

namespace im::redis {
class OnlineStatusStore;
class SessionStore;
} // namespace im::redis

namespace im::gateway {

enum class GatewaySessionStatus {
    found,
    not_found,
    storage_error,
};

struct GatewaySessionResult {
    GatewaySessionStatus status{GatewaySessionStatus::storage_error};
    std::string user_id;
};

class GatewaySession {
public:
    virtual ~GatewaySession() = default; // ~GatewaySession：通过接口安全释放网关会话适配器

    virtual GatewaySessionResult Lookup(const std::string& session_id) = 0;
    virtual bool Close(const std::string& session_id, const std::string& user_id) = 0;
};

class RedisGatewaySession final : public GatewaySession {
public:
    RedisGatewaySession(
        std::shared_ptr<im::redis::SessionStore> sessions,
        std::shared_ptr<im::redis::OnlineStatusStore> statuses);

    GatewaySessionResult Lookup(const std::string& session_id) override;
    bool Close(const std::string& session_id, const std::string& user_id) override;

private:
    std::shared_ptr<im::redis::SessionStore> _sessions;
    std::shared_ptr<im::redis::OnlineStatusStore> _statuses;
};

} // namespace im::gateway
