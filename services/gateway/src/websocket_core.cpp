#include "im/gateway/websocket_core.h"

#include <utility>

namespace im::gateway {

GatewayWebSocketCore::GatewayWebSocketCore(
    std::shared_ptr<GatewaySession> sessions,
    std::shared_ptr<ConnectionRegistry> connections)
    : _sessions(std::move(sessions)),
      _connections(std::move(connections)) {
} // GatewayWebSocketCore：组合会话查询与 1A 连接所有权供传输层调用

AuthenticationDecision GatewayWebSocketCore::Authenticate(
    ConnectionId connection_id,
    const std::string& payload) {
    AuthenticationDecision decision;
    bite_im::ClientAuthenticationReq request;
    if (!request.ParseFromString(payload)) {
        decision.response.set_success(false);
        decision.response.set_errmsg("WebSocket 鉴权正文无法解析");
        return decision;
    }
    decision.response.set_request_id(request.request_id());
    if (connection_id == 0 || request.request_id().empty() ||
        request.session_id().empty() || _sessions == nullptr ||
        _connections == nullptr) {
        decision.response.set_success(false);
        decision.response.set_errmsg("WebSocket 鉴权参数不完整");
        return decision;
    }
    if (_connections->IsAuthenticated(connection_id)) {
        decision.response.set_success(false);
        decision.response.set_errmsg("当前连接已经完成鉴权");
        return decision;
    }

    const auto session = _sessions->Lookup(request.session_id());
    if (session.status == GatewaySessionStatus::not_found) {
        decision.response.set_success(false);
        decision.response.set_errmsg("登录会话不存在");
        return decision;
    }
    if (session.status != GatewaySessionStatus::found) {
        decision.response.set_success(false);
        decision.response.set_errmsg("登录会话存储暂不可用");
        return decision;
    }

    auto registered = _connections->Register(
        connection_id, session.user_id, request.session_id());
    if (!registered.accepted) {
        decision.response.set_success(false);
        decision.response.set_errmsg("WebSocket 连接登记失败");
        return decision;
    }
    decision.response.set_success(true);
    decision.authenticated = true;
    decision.close_after_response = false;
    decision.displaced = std::move(registered.displaced);
    return decision;
} // Authenticate：解析首帧、查询可信 Session 并按 1A 原子登记当前连接所有权

CloseDecision GatewayWebSocketCore::Close(ConnectionId connection_id) {
    CloseDecision decision;
    if (_connections == nullptr) {
        decision.redis_cleanup_succeeded = false;
        return decision;
    }
    const auto removed = _connections->Remove(connection_id);
    decision.known_connection = removed.existed;
    decision.current_owner_closed = removed.was_current_owner;
    if (!removed.was_current_owner) {
        return decision;
    }
    if (_sessions == nullptr) {
        decision.redis_cleanup_succeeded = false;
        return decision;
    }
    decision.redis_cleanup_succeeded = _sessions->Close(
        removed.removed.session_id,
        removed.removed.user_id);
    return decision;
} // Close：只在关闭连接仍是当前代次所有者时清理 Session 与在线状态

} // namespace im::gateway
