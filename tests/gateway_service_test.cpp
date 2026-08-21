#include "im/gateway/connection_registry.h"
#include "im/gateway/gateway_session.h"
#include "im/gateway/http_processor.h"
#include "im/gateway/http_server.h"
#include "im/gateway/notification_sink.h"
#include "im/gateway/rpc_caller.h"
#include "im/gateway/websocket_core.h"
#include "im/gateway/websocket_server.h"

#include "friend.pb.h"
#include "gateway.pb.h"
#include "transmite.pb.h"
#include "user.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

#include <httplib.h>
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <unistd.h>

namespace {

class FakeGatewaySession final : public im::gateway::GatewaySession {
public:
    im::gateway::GatewaySessionResult Lookup(
        const std::string& session_id) override {
        ++lookup_count;
        last_session_id = session_id;
        return lookup_result;
    } // Lookup：返回测试预设的会话三态并记录查询参数

    bool Close(
        const std::string& session_id,
        const std::string& user_id) override {
        ++close_count;
        closed_session_id = session_id;
        closed_user_id = user_id;
        return close_result;
    } // Close：记录当前所有者关闭时的 Session 与用户并返回预设结果

    im::gateway::GatewaySessionResult lookup_result{
        im::gateway::GatewaySessionStatus::found, "trusted-user"};
    bool close_result{true};
    int lookup_count{0};
    int close_count{0};
    std::string last_session_id;
    std::string closed_session_id;
    std::string closed_user_id;
};

class FakeRpcCaller final : public im::gateway::GatewayRpcCaller {
public:
    using Handler = std::function<im::gateway::GatewayRpcResult(
        const std::string&,
        const google::protobuf::MethodDescriptor*,
        const google::protobuf::Message&,
        google::protobuf::Message*)>;

    im::gateway::GatewayRpcResult Call(
        const std::string& service_name,
        const google::protobuf::MethodDescriptor* method,
        const google::protobuf::Message& request,
        google::protobuf::Message* response) override {
        ++call_count;
        last_service_name = service_name;
        last_method_name = method == nullptr ? std::string{} : method->name();
        if (handler) {
            return handler(service_name, method, request, response);
        }
        return next_result;
    } // Call：记录通用 RPC 元数据并调用测试预设处理器或返回预设结果

    Handler handler;
    im::gateway::GatewayRpcResult next_result{
        im::gateway::GatewayRpcStatus::success, {}};
    int call_count{0};
    std::string last_service_name;
    std::string last_method_name;
};

class FakeNotificationSink final : public im::gateway::NotificationSink {
public:
    bool Send(
        const std::string& user_id,
        const bite_im::NotifyMessage& notification) override {
        user_ids.push_back(user_id);
        notifications.push_back(notification);
        return send_result;
    } // Send：捕获通知目标与内容并返回预设的尽力发送结果

