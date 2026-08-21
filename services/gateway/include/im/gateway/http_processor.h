#pragma once

#include "im/gateway/gateway_session.h"
#include "im/gateway/notification_sink.h"
#include "im/gateway/rpc_caller.h"

#include "base.pb.h"

#include <memory>
#include <string>
#include <vector>

namespace google::protobuf {
class ServiceDescriptor;
} // namespace google::protobuf

namespace im::gateway {

enum class GatewayServiceKind {
    user,
    friend_service,
    message_storage,
    message_transmit,
    file,
    speech,
};

enum class GatewayRouteAccess {
    public_route,
    authenticated,
};

struct GatewayRoute {
    std::string path;
    GatewayServiceKind service;
    GatewayRouteAccess access;
    std::string rpc_method;
};

struct GatewayServiceNames {
    std::string user{"/service/user_service"};
    std::string friend_service{"/service/friend_service"};
    std::string message_storage{"/service/message_service"};
    std::string message_transmit{"/service/transmite_service"};
    std::string file{"/service/file_service"};
    std::string speech{"/service/speech_service"};
};

struct GatewayHttpResult {
    int status_code{200};
    std::string content_type{"application/x-protobuf"};
    std::string body;
};

const std::vector<GatewayRoute>& GatewayRoutes();

class GatewayHttpProcessor {
public:
    GatewayHttpProcessor(
        std::shared_ptr<GatewayRpcCaller> rpc,
        std::shared_ptr<GatewaySession> sessions,
        std::shared_ptr<NotificationSink> notifications,
        GatewayServiceNames service_names = {});

    GatewayHttpResult Process(
        const std::string& path,
        const std::string& body);
    GatewayHttpResult Reject(
        const std::string& path,
        const std::string& body,
        const std::string& error_message);

private:
    template <bool Authenticated, typename Request, typename Response>
    GatewayHttpResult Forward(
        const std::string& body,
        const std::string& service_name,
        const google::protobuf::ServiceDescriptor* service,
        const std::string& method_name);

    GatewayHttpResult ProcessFriendAdd(const std::string& body);
    GatewayHttpResult ProcessFriendAddProcess(const std::string& body);
    GatewayHttpResult ProcessFriendRemove(const std::string& body);
    GatewayHttpResult ProcessChatSessionCreate(const std::string& body);
    GatewayHttpResult ProcessNewMessage(const std::string& body);
    bool ResolveIdentity(
        const std::string& session_id,
        std::string* user_id,
        std::string* error_message);
    bool ReadUserInfo(
        const std::string& request_id,
        const std::string& user_id,
        bite_im::UserInfo* user_info);

    std::shared_ptr<GatewayRpcCaller> _rpc;
    std::shared_ptr<GatewaySession> _sessions;
    std::shared_ptr<NotificationSink> _notifications;
    GatewayServiceNames _service_names;
};

} // namespace im::gateway
