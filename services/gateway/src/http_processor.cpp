#include "im/gateway/http_processor.h"

#include "file.pb.h"
#include "friend.pb.h"
#include "message.pb.h"
#include "speech.pb.h"
#include "transmite.pb.h"
#include "user.pb.h"

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>

namespace im::gateway {
namespace {

template <typename Response>
GatewayHttpResult SerializeResponse(const Response& response) {
    GatewayHttpResult result;
    response.SerializeToString(&result.body);
    return result;
} // SerializeResponse：把指定业务 Protobuf 响应编码为 2A HTTP 200 正文

template <typename Response>
GatewayHttpResult BuildErrorResponse(
    const std::string& request_id,
    const std::string& error_message) {
    Response response;
    if (!request_id.empty()) {
        response.set_request_id(request_id);
    }
    response.set_success(false);
    response.set_errmsg(error_message);
    return SerializeResponse(response);
} // BuildErrorResponse：构造保留请求 ID 的课程兼容 Protobuf 错误响应

const google::protobuf::MethodDescriptor* FindMethod(
    const google::protobuf::ServiceDescriptor* service,
    const std::string& method_name) {
    return service == nullptr ? nullptr : service->FindMethodByName(method_name);
} // FindMethod：按服务描述符和方法名定位供通用 RPC 调用器使用的方法

const google::protobuf::ServiceDescriptor* ServiceDescriptorFor(
    GatewayServiceKind service) {
    switch (service) {
    case GatewayServiceKind::user:
        return bite_im::UserService::descriptor();
    case GatewayServiceKind::friend_service:
        return bite_im::FriendService::descriptor();
    case GatewayServiceKind::message_storage:
        return bite_im::MsgStorageService::descriptor();
    case GatewayServiceKind::message_transmit:
        return bite_im::MsgTransmitService::descriptor();
    case GatewayServiceKind::file:
        return bite_im::FileService::descriptor();
    case GatewayServiceKind::speech:
        return bite_im::SpeechService::descriptor();
    }
    return nullptr;
} // ServiceDescriptorFor：把路由服务种类转换为生成的 Protobuf 服务描述符

std::string ReadRequestId(const google::protobuf::Message& request) {
    const auto* field = request.GetDescriptor()->FindFieldByName("request_id");
    if (field == nullptr ||
        field->cpp_type() != google::protobuf::FieldDescriptor::CPPTYPE_STRING) {
        return {};
    }
    return request.GetReflection()->GetString(request, field);
} // ReadRequestId：用反射从任意网关请求中尽力提取请求 ID

bool SetErrorFields(
    google::protobuf::Message* response,
    const std::string& request_id,
    const std::string& error_message) {
    if (response == nullptr) {
        return false;
    }
    const auto* descriptor = response->GetDescriptor();
    auto* reflection = response->GetReflection();
    const auto* request_id_field = descriptor->FindFieldByName("request_id");
    const auto* success_field = descriptor->FindFieldByName("success");
    const auto* error_field = descriptor->FindFieldByName("errmsg");
    if (request_id_field == nullptr || success_field == nullptr ||
        error_field == nullptr) {
        return false;
    }
    reflection->SetString(response, request_id_field, request_id);
    reflection->SetBool(response, success_field, false);
    reflection->SetString(response, error_field, error_message);
    return true;
} // SetErrorFields：用共有字段向动态业务响应写入 2A 错误信息

} // namespace

const std::vector<GatewayRoute>& GatewayRoutes() {
    static const std::vector<GatewayRoute> routes{
        {"/service/user/get_phone_verify_code", GatewayServiceKind::user,
         GatewayRouteAccess::public_route, "GetPhoneVerifyCode"},
        {"/service/user/username_register", GatewayServiceKind::user,
         GatewayRouteAccess::public_route, "UserRegister"},
        {"/service/user/username_login", GatewayServiceKind::user,
         GatewayRouteAccess::public_route, "UserLogin"},
        {"/service/user/phone_register", GatewayServiceKind::user,
         GatewayRouteAccess::public_route, "PhoneRegister"},
        {"/service/user/phone_login", GatewayServiceKind::user,
         GatewayRouteAccess::public_route, "PhoneLogin"},
        {"/service/user/get_user_info", GatewayServiceKind::user,
         GatewayRouteAccess::authenticated, "GetUserInfo"},
        {"/service/user/set_avatar", GatewayServiceKind::user,
         GatewayRouteAccess::authenticated, "SetUserAvatar"},
        {"/service/user/set_nickname", GatewayServiceKind::user,
         GatewayRouteAccess::authenticated, "SetUserNickname"},
        {"/service/user/set_description", GatewayServiceKind::user,
         GatewayRouteAccess::authenticated, "SetUserDescription"},
        {"/service/user/set_phone", GatewayServiceKind::user,
         GatewayRouteAccess::authenticated, "SetUserPhoneNumber"},
        {"/service/friend/get_friend_list", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "GetFriendList"},
        {"/service/friend/add_friend_apply", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "FriendAdd"},
        {"/service/friend/add_friend_process", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "FriendAddProcess"},
        {"/service/friend/remove_friend", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "FriendRemove"},
        {"/service/friend/search_friend", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "FriendSearch"},
        {"/service/friend/get_pending_friend_events", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "GetPendingFriendEventList"},
        {"/service/friend/get_chat_session_list", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "GetChatSessionList"},
        {"/service/friend/create_chat_session", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "ChatSessionCreate"},
        {"/service/friend/get_chat_session_member", GatewayServiceKind::friend_service,
         GatewayRouteAccess::authenticated, "GetChatSessionMember"},
        {"/service/message_storage/get_history", GatewayServiceKind::message_storage,
         GatewayRouteAccess::authenticated, "GetHistoryMsg"},
        {"/service/message_storage/get_recent", GatewayServiceKind::message_storage,
         GatewayRouteAccess::authenticated, "GetRecentMsg"},
        {"/service/message_storage/search_history", GatewayServiceKind::message_storage,
         GatewayRouteAccess::authenticated, "MsgSearch"},
        {"/service/message_transmit/new_message", GatewayServiceKind::message_transmit,
         GatewayRouteAccess::authenticated, "GetTransmitTarget"},
        {"/service/file/get_single_file", GatewayServiceKind::file,
         GatewayRouteAccess::authenticated, "GetSingleFile"},
        {"/service/file/get_multi_file", GatewayServiceKind::file,
         GatewayRouteAccess::authenticated, "GetMultiFile"},
        {"/service/file/put_single_file", GatewayServiceKind::file,
         GatewayRouteAccess::authenticated, "PutSingleFile"},
        {"/service/file/put_multi_file", GatewayServiceKind::file,
         GatewayRouteAccess::authenticated, "PutMultiFile"},
        {"/service/speech/recognition", GatewayServiceKind::speech,
         GatewayRouteAccess::authenticated, "SpeechRecognition"},
    };
    return routes;
} // GatewayRoutes：返回课程实际注册的 28 条路由及其服务、鉴权和 RPC 元数据

GatewayHttpProcessor::GatewayHttpProcessor(
    std::shared_ptr<GatewayRpcCaller> rpc,
    std::shared_ptr<GatewaySession> sessions,
    std::shared_ptr<NotificationSink> notifications,
    GatewayServiceNames service_names)
    : _rpc(std::move(rpc)),
      _sessions(std::move(sessions)),
      _notifications(std::move(notifications)),
      _service_names(std::move(service_names)) {
} // GatewayHttpProcessor：注入 RPC、Session、通知与六个服务名称供路由处理复用

GatewayHttpResult GatewayHttpProcessor::Reject(
    const std::string& path,
    const std::string& body,
    const std::string& error_message) {
    const auto& routes = GatewayRoutes();
    const auto route = std::find_if(
        routes.begin(), routes.end(), [&path](const GatewayRoute& candidate) {
            return candidate.path == path;
        });
    if (route == routes.end()) {
        return {404, "text/plain; charset=utf-8", "未找到网关路由"};
    }
    const auto* method = FindMethod(
        ServiceDescriptorFor(route->service), route->rpc_method);
    if (method == nullptr) {
        return {200, "application/x-protobuf", {}};
    }
    const auto* request_prototype =
        google::protobuf::MessageFactory::generated_factory()->GetPrototype(
            method->input_type());
    const auto* response_descriptor = path == "/service/message_transmit/new_message"
        ? bite_im::NewMessageRsp::descriptor()
        : method->output_type();
    const auto* response_prototype =
        google::protobuf::MessageFactory::generated_factory()->GetPrototype(
            response_descriptor);
    if (request_prototype == nullptr || response_prototype == nullptr) {
        return {200, "application/x-protobuf", {}};
    }
    auto request = std::unique_ptr<google::protobuf::Message>(request_prototype->New());
    auto response = std::unique_ptr<google::protobuf::Message>(response_prototype->New());
    std::string request_id;
    if (request->ParseFromString(body)) {
        request_id = ReadRequestId(*request);
    }
    if (!SetErrorFields(response.get(), request_id, error_message)) {
        return {200, "application/x-protobuf", {}};
    }
    GatewayHttpResult result;
    response->SerializeToString(&result.body);
    return result;
} // Reject：在已知路由上动态构造保留可解析请求 ID 的 2A Protobuf 错误响应

bool GatewayHttpProcessor::ResolveIdentity(
    const std::string& session_id,
    std::string* user_id,
    std::string* error_message) {
    if (user_id == nullptr || error_message == nullptr ||
        session_id.empty() || _sessions == nullptr) {
        if (error_message != nullptr) {
            *error_message = "登录会话参数不完整";
        }
        return false;
    }
    const auto lookup = _sessions->Lookup(session_id);
    if (lookup.status == GatewaySessionStatus::found && !lookup.user_id.empty()) {
        *user_id = lookup.user_id;
        return true;
    }
    *error_message = lookup.status == GatewaySessionStatus::not_found
        ? "登录会话不存在"
        : "登录会话存储暂不可用";
    return false;
} // ResolveIdentity：把 Session 三态转换成可信用户 ID 或稳定网关错误

template <bool Authenticated, typename Request, typename Response>
GatewayHttpResult GatewayHttpProcessor::Forward(
    const std::string& body,
    const std::string& service_name,
    const google::protobuf::ServiceDescriptor* service,
    const std::string& method_name) {
    Request request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<Response>({}, "请求正文无法解析");
    }