    bool send_result{true};
    std::vector<std::string> user_ids;
    std::vector<bite_im::NotifyMessage> notifications;
};

std::string RequestId(const google::protobuf::Message& request) {
    const auto* field = request.GetDescriptor()->FindFieldByName("request_id");
    return field == nullptr
        ? std::string{}
        : request.GetReflection()->GetString(request, field);
} // RequestId：用 Protobuf 反射读取不同网关请求共有的 request_id

void SetBasicResponse(
    google::protobuf::Message* response,
    const std::string& request_id,
    bool success,
    const std::string& error_message = {}) {
    ASSERT_NE(response, nullptr);
    const auto* descriptor = response->GetDescriptor();
    auto* reflection = response->GetReflection();
    const auto* request_id_field = descriptor->FindFieldByName("request_id");
    const auto* success_field = descriptor->FindFieldByName("success");
    const auto* error_field = descriptor->FindFieldByName("errmsg");
    ASSERT_NE(request_id_field, nullptr);
    ASSERT_NE(success_field, nullptr);
    ASSERT_NE(error_field, nullptr);
    reflection->SetString(response, request_id_field, request_id);
    reflection->SetBool(response, success_field, success);
    reflection->SetString(response, error_field, error_message);
} // SetBasicResponse：用共有字段为任意业务响应填入请求 ID、成功标记和错误文字

im::gateway::GatewayRpcResult SuccessfulRpc() {
    return {im::gateway::GatewayRpcStatus::success, {}};
} // SuccessfulRpc：生成 fake RPC 成功结果供多个测试复用

template <typename Message>
std::string Serialize(const Message& message) {
    std::string payload;
    EXPECT_TRUE(message.SerializeToString(&payload));
    return payload;
} // Serialize：把测试 Protobuf 消息编码为网关 HTTP 或 WebSocket 正文

std::shared_ptr<im::gateway::GatewayHttpProcessor> MakeProcessor(
    const std::shared_ptr<FakeRpcCaller>& rpc,
    const std::shared_ptr<FakeGatewaySession>& sessions,
    const std::shared_ptr<FakeNotificationSink>& notifications = nullptr) {
    return std::make_shared<im::gateway::GatewayHttpProcessor>(
        rpc, sessions, notifications);
} // MakeProcessor：用 fake RPC、Session 与通知依赖创建可独立测试的网关处理器

std::uint16_t TestPort(int offset) {
    return static_cast<std::uint16_t>(
        30000 + ((static_cast<int>(::getpid()) + offset) % 20000));
} // TestPort：按进程号和偏移生成本机集成测试低冲突端口

TEST(GatewayHttpTest, RegistersExactlyTwentyEightUniqueRoutesWithFivePublic) {
    const auto& routes = im::gateway::GatewayRoutes();
    ASSERT_EQ(routes.size(), 28U);
    std::set<std::string> paths;
    int public_count = 0;
    for (const auto& route : routes) {
        EXPECT_TRUE(paths.insert(route.path).second);
        EXPECT_FALSE(route.rpc_method.empty());
        public_count += route.access == im::gateway::GatewayRouteAccess::public_route ? 1 : 0;
    }
    EXPECT_EQ(public_count, 5);
    EXPECT_EQ(paths.count("/service/message_transmit/new_message"), 1U);
    EXPECT_EQ(paths.count("/service/user/get_random_verify_code"), 0U);
} // RegistersExactlyTwentyEightUniqueRoutesWithFivePublic：锁定课程真实路由数、公开数和注释缺失项

TEST(GatewayHttpTest, PublicRouteForwardsWithoutReadingSession) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    rpc->handler = [](const std::string&, const auto* method,
                      const auto& request, auto* response) {
        EXPECT_EQ(method->name(), "UserRegister");
        const auto* typed = dynamic_cast<const bite_im::UserRegisterReq*>(&request);
        EXPECT_NE(typed, nullptr);
        if (typed != nullptr) {
            EXPECT_EQ(typed->nickname(), "alice");
        }
        SetBasicResponse(response, RequestId(request), true);
        return SuccessfulRpc();
    };
    bite_im::UserRegisterReq request;
    request.set_request_id("request-public");
    request.set_nickname("alice");
    request.set_password("secret-value");

    const auto result = MakeProcessor(rpc, sessions)->Process(
        "/service/user/username_register", Serialize(request));
    bite_im::UserRegisterRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_EQ(result.status_code, 200);
    EXPECT_TRUE(response.success());
    EXPECT_EQ(sessions->lookup_count, 0);
} // PublicRouteForwardsWithoutReadingSession：验证注册等五条公开路由不依赖登录会话

TEST(GatewayHttpTest, ProtectedRouteOverwritesForgedUserIdentity) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        const auto* typed = dynamic_cast<const bite_im::GetUserInfoReq*>(&request);
        EXPECT_NE(typed, nullptr);
        if (typed != nullptr) {
            EXPECT_TRUE(typed->has_user_id());
            EXPECT_EQ(typed->user_id(), "trusted-user");
        }
        SetBasicResponse(response, RequestId(request), true);
        return SuccessfulRpc();
    };
    bite_im::GetUserInfoReq request;
    request.set_request_id("request-protected");
    request.set_session_id("session-1");
    request.set_user_id("forged-user");

    const auto result = MakeProcessor(rpc, sessions)->Process(
        "/service/user/get_user_info", Serialize(request));
    bite_im::GetUserInfoRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_TRUE(response.success());
    EXPECT_EQ(sessions->lookup_count, 1);
    EXPECT_EQ(sessions->last_session_id, "session-1");
} // ProtectedRouteOverwritesForgedUserIdentity：验证保护路由只信任 Redis Session 解析身份

