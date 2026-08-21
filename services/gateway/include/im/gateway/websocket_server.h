#pragma once

#include "im/gateway/connection_registry.h"
#include "im/gateway/notification_sink.h"
#include "im/gateway/websocket_core.h"

#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace im::gateway {

class GatewayWebSocketServer final : public NotificationSink {
public:
    using Server = websocketpp::server<websocketpp::config::asio>;
    using ConnectionHandle = websocketpp::connection_hdl;
    using ConnectionPtr = Server::connection_ptr;

    GatewayWebSocketServer(
        std::shared_ptr<GatewayWebSocketCore> core,
        std::shared_ptr<ConnectionRegistry> connections,
        std::chrono::milliseconds authentication_timeout,
        std::chrono::milliseconds ping_interval);

    bool Prepare(std::uint16_t port);
    bool Run();
    void Stop();
    bool Send(
        const std::string& user_id,
        const bite_im::NotifyMessage& notification) override;

private:
    bool Validate(ConnectionHandle handle);
    void OnOpen(ConnectionHandle handle);
    void OnMessage(ConnectionHandle handle, Server::message_ptr message);
    void OnClose(ConnectionHandle handle);
    void CloseConnection(ConnectionId connection_id, const std::string& reason);
    void SchedulePing(ConnectionId connection_id);
    ConnectionId FindConnectionId(ConnectionHandle handle) const;
    ConnectionPtr FindConnection(ConnectionId connection_id) const;

    std::shared_ptr<GatewayWebSocketCore> _core;
    std::shared_ptr<ConnectionRegistry> _connections;
    std::chrono::milliseconds _authentication_timeout;
    std::chrono::milliseconds _ping_interval;
    mutable std::mutex _transport_mutex;
    std::atomic<ConnectionId> _next_connection_id{1};
    std::map<ConnectionHandle, ConnectionId, std::owner_less<ConnectionHandle>> _ids_by_handle;
    std::unordered_map<ConnectionId, ConnectionPtr> _connections_by_id;
    Server _server;
    bool _prepared{false};
};

} // namespace im::gateway