    if constexpr (Authenticated) {
        std::string user_id;
        std::string error_message;
        if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
            return BuildErrorResponse<Response>(request.request_id(), error_message);
        }
        request.set_user_id(user_id);
    }

    Response response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<Response>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        service_name,
        FindMethod(service, method_name),
        request,
        &response);
    if (result.status == GatewayRpcStatus::service_unavailable) {
        return BuildErrorResponse<Response>(request.request_id(), "当前没有可用的业务服务节点");
    }
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<Response>(request.request_id(), "业务服务 RPC 调用失败");
    }
    return SerializeResponse(response);
} // Forward：解析请求、按需覆盖可信身份并把同步 RPC 结果转换为 2A HTTP 响应

bool GatewayHttpProcessor::ReadUserInfo(
    const std::string& request_id,
    const std::string& user_id,
    bite_im::UserInfo* user_info) {
    if (_rpc == nullptr || user_info == nullptr || user_id.empty()) {
        return false;
    }
    bite_im::GetUserInfoReq request;
    request.set_request_id(request_id);
    request.set_user_id(user_id);
    bite_im::GetUserInfoRsp response;
    const auto result = _rpc->Call(
        _service_names.user,
        FindMethod(bite_im::UserService::descriptor(), "GetUserInfo"),
        request,
        &response);
    if (result.status != GatewayRpcStatus::success || !response.success()) {
        return false;
    }
    user_info->CopyFrom(response.user_info());
    return true;
} // ReadUserInfo：通过用户服务尽力补充好友通知需要的可信用户资料