TEST(GatewayHttpTest, MalformedBodyReturnsTypedHttpTwoHundredError) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    const auto result = MakeProcessor(rpc, sessions)->Process(
        "/service/user/username_login", std::string{"\x80", 1});
    bite_im::UserLoginRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_EQ(result.status_code, 200);
    EXPECT_EQ(result.content_type, "application/x-protobuf");
    EXPECT_FALSE(response.success());
    EXPECT_FALSE(response.errmsg().empty());
    EXPECT_EQ(rpc->call_count, 0);
} // MalformedBodyReturnsTypedHttpTwoHundredError：验证 2A 用对应 Protobuf 错误正文表达解析失败

TEST(GatewayHttpTest, DistinguishesMissingSessionFromStorageFailure) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    bite_im::GetFriendListReq request;
    request.set_request_id("request-session");
    request.set_session_id("session-1");

    sessions->lookup_result = {im::gateway::GatewaySessionStatus::not_found, {}};
    auto result = MakeProcessor(rpc, sessions)->Process(
        "/service/friend/get_friend_list", Serialize(request));
    bite_im::GetFriendListRsp missing;
    ASSERT_TRUE(missing.ParseFromString(result.body));
    EXPECT_EQ(missing.request_id(), "request-session");
    EXPECT_NE(missing.errmsg().find("不存在"), std::string::npos);

    sessions->lookup_result = {im::gateway::GatewaySessionStatus::storage_error, {}};
    result = MakeProcessor(rpc, sessions)->Process(
        "/service/friend/get_friend_list", Serialize(request));
    bite_im::GetFriendListRsp failed;
    ASSERT_TRUE(failed.ParseFromString(result.body));
    EXPECT_NE(failed.errmsg().find("不可用"), std::string::npos);
    EXPECT_EQ(rpc->call_count, 0);
} // DistinguishesMissingSessionFromStorageFailure：验证鉴权失败不会把 Redis 故障伪装成会话不存在

TEST(GatewayHttpTest, MapsUnavailableAndTransportFailureWithoutCallingNotifications) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto notifications = std::make_shared<FakeNotificationSink>();
    bite_im::FriendRemoveReq request;
    request.set_request_id("request-rpc");
    request.set_session_id("session-1");
    request.set_peer_id("peer-1");

    rpc->next_result = {im::gateway::GatewayRpcStatus::service_unavailable, {}};
    auto result = MakeProcessor(rpc, sessions, notifications)->Process(
        "/service/friend/remove_friend", Serialize(request));
    bite_im::FriendRemoveRsp unavailable;
    ASSERT_TRUE(unavailable.ParseFromString(result.body));
    EXPECT_NE(unavailable.errmsg().find("没有可用"), std::string::npos);

    rpc->next_result = {im::gateway::GatewayRpcStatus::transport_error, "timeout"};
    result = MakeProcessor(rpc, sessions, notifications)->Process(
        "/service/friend/remove_friend", Serialize(request));
    bite_im::FriendRemoveRsp transport;
    ASSERT_TRUE(transport.ParseFromString(result.body));
    EXPECT_NE(transport.errmsg().find("RPC"), std::string::npos);
    EXPECT_TRUE(notifications->notifications.empty());
} // MapsUnavailableAndTransportFailureWithoutCallingNotifications：验证无节点与 RPC 故障的稳定错误和副作用隔离

TEST(GatewayHttpTest, PreservesDownstreamBusinessFailure) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        SetBasicResponse(response, RequestId(request), false, "nickname conflict");
        return SuccessfulRpc();
    };
    bite_im::UserRegisterReq request;
    request.set_request_id("request-business");
    request.set_nickname("alice");
    request.set_password("secret-value");
    const auto result = MakeProcessor(rpc, sessions)->Process(
        "/service/user/username_register", Serialize(request));
    bite_im::UserRegisterRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "nickname conflict");
} // PreservesDownstreamBusinessFailure：验证业务服务正常拒绝会原样通过 2A Protobuf 响应返回

TEST(GatewayHttpTest, UnknownPathReturnsTransportNotFound) {
    auto processor = MakeProcessor(
        std::make_shared<FakeRpcCaller>(),
        std::make_shared<FakeGatewaySession>());
    const auto result = processor->Process("/service/unknown", {});
    EXPECT_EQ(result.status_code, 404);
    EXPECT_EQ(result.content_type, "text/plain; charset=utf-8");
} // UnknownPathReturnsTransportNotFound：验证无法生成业务响应的未知路径仍由 HTTP 传输层返回 404

