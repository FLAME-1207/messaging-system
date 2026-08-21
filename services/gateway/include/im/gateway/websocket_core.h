#pragma once

#include "gateway.pb.h"
#include "im/gateway/connection_registry.h"
#include "im/gateway/gateway_session.h"

#include <memory>
#include <optional>
#include <string>

namespace im::gateway {

struct AuthenticationDecision {
    bite_im::ClientAuthenticationRsp response;
    bool authenticated{false};
    bool close_after_response{true};
    std::optional<ConnectionRecord> displaced;
};

struct CloseDecision {
    bool known_connection{false};
    bool current_owner_closed{false};
    bool redis_cleanup_succeeded{true};
};

class GatewayWebSocketCore {
public:
    GatewayWebSocketCore(
        std::shared_ptr<GatewaySession> sessions,
        std::shared_ptr<ConnectionRegistry> connections);

    AuthenticationDecision Authenticate(
        ConnectionId connection_id,
        const std::string& payload);
    CloseDecision Close(ConnectionId connection_id);

private:
    std::shared_ptr<GatewaySession> _sessions;
    std::shared_ptr<ConnectionRegistry> _connections;
};

} // namespace im::gateway