GatewayHttpResult GatewayHttpProcessor::ProcessFriendAdd(const std::string& body) {
    bite_im::FriendAddReq request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<bite_im::FriendAddRsp>({}, "请求正文无法解析");
    }
    std::string user_id;
    std::string error_message;
    if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
        return BuildErrorResponse<bite_im::FriendAddRsp>(request.request_id(), error_message);
    }
    request.set_user_id(user_id);
    bite_im::FriendAddRsp response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<bite_im::FriendAddRsp>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        _service_names.friend_service,
        FindMethod(bite_im::FriendService::descriptor(), "FriendAdd"),
        request,
        &response);
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<bite_im::FriendAddRsp>(request.request_id(),
            result.status == GatewayRpcStatus::service_unavailable
                ? "当前没有可用的业务服务节点"
                : "业务服务 RPC 调用失败");
    }
    if (response.success() && _notifications != nullptr) {
        bite_im::UserInfo applicant;
        if (ReadUserInfo(request.request_id(), user_id, &applicant)) {
            bite_im::NotifyMessage notification;
            if (!response.notify_event_id().empty()) {
                notification.set_notify_event_id(response.notify_event_id());
            }
            notification.set_notify_type(bite_im::FRIEND_ADD_APPLY_NOTIFY);
            notification.mutable_friend_add_apply()->mutable_user_info()->CopyFrom(applicant);
            static_cast<void>(_notifications->Send(request.respondent_id(), notification));
        }
    }
    return SerializeResponse(response);
} // ProcessFriendAdd：转发好友申请并向在线被申请人尽力推送申请人资料