TEST(GatewayWebSocketTest, AuthenticatesValidBinaryPayload) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-1");
    request.set_session_id("session-1");

    const auto decision = core.Authenticate(1, Serialize(request));
    EXPECT_TRUE(decision.authenticated);
    EXPECT_FALSE(decision.close_after_response);
    EXPECT_TRUE(decision.response.success());
    ASSERT_TRUE(connections->FindByUser("trusted-user").has_value());
    EXPECT_EQ(connections->FindByUser("trusted-user")->connection_id, 1U);
} // AuthenticatesValidBinaryPayload：验证有效首帧用可信 Session 建立 1A 当前连接并明确回包

TEST(GatewayWebSocketTest, RejectsMalformedMissingAndStorageFailurePayloads) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);

    auto decision = core.Authenticate(1, std::string{"\x80", 1});
    EXPECT_FALSE(decision.authenticated);
    EXPECT_TRUE(decision.close_after_response);

    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-2");
    request.set_session_id("session-2");
    sessions->lookup_result = {im::gateway::GatewaySessionStatus::not_found, {}};
    decision = core.Authenticate(2, Serialize(request));
    EXPECT_NE(decision.response.errmsg().find("不存在"), std::string::npos);

    sessions->lookup_result = {im::gateway::GatewaySessionStatus::storage_error, {}};
    decision = core.Authenticate(3, Serialize(request));
    EXPECT_NE(decision.response.errmsg().find("不可用"), std::string::npos);
    EXPECT_EQ(connections->Size(), 0U);
} // RejectsMalformedMissingAndStorageFailurePayloads：覆盖鉴权解析、会话缺失和 Redis 故障三条关闭路径

TEST(GatewayWebSocketTest, RejectsRepeatedAuthenticationOnSameConnection) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-repeat");
    request.set_session_id("session-1");
    ASSERT_TRUE(core.Authenticate(1, Serialize(request)).authenticated);

    const auto repeated = core.Authenticate(1, Serialize(request));
    EXPECT_FALSE(repeated.authenticated);
    EXPECT_TRUE(repeated.close_after_response);
    EXPECT_NE(repeated.response.errmsg().find("已经"), std::string::npos);
    EXPECT_EQ(connections->Size(), 1U);
} // RejectsRepeatedAuthenticationOnSameConnection：验证鉴权状态机只接受每条连接的第一条有效首帧

TEST(GatewayWebSocketTest, NewConnectionAtomicallyDisplacesOldOwner) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-replace");
    request.set_session_id("session-1");
    ASSERT_TRUE(core.Authenticate(1, Serialize(request)).authenticated);

    const auto replacement = core.Authenticate(2, Serialize(request));
    ASSERT_TRUE(replacement.authenticated);
    ASSERT_TRUE(replacement.displaced.has_value());
    EXPECT_EQ(replacement.displaced->connection_id, 1U);
    ASSERT_TRUE(connections->FindByUser("trusted-user").has_value());
    EXPECT_EQ(connections->FindByUser("trusted-user")->connection_id, 2U);
    EXPECT_GT(connections->FindByUser("trusted-user")->generation,
              replacement.displaced->generation);
} // NewConnectionAtomicallyDisplacesOldOwner：验证同用户新连接以更高代次接管并返回待关闭旧连接

TEST(GatewayWebSocketTest, ClosingDisplacedConnectionDoesNotLogoutCurrentOwner) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-old-close");
    request.set_session_id("session-1");
    ASSERT_TRUE(core.Authenticate(1, Serialize(request)).authenticated);
    ASSERT_TRUE(core.Authenticate(2, Serialize(request)).authenticated);

    const auto closed = core.Close(1);
    EXPECT_TRUE(closed.known_connection);
    EXPECT_FALSE(closed.current_owner_closed);
    EXPECT_EQ(sessions->close_count, 0);
    ASSERT_TRUE(connections->FindByUser("trusted-user").has_value());
    EXPECT_EQ(connections->FindByUser("trusted-user")->connection_id, 2U);
} // ClosingDisplacedConnectionDoesNotLogoutCurrentOwner：验证旧连接 onClose 不会误删新代次登录状态

