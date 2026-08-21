#include "im/gateway/connection_registry.h"

namespace im::gateway {

RegisterConnectionResult ConnectionRegistry::Register(
    ConnectionId connection_id,
    const std::string& user_id,
    const std::string& session_id) {
    RegisterConnectionResult result;
    if (connection_id == 0 || user_id.empty() || session_id.empty()) {
        return result;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    if (_by_connection.find(connection_id) != _by_connection.end()) {
        return result;
    }

    const auto current = _current_by_user.find(user_id);
    if (current != _current_by_user.end()) {
        result.displaced = current->second;
    }

    result.current = {
        connection_id,
        _next_generation++,
        user_id,
        session_id};
    _current_by_user[user_id] = result.current;
    _by_connection.emplace(connection_id, result.current);
    result.accepted = true;
    return result;
} // Register：以新代次原子替换用户当前连接并保留旧连接供安全关闭

RemoveConnectionResult ConnectionRegistry::Remove(ConnectionId connection_id) {
    RemoveConnectionResult result;
    std::lock_guard<std::mutex> lock(_mutex);
    const auto by_connection = _by_connection.find(connection_id);
    if (by_connection == _by_connection.end()) {
        return result;
    }

    result.existed = true;
    result.removed = by_connection->second;
    const auto current = _current_by_user.find(result.removed.user_id);
    if (current != _current_by_user.end() &&
        current->second.connection_id == result.removed.connection_id &&
        current->second.generation == result.removed.generation) {
        result.was_current_owner = true;
        _current_by_user.erase(current);
    }
    _by_connection.erase(by_connection);
    return result;
} // Remove：移除指定连接并仅在代次仍匹配时释放用户当前所有权

std::optional<ConnectionRecord> ConnectionRegistry::FindByUser(
    const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(_mutex);
    const auto current = _current_by_user.find(user_id);
    if (current == _current_by_user.end()) {
        return std::nullopt;
    }
    return current->second;
} // FindByUser：查询用户当前代次拥有的唯一 WebSocket 连接

std::optional<ConnectionRecord> ConnectionRegistry::FindByConnection(
    ConnectionId connection_id) const {
    std::lock_guard<std::mutex> lock(_mutex);
    const auto record = _by_connection.find(connection_id);
    if (record == _by_connection.end()) {
        return std::nullopt;
    }
    return record->second;
} // FindByConnection：按连接 ID 查询已经完成鉴权的用户和会话记录

bool ConnectionRegistry::IsAuthenticated(ConnectionId connection_id) const {
    return FindByConnection(connection_id).has_value();
} // IsAuthenticated：判断指定连接是否已经完成且仍保留鉴权记录

std::size_t ConnectionRegistry::Size() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _by_connection.size();
} // Size：返回包括被替换但尚未关闭连接在内的鉴权连接数量

} // namespace im::gateway