GatewayHttpResult GatewayHttpProcessor::ProcessFriendAddProcess(
    const std::string& body) {
    bite_im::FriendAddProcessReq request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<bite_im::FriendAddProcessRsp>({}, "请求正文无法解析");
    }
    std::string user_id;
    std::string error_message;
    if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
        return BuildErrorResponse<bite_im::FriendAddProcessRsp>(request.request_id(), error_message);
    }
    request.set_user_id(user_id);
    bite_im::FriendAddProcessRsp response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<bite_im::FriendAddProcessRsp>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        _service_names.friend_service,
        FindMethod(bite_im::FriendService::descriptor(), "FriendAddProcess"),
        request,
        &response);
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<bite_im::FriendAddProcessRsp>(request.request_id(),
            result.status == GatewayRpcStatus::service_unavailable
                ? "当前没有可用的业务服务节点"
                : "业务服务 RPC 调用失败");
    }
    if (!response.success() || _notifications == nullptr) {
        return SerializeResponse(response);
    }

    bite_im::UserInfo processor;
    const bool has_processor = ReadUserInfo(request.request_id(), user_id, &processor);
    if (has_processor) {
        bite_im::NotifyMessage processed;
        if (!request.notify_event_id().empty()) {
            processed.set_notify_event_id(request.notify_event_id());
        }
        processed.set_notify_type(bite_im::FRIEND_ADD_PROCESS_NOTIFY);
        processed.mutable_friend_process_result()->set_agree(request.agree());
        processed.mutable_friend_process_result()->mutable_user_info()->CopyFrom(processor);
        static_cast<void>(_notifications->Send(request.apply_user_id(), processed));
    }

    if (request.agree() && response.has_new_session_id()) {
        bite_im::UserInfo applicant;
        const bool has_applicant = ReadUserInfo(
            request.request_id(), request.apply_user_id(), &applicant);
        if (has_processor) {
            bite_im::NotifyMessage applicant_session;
            applicant_session.set_notify_type(bite_im::CHAT_SESSION_CREATE_NOTIFY);
            auto* info = applicant_session.mutable_new_chat_session_info()
                ->mutable_chat_session_info();
            info->set_single_chat_friend_id(user_id);
            info->set_chat_session_id(response.new_session_id());
            info->set_chat_session_name(processor.nickname());
            info->set_avatar(processor.avatar());
            static_cast<void>(_notifications->Send(
                request.apply_user_id(), applicant_session));
        }
        if (has_applicant) {
            bite_im::NotifyMessage processor_session;
            processor_session.set_notify_type(bite_im::CHAT_SESSION_CREATE_NOTIFY);
            auto* info = processor_session.mutable_new_chat_session_info()
                ->mutable_chat_session_info();
            info->set_single_chat_friend_id(request.apply_user_id());
            info->set_chat_session_id(response.new_session_id());
            info->set_chat_session_name(applicant.nickname());
            info->set_avatar(applicant.avatar());
            static_cast<void>(_notifications->Send(user_id, processor_session));
        }
    }
    return SerializeResponse(response);
} // ProcessFriendAddProcess：转发申请处理并尽力推送处理结果和双方单聊会话