TEST(GatewayWebSocketTest, ClosingCurrentOwnerRemovesSessionAndStatus) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    im::gateway::GatewayWebSocketCore core(sessions, connections);
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("auth-current-close");
    request.set_session_id("session-1");
    ASSERT_TRUE(core.Authenticate(7, Serialize(request)).authenticated);

    const auto closed = core.Close(7);
    EXPECT_TRUE(closed.current_owner_closed);
    EXPECT_TRUE(closed.redis_cleanup_succeeded);
    EXPECT_EQ(sessions->close_count, 1);
    EXPECT_EQ(sessions->closed_session_id, "session-1");
    EXPECT_EQ(sessions->closed_user_id, "trusted-user");
    EXPECT_FALSE(connections->FindByUser("trusted-user").has_value());
} // ClosingCurrentOwnerRemovesSessionAndStatus：验证当前连接断开保持课程注销 Session 与 Status 语义

TEST(GatewayNotificationTest, FriendAddPushesApplicantWithEventId) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto sink = std::make_shared<FakeNotificationSink>();
    rpc->handler = [](const std::string&, const auto* method,
                      const auto& request, auto* response) {
        if (method->name() == "FriendAdd") {
            auto* typed = dynamic_cast<bite_im::FriendAddRsp*>(response);
            typed->set_request_id(RequestId(request));
            typed->set_success(true);
            typed->set_notify_event_id("event-1");
        } else {
            auto* typed = dynamic_cast<bite_im::GetUserInfoRsp*>(response);
            typed->set_request_id(RequestId(request));
            typed->set_success(true);
            typed->mutable_user_info()->set_user_id("trusted-user");
            typed->mutable_user_info()->set_nickname("Alice");
        }
        return SuccessfulRpc();
    };
    bite_im::FriendAddReq request;
    request.set_request_id("friend-add");
    request.set_session_id("session-1");
    request.set_respondent_id("peer-1");
    const auto result = MakeProcessor(rpc, sessions, sink)->Process(
        "/service/friend/add_friend_apply", Serialize(request));
    bite_im::FriendAddRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_TRUE(response.success());
    ASSERT_EQ(sink->notifications.size(), 1U);
    EXPECT_EQ(sink->user_ids[0], "peer-1");
    EXPECT_EQ(sink->notifications[0].notify_event_id(), "event-1");
    EXPECT_EQ(sink->notifications[0].notify_type(), bite_im::FRIEND_ADD_APPLY_NOTIFY);
} // FriendAddPushesApplicantWithEventId：验证申请成功后向被申请人推送申请者资料和事件 ID

TEST(GatewayNotificationTest, FriendProcessPushesResultAndTwoSingleSessions) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto sink = std::make_shared<FakeNotificationSink>();
    rpc->handler = [](const std::string&, const auto* method,
                      const auto& request, auto* response) {
        if (method->name() == "FriendAddProcess") {
            auto* typed = dynamic_cast<bite_im::FriendAddProcessRsp*>(response);
            typed->set_request_id(RequestId(request));
            typed->set_success(true);
            typed->set_new_session_id("chat-1");
        } else {
            const auto* user_request = dynamic_cast<const bite_im::GetUserInfoReq*>(&request);
            auto* typed = dynamic_cast<bite_im::GetUserInfoRsp*>(response);
            typed->set_request_id(RequestId(request));
            typed->set_success(true);
            typed->mutable_user_info()->set_user_id(user_request->user_id());
            typed->mutable_user_info()->set_nickname(user_request->user_id());
        }
        return SuccessfulRpc();
    };
    bite_im::FriendAddProcessReq request;
    request.set_request_id("friend-process");
    request.set_notify_event_id("event-1");
    request.set_agree(true);
    request.set_apply_user_id("applicant");
    request.set_session_id("session-1");
    const auto result = MakeProcessor(rpc, sessions, sink)->Process(
        "/service/friend/add_friend_process", Serialize(request));
    bite_im::FriendAddProcessRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_TRUE(response.success());
    ASSERT_EQ(sink->notifications.size(), 3U);
    EXPECT_EQ(sink->notifications[0].notify_type(), bite_im::FRIEND_ADD_PROCESS_NOTIFY);
    EXPECT_EQ(sink->notifications[1].notify_type(), bite_im::CHAT_SESSION_CREATE_NOTIFY);
    EXPECT_EQ(sink->notifications[2].notify_type(), bite_im::CHAT_SESSION_CREATE_NOTIFY);
} // FriendProcessPushesResultAndTwoSingleSessions：验证同意申请会通知处理结果并为双方生成单聊会话通知

