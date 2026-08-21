#include "im/gateway/websocket_server.h"

#include "im/logging/logger.h"

#include <websocketpp/close.hpp>
#include <websocketpp/frame.hpp>

#include <system_error>
#include <utility>
#include <vector>

namespace im::gateway {

GatewayWebSocketServer::GatewayWebSocketServer(
    std::shared_ptr<GatewayWebSocketCore> core,
    std::shared_ptr<ConnectionRegistry> connections,
    std::chrono::milliseconds authentication_timeout,
    std::chrono::milliseconds ping_interval)
    : _core(std::move(core)),
      _connections(std::move(connections)),
      _authentication_timeout(authentication_timeout),
      _ping_interval(ping_interval) {
    _server.set_access_channels(websocketpp::log::alevel::none);
    _server.set_error_channels(websocketpp::log::elevel::none);
    _server.init_asio();
    _server.set_reuse_addr(true);
    _server.set_validate_handler(
        [this](ConnectionHandle handle) { return Validate(handle); });
    _server.set_open_handler(
        [this](ConnectionHandle handle) { OnOpen(handle); });
    _server.set_message_handler(
        [this](ConnectionHandle handle, Server::message_ptr message) {
            OnMessage(handle, std::move(message));
        });
    _server.set_close_handler(
        [this](ConnectionHandle handle) { OnClose(handle); });
    _server.set_fail_handler(
        [this](ConnectionHandle handle) { OnClose(handle); });
} // GatewayWebSocketServer：初始化 websocketpp 并绑定验证、打开、消息与关闭处理器

bool GatewayWebSocketServer::Validate(ConnectionHandle handle) {
    try {
        const auto connection = _server.get_con_from_hdl(handle);
        return connection != nullptr && connection->get_resource() == "/ws";
    } catch (const std::exception&) {
        return false;
    }
} // Validate：只允许客户端通过固定的 /ws 资源建立长连接

bool GatewayWebSocketServer::Prepare(std::uint16_t port) {
    if (_prepared || port == 0) {
        return false;
    }
    try {
        _server.listen(port);
        _server.start_accept();
        _prepared = true;
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("WebSocket 监听准备失败: {}", exception.what());
        return false;
    }
} // Prepare：同步绑定 WebSocket 端口并开始接受连接以便尽早报告启动失败

bool GatewayWebSocketServer::Run() {
    if (!_prepared) {
        return false;
    }
    try {
        _server.run();
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("WebSocket 事件循环失败: {}", exception.what());
        return false;
    }
} // Run：阻塞运行 websocketpp Asio 事件循环直到服务停止

void GatewayWebSocketServer::Stop() {
    if (!_prepared) {
        return;
    }
    websocketpp::lib::error_code error;
    _server.stop_listening(error);
    std::vector<ConnectionPtr> open_connections;
    {
        std::lock_guard<std::mutex> lock(_transport_mutex);
        for (const auto& item : _connections_by_id) {
            open_connections.push_back(item.second);
        }
    }
    for (const auto& connection : open_connections) {
        if (connection != nullptr) {
            _server.close(
                connection->get_handle(),
                websocketpp::close::status::going_away,
                "网关停止",
                error);
        }
    }
    _server.stop();
} // Stop：停止监听、关闭现有连接并结束 WebSocket 事件循环

ConnectionId GatewayWebSocketServer::FindConnectionId(ConnectionHandle handle) const {
    std::lock_guard<std::mutex> lock(_transport_mutex);
    const auto found = _ids_by_handle.find(handle);
    return found == _ids_by_handle.end() ? 0 : found->second;
} // FindConnectionId：按 websocketpp 句柄查询网关分配的稳定连接 ID

GatewayWebSocketServer::ConnectionPtr GatewayWebSocketServer::FindConnection(
    ConnectionId connection_id) const {
    std::lock_guard<std::mutex> lock(_transport_mutex);
    const auto found = _connections_by_id.find(connection_id);
    return found == _connections_by_id.end() ? ConnectionPtr{} : found->second;
} // FindConnection：按稳定连接 ID 查询当前仍存在的 websocketpp 连接对象

void GatewayWebSocketServer::OnOpen(ConnectionHandle handle) {
    ConnectionPtr connection;
    try {
        connection = _server.get_con_from_hdl(handle);
    } catch (const std::exception&) {
        return;
    }
    if (connection == nullptr) {
        return;
    }
    const ConnectionId connection_id = _next_connection_id.fetch_add(1);
    {
        std::lock_guard<std::mutex> lock(_transport_mutex);
        _ids_by_handle[handle] = connection_id;
        _connections_by_id[connection_id] = connection;
    }
    _server.set_timer(
        static_cast<long>(_authentication_timeout.count()),
        [this, connection_id](const websocketpp::lib::error_code& error) {
            if (!error && _connections != nullptr &&
                !_connections->IsAuthenticated(connection_id)) {
                CloseConnection(connection_id, "WebSocket 鉴权超时");
            }
        });
} // OnOpen：为新连接分配 ID 并启动首帧鉴权等待超时

void GatewayWebSocketServer::OnMessage(
    ConnectionHandle handle,
    Server::message_ptr message) {
    const ConnectionId connection_id = FindConnectionId(handle);
    if (connection_id == 0 || message == nullptr || _core == nullptr) {
        CloseConnection(connection_id, "WebSocket 消息状态不合法");
        return;
    }
    if (message->get_opcode() != websocketpp::frame::opcode::binary) {
        CloseConnection(connection_id, "WebSocket 鉴权必须使用二进制帧");
        return;
    }

    const auto decision = _core->Authenticate(connection_id, message->get_payload());
    std::string response_payload;
    decision.response.SerializeToString(&response_payload);
    websocketpp::lib::error_code error;
    _server.send(handle, response_payload, websocketpp::frame::opcode::binary, error);
    if (error) {
        CloseConnection(connection_id, "WebSocket 鉴权响应发送失败");
        return;
    }
    if (decision.displaced.has_value()) {
        CloseConnection(decision.displaced->connection_id, "同一用户的新连接已接管");
    }
    if (decision.close_after_response) {
        CloseConnection(connection_id, decision.response.errmsg());
        return;
    }
    SchedulePing(connection_id);
} // OnMessage：只处理一次二进制鉴权首帧、返回结果并执行 1A 旧连接替换

void GatewayWebSocketServer::OnClose(ConnectionHandle handle) {
    ConnectionId connection_id = 0;
    {
        std::lock_guard<std::mutex> lock(_transport_mutex);
        const auto found = _ids_by_handle.find(handle);
        if (found == _ids_by_handle.end()) {
            return;
        }
        connection_id = found->second;
        _ids_by_handle.erase(found);
        _connections_by_id.erase(connection_id);
    }
    if (_core != nullptr) {
        const auto decision = _core->Close(connection_id);
        if (decision.current_owner_closed && !decision.redis_cleanup_succeeded) {
            IM_LOG_ERROR("WebSocket 当前所有者关闭后 Redis 登录状态清理失败");
        }
    }
} // OnClose：移除传输连接并由核心按代次决定是否注销 Redis 登录状态

void GatewayWebSocketServer::CloseConnection(
    ConnectionId connection_id,
    const std::string& reason) {
    const auto connection = FindConnection(connection_id);
    if (connection == nullptr) {
        return;
    }
    websocketpp::lib::error_code error;
    _server.close(
        connection->get_handle(),
        websocketpp::close::status::normal,
        reason,
        error);
} // CloseConnection：按连接 ID 请求 websocketpp 以给定原因关闭对应连接

void GatewayWebSocketServer::SchedulePing(ConnectionId connection_id) {
    _server.set_timer(
        static_cast<long>(_ping_interval.count()),
        [this, connection_id](const websocketpp::lib::error_code& timer_error) {
            if (timer_error || _connections == nullptr ||
                !_connections->IsAuthenticated(connection_id)) {
                return;
            }
            const auto connection = FindConnection(connection_id);
            if (connection == nullptr) {
                return;
            }
            websocketpp::lib::error_code ping_error;
            connection->ping("", ping_error);
            if (ping_error) {
                CloseConnection(connection_id, "WebSocket 心跳发送失败");
                return;
            }
            SchedulePing(connection_id);
        });
} // SchedulePing：为仍通过鉴权的连接周期发送课程 60 秒 WebSocket ping

bool GatewayWebSocketServer::Send(
    const std::string& user_id,
    const bite_im::NotifyMessage& notification) {
    if (_connections == nullptr || user_id.empty()) {
        return false;
    }
    const auto record = _connections->FindByUser(user_id);
    if (!record.has_value()) {
        return false;
    }
    const auto connection = FindConnection(record->connection_id);
    if (connection == nullptr) {
        return false;
    }
    std::string payload;
    if (!notification.SerializeToString(&payload)) {
        return false;
    }
    websocketpp::lib::error_code error;
    _server.send(
        connection->get_handle(),
        payload,
        websocketpp::frame::opcode::binary,
        error);
    return !error;
} // Send：向用户当前 1A 连接尽力发送二进制 NotifyMessage 并隔离失败

} // namespace im::gateway