GatewayHttpResult GatewayHttpProcessor::ProcessFriendRemove(const std::string& body) {
    bite_im::FriendRemoveReq request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<bite_im::FriendRemoveRsp>({}, "请求正文无法解析");
    }
    std::string user_id;
    std::string error_message;
    if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
        return BuildErrorResponse<bite_im::FriendRemoveRsp>(request.request_id(), error_message);
    }
    request.set_user_id(user_id);
    bite_im::FriendRemoveRsp response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<bite_im::FriendRemoveRsp>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        _service_names.friend_service,
        FindMethod(bite_im::FriendService::descriptor(), "FriendRemove"),
        request,
        &response);
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<bite_im::FriendRemoveRsp>(request.request_id(),
            result.status == GatewayRpcStatus::service_unavailable
                ? "当前没有可用的业务服务节点"
                : "业务服务 RPC 调用失败");
    }
    if (response.success() && _notifications != nullptr) {
        bite_im::NotifyMessage notification;
        notification.set_notify_type(bite_im::FRIEND_REMOVE_NOTIFY);
        notification.mutable_friend_remove()->set_user_id(user_id);
        static_cast<void>(_notifications->Send(request.peer_id(), notification));
    }
    return SerializeResponse(response);
} // ProcessFriendRemove：转发好友删除并向在线被删除方尽力推送删除者身份

GatewayHttpResult GatewayHttpProcessor::ProcessChatSessionCreate(
    const std::string& body) {
    bite_im::ChatSessionCreateReq request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<bite_im::ChatSessionCreateRsp>({}, "请求正文无法解析");
    }
    std::string user_id;
    std::string error_message;
    if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
        return BuildErrorResponse<bite_im::ChatSessionCreateRsp>(request.request_id(), error_message);
    }
    request.set_user_id(user_id);
    bite_im::ChatSessionCreateRsp response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<bite_im::ChatSessionCreateRsp>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        _service_names.friend_service,
        FindMethod(bite_im::FriendService::descriptor(), "ChatSessionCreate"),
        request,
        &response);
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<bite_im::ChatSessionCreateRsp>(request.request_id(),
            result.status == GatewayRpcStatus::service_unavailable
                ? "当前没有可用的业务服务节点"
                : "业务服务 RPC 调用失败");
    }
    if (response.success() && response.has_chat_session_info() &&
        _notifications != nullptr) {
        std::unordered_set<std::string> notified;
        for (const auto& member_id : request.member_id_list()) {
            if (member_id.empty() || !notified.insert(member_id).second) {
                continue;
            }
            bite_im::NotifyMessage notification;
            notification.set_notify_type(bite_im::CHAT_SESSION_CREATE_NOTIFY);
            notification.mutable_new_chat_session_info()
                ->mutable_chat_session_info()
                ->CopyFrom(response.chat_session_info());
            static_cast<void>(_notifications->Send(member_id, notification));
        }
    }
    return SerializeResponse(response);
} // ProcessChatSessionCreate：转发群聊创建、保留完整响应并向去重成员尽力通知