TEST(GatewayNotificationTest, FriendRemovePushesTrustedRemoverIdentity) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto sink = std::make_shared<FakeNotificationSink>();
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        SetBasicResponse(response, RequestId(request), true);
        return SuccessfulRpc();
    };
    bite_im::FriendRemoveReq request;
    request.set_request_id("friend-remove");
    request.set_session_id("session-1");
    request.set_user_id("forged-user");
    request.set_peer_id("peer-1");
    const auto result = MakeProcessor(rpc, sessions, sink)->Process(
        "/service/friend/remove_friend", Serialize(request));
    bite_im::FriendRemoveRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_TRUE(response.success());
    ASSERT_EQ(sink->notifications.size(), 1U);
    EXPECT_EQ(sink->notifications[0].friend_remove().user_id(), "trusted-user");
} // FriendRemovePushesTrustedRemoverIdentity：验证删除通知携带 Session 覆盖后的可信删除者身份

TEST(GatewayNotificationTest, ChatCreatePreservesResponseAndDeduplicatesMembers) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto sink = std::make_shared<FakeNotificationSink>();
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        auto* typed = dynamic_cast<bite_im::ChatSessionCreateRsp*>(response);
        typed->set_request_id(RequestId(request));
        typed->set_success(true);
        typed->mutable_chat_session_info()->set_chat_session_id("group-1");
        typed->mutable_chat_session_info()->set_chat_session_name("Group");
        return SuccessfulRpc();
    };
    bite_im::ChatSessionCreateReq request;
    request.set_request_id("chat-create");
    request.set_session_id("session-1");
    request.set_chat_session_name("Group");
    request.add_member_id_list("user-1");
    request.add_member_id_list("user-1");
    request.add_member_id_list("user-2");
    const auto result = MakeProcessor(rpc, sessions, sink)->Process(
        "/service/friend/create_chat_session", Serialize(request));
    bite_im::ChatSessionCreateRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    ASSERT_TRUE(response.has_chat_session_info());
    EXPECT_EQ(response.chat_session_info().chat_session_id(), "group-1");
    EXPECT_EQ(sink->notifications.size(), 2U);
} // ChatCreatePreservesResponseAndDeduplicatesMembers：验证群聊完整响应不被清空且重复成员只通知一次

TEST(GatewayNotificationTest, NewMessageSkipsSenderDeduplicatesTargetsAndIgnoresSendFailure) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto sink = std::make_shared<FakeNotificationSink>();
    sink->send_result = false;
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        auto* typed = dynamic_cast<bite_im::GetTransmitTargetRsp*>(response);
        typed->set_request_id(RequestId(request));
        typed->set_success(true);
        typed->add_target_id_list("trusted-user");
        typed->add_target_id_list("peer-1");
        typed->add_target_id_list("peer-1");
        typed->mutable_message()->set_message_id("message-1");
        return SuccessfulRpc();
    };
    bite_im::NewMessageReq request;
    request.set_request_id("new-message");
    request.set_session_id("session-1");
    request.set_chat_session_id("chat-1");
    request.mutable_message()->set_message_type(bite_im::STRING);
    request.mutable_message()->mutable_string_message()->set_content("hello");
    const auto result = MakeProcessor(rpc, sessions, sink)->Process(
        "/service/message_transmit/new_message", Serialize(request));
    bite_im::NewMessageRsp response;
    ASSERT_TRUE(response.ParseFromString(result.body));
    EXPECT_TRUE(response.success());
    ASSERT_EQ(sink->notifications.size(), 1U);
    EXPECT_EQ(sink->user_ids[0], "peer-1");
    EXPECT_EQ(sink->notifications[0].notify_type(), bite_im::CHAT_MESSAGE_NOTIFY);
} // NewMessageSkipsSenderDeduplicatesTargetsAndIgnoresSendFailure：验证通知失败不回滚成功消息且发送者和重复目标被跳过

