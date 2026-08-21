#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace im::gateway {

using ConnectionId = std::uint64_t;

struct ConnectionRecord {
    ConnectionId connection_id{0};
    std::uint64_t generation{0};
    std::string user_id;
    std::string session_id;
};

struct RegisterConnectionResult {
    bool accepted{false};
    std::optional<ConnectionRecord> displaced;
    ConnectionRecord current;
};

struct RemoveConnectionResult {
    bool existed{false};
    bool was_current_owner{false};
    ConnectionRecord removed;
};

class ConnectionRegistry {
public:
    RegisterConnectionResult Register(
        ConnectionId connection_id,
        const std::string& user_id,
        const std::string& session_id);
    RemoveConnectionResult Remove(ConnectionId connection_id);
    std::optional<ConnectionRecord> FindByUser(const std::string& user_id) const;
    std::optional<ConnectionRecord> FindByConnection(ConnectionId connection_id) const;
    bool IsAuthenticated(ConnectionId connection_id) const;
    std::size_t Size() const;

private:
    mutable std::mutex _mutex;
    std::uint64_t _next_generation{1};
    std::unordered_map<std::string, ConnectionRecord> _current_by_user;
    std::unordered_map<ConnectionId, ConnectionRecord> _by_connection;
};

} // namespace im::gateway