GatewayHttpResult GatewayHttpProcessor::ProcessNewMessage(const std::string& body) {
    bite_im::NewMessageReq request;
    if (!request.ParseFromString(body)) {
        return BuildErrorResponse<bite_im::NewMessageRsp>({}, "请求正文无法解析");
    }
    std::string user_id;
    std::string error_message;
    if (!ResolveIdentity(request.session_id(), &user_id, &error_message)) {
        return BuildErrorResponse<bite_im::NewMessageRsp>(request.request_id(), error_message);
    }
    request.set_user_id(user_id);
    bite_im::GetTransmitTargetRsp transmit_response;
    if (_rpc == nullptr) {
        return BuildErrorResponse<bite_im::NewMessageRsp>(request.request_id(), "网关 RPC 调用器不可用");
    }
    const auto result = _rpc->Call(
        _service_names.message_transmit,
        FindMethod(bite_im::MsgTransmitService::descriptor(), "GetTransmitTarget"),
        request,
        &transmit_response);
    if (result.status != GatewayRpcStatus::success) {
        return BuildErrorResponse<bite_im::NewMessageRsp>(request.request_id(),
            result.status == GatewayRpcStatus::service_unavailable
                ? "当前没有可用的业务服务节点"
                : "业务服务 RPC 调用失败");
    }

    bite_im::NewMessageRsp response;
    response.set_request_id(request.request_id());
    response.set_success(transmit_response.success());
    response.set_errmsg(transmit_response.errmsg());
    if (transmit_response.success() && _notifications != nullptr) {
        std::unordered_set<std::string> notified;
        for (const auto& target_id : transmit_response.target_id_list()) {
            if (target_id.empty() || target_id == user_id ||
                !notified.insert(target_id).second) {
                continue;
            }
            bite_im::NotifyMessage notification;
            notification.set_notify_type(bite_im::CHAT_MESSAGE_NOTIFY);
            notification.mutable_new_message_info()->mutable_message_info()->CopyFrom(
                transmit_response.message());
            static_cast<void>(_notifications->Send(target_id, notification));
        }
    }
    return SerializeResponse(response);
} // ProcessNewMessage：转发新消息、映射公开响应并向去重在线目标尽力推送完整消息