TEST(GatewayTransportTest, RealHttpServerReturnsProtobufResponse) {
    auto rpc = std::make_shared<FakeRpcCaller>();
    auto sessions = std::make_shared<FakeGatewaySession>();
    rpc->handler = [](const std::string&, const auto*,
                      const auto& request, auto* response) {
        SetBasicResponse(response, RequestId(request), true);
        return SuccessfulRpc();
    };
    const auto processor = MakeProcessor(rpc, sessions);
    const std::uint16_t port = TestPort(11);
    im::gateway::GatewayHttpServer server(processor, "127.0.0.1", port);
    ASSERT_TRUE(server.Bind());
    std::thread server_thread([&server]() {
        static_cast<void>(server.Run());
    }); // server_thread：在后台运行真实 cpp-httplib 网关供本机客户端请求
    std::this_thread::sleep_for(std::chrono::milliseconds{30});

    bite_im::UserRegisterReq request;
    request.set_request_id("http-real");
    request.set_nickname("alice");
    request.set_password("secret-value");
    httplib::Client client("127.0.0.1", static_cast<int>(port));
    const auto response = client.Post(
        "/service/user/username_register",
        Serialize(request),
        "application/x-protobuf");
    const auto wrong_content_type = client.Post(
        "/service/user/username_register",
        Serialize(request),
        "application/json");
    server.Stop();
    server_thread.join();

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 200);
    EXPECT_EQ(response->get_header_value("Content-Type"), "application/x-protobuf");
    bite_im::UserRegisterRsp protobuf_response;
    ASSERT_TRUE(protobuf_response.ParseFromString(response->body));
    EXPECT_TRUE(protobuf_response.success());

    ASSERT_TRUE(wrong_content_type);
    EXPECT_EQ(wrong_content_type->status, 200);
    bite_im::UserRegisterRsp content_type_error;
    ASSERT_TRUE(content_type_error.ParseFromString(wrong_content_type->body));
    EXPECT_FALSE(content_type_error.success());
    EXPECT_EQ(content_type_error.request_id(), "http-real");
    EXPECT_NE(content_type_error.errmsg().find("Content-Type"), std::string::npos);
} // RealHttpServerReturnsProtobufResponse：通过真实 TCP POST 验证 cpp-httplib 路由与 Protobuf 响应

TEST(GatewayTransportTest, RealWebSocketAuthenticatesAndReturnsBinaryResponse) {
    auto sessions = std::make_shared<FakeGatewaySession>();
    auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
    auto core = std::make_shared<im::gateway::GatewayWebSocketCore>(
        sessions, connections);
    auto server = std::make_shared<im::gateway::GatewayWebSocketServer>(
        core,
        connections,
        std::chrono::milliseconds{1000},
        std::chrono::milliseconds{10000});
    const std::uint16_t port = TestPort(29);
    ASSERT_TRUE(server->Prepare(port));
    std::thread server_thread([server]() {
        static_cast<void>(server->Run());
    }); // server_thread：在后台运行真实 websocketpp 网关供本机客户端鉴权
    std::this_thread::sleep_for(std::chrono::milliseconds{30});

    using Client = websocketpp::client<websocketpp::config::asio_client>;
    Client client;
    client.set_access_channels(websocketpp::log::alevel::none);
    client.set_error_channels(websocketpp::log::elevel::none);
    client.init_asio();
    std::mutex response_mutex;
    bool received = false;
    bite_im::ClientAuthenticationRsp auth_response;
    client.set_open_handler([&client](websocketpp::connection_hdl handle) {
        bite_im::ClientAuthenticationReq request;
        request.set_request_id("ws-real");
        request.set_session_id("session-1");
        websocketpp::lib::error_code error;
        client.send(handle, Serialize(request), websocketpp::frame::opcode::binary, error);
    });
    client.set_message_handler(
        [&client, &response_mutex, &received, &auth_response](
            websocketpp::connection_hdl handle,
            Client::message_ptr message) {
            std::lock_guard<std::mutex> lock(response_mutex);
            received = auth_response.ParseFromString(message->get_payload());
            websocketpp::lib::error_code error;
            client.close(handle, websocketpp::close::status::normal, "done", error);
        });
    client.set_timer(2000, [&client](const websocketpp::lib::error_code&) {
        client.stop();
    });
    websocketpp::lib::error_code connection_error;
    const auto connection = client.get_connection(
        "ws://127.0.0.1:" + std::to_string(port) + "/ws",
        connection_error);
    if (connection_error) {
        server->Stop();
        server_thread.join();
        FAIL() << connection_error.message();
        return;
    }
    client.connect(connection);
    client.run();
    server->Stop();
    server_thread.join();

    std::lock_guard<std::mutex> lock(response_mutex);
    EXPECT_TRUE(received);
    EXPECT_TRUE(auth_response.success());
    EXPECT_EQ(auth_response.request_id(), "ws-real");
} // RealWebSocketAuthenticatesAndReturnsBinaryResponse：通过真实 TCP WebSocket 验证首帧鉴权和明确二进制回包

} // namespace