GatewayHttpResult GatewayHttpProcessor::Process(
    const std::string& path,
    const std::string& body) {
    if (path == "/service/user/get_phone_verify_code") {
        return Forward<false, bite_im::PhoneVerifyCodeReq, bite_im::PhoneVerifyCodeRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "GetPhoneVerifyCode");
    }
    if (path == "/service/user/username_register") {
        return Forward<false, bite_im::UserRegisterReq, bite_im::UserRegisterRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "UserRegister");
    }
    if (path == "/service/user/username_login") {
        return Forward<false, bite_im::UserLoginReq, bite_im::UserLoginRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "UserLogin");
    }
    if (path == "/service/user/phone_register") {
        return Forward<false, bite_im::PhoneRegisterReq, bite_im::PhoneRegisterRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "PhoneRegister");
    }
    if (path == "/service/user/phone_login") {
        return Forward<false, bite_im::PhoneLoginReq, bite_im::PhoneLoginRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "PhoneLogin");
    }
    if (path == "/service/user/get_user_info") {
        return Forward<true, bite_im::GetUserInfoReq, bite_im::GetUserInfoRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "GetUserInfo");
    }
    if (path == "/service/user/set_avatar") {
        return Forward<true, bite_im::SetUserAvatarReq, bite_im::SetUserAvatarRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "SetUserAvatar");
    }
    if (path == "/service/user/set_nickname") {
        return Forward<true, bite_im::SetUserNicknameReq, bite_im::SetUserNicknameRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "SetUserNickname");
    }
    if (path == "/service/user/set_description") {
        return Forward<true, bite_im::SetUserDescriptionReq, bite_im::SetUserDescriptionRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "SetUserDescription");
    }
    if (path == "/service/user/set_phone") {
        return Forward<true, bite_im::SetUserPhoneNumberReq, bite_im::SetUserPhoneNumberRsp>(
            body, _service_names.user, bite_im::UserService::descriptor(), "SetUserPhoneNumber");
    }
    if (path == "/service/friend/get_friend_list") {
        return Forward<true, bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
            body, _service_names.friend_service, bite_im::FriendService::descriptor(), "GetFriendList");
    }
    if (path == "/service/friend/add_friend_apply") {
        return ProcessFriendAdd(body);
    }
    if (path == "/service/friend/add_friend_process") {
        return ProcessFriendAddProcess(body);
    }
    if (path == "/service/friend/remove_friend") {
        return ProcessFriendRemove(body);
    }
    if (path == "/service/friend/search_friend") {
        return Forward<true, bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
            body, _service_names.friend_service, bite_im::FriendService::descriptor(), "FriendSearch");
    }
    if (path == "/service/friend/get_pending_friend_events") {
        return Forward<true, bite_im::GetPendingFriendEventListReq,
            bite_im::GetPendingFriendEventListRsp>(body, _service_names.friend_service,
            bite_im::FriendService::descriptor(), "GetPendingFriendEventList");
    }
    if (path == "/service/friend/get_chat_session_list") {
        return Forward<true, bite_im::GetChatSessionListReq, bite_im::GetChatSessionListRsp>(
            body, _service_names.friend_service, bite_im::FriendService::descriptor(),
            "GetChatSessionList");
    }
    if (path == "/service/friend/create_chat_session") {
        return ProcessChatSessionCreate(body);
    }
    if (path == "/service/friend/get_chat_session_member") {
        return Forward<true, bite_im::GetChatSessionMemberReq,
            bite_im::GetChatSessionMemberRsp>(body, _service_names.friend_service,
            bite_im::FriendService::descriptor(), "GetChatSessionMember");
    }
    if (path == "/service/message_storage/get_history") {
        return Forward<true, bite_im::GetHistoryMsgReq, bite_im::GetHistoryMsgRsp>(
            body, _service_names.message_storage, bite_im::MsgStorageService::descriptor(),
            "GetHistoryMsg");
    }
    if (path == "/service/message_storage/get_recent") {
        return Forward<true, bite_im::GetRecentMsgReq, bite_im::GetRecentMsgRsp>(
            body, _service_names.message_storage, bite_im::MsgStorageService::descriptor(),
            "GetRecentMsg");
    }
    if (path == "/service/message_storage/search_history") {
        return Forward<true, bite_im::MsgSearchReq, bite_im::MsgSearchRsp>(
            body, _service_names.message_storage, bite_im::MsgStorageService::descriptor(),
            "MsgSearch");
    }
    if (path == "/service/message_transmit/new_message") {
        return ProcessNewMessage(body);
    }
    if (path == "/service/file/get_single_file") {
        return Forward<true, bite_im::GetSingleFileReq, bite_im::GetSingleFileRsp>(
            body, _service_names.file, bite_im::FileService::descriptor(), "GetSingleFile");
    }
    if (path == "/service/file/get_multi_file") {
        return Forward<true, bite_im::GetMultiFileReq, bite_im::GetMultiFileRsp>(
            body, _service_names.file, bite_im::FileService::descriptor(), "GetMultiFile");
    }
    if (path == "/service/file/put_single_file") {
        return Forward<true, bite_im::PutSingleFileReq, bite_im::PutSingleFileRsp>(
            body, _service_names.file, bite_im::FileService::descriptor(), "PutSingleFile");
    }
    if (path == "/service/file/put_multi_file") {
        return Forward<true, bite_im::PutMultiFileReq, bite_im::PutMultiFileRsp>(
            body, _service_names.file, bite_im::FileService::descriptor(), "PutMultiFile");
    }
    if (path == "/service/speech/recognition") {
        return Forward<true, bite_im::SpeechRecognitionReq, bite_im::SpeechRecognitionRsp>(
            body, _service_names.speech, bite_im::SpeechService::descriptor(), "SpeechRecognition");
    }
    return {404, "text/plain; charset=utf-8", "未找到网关路由"};
} // Process：按课程固定路径选择对应请求、响应、鉴权规则和业务 RPC

} // namespace im::gateway
