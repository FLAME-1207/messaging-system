#include "im/gateway/rpc_caller.h"

#include "im/rpc/channel.h"

#include <brpc/controller.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

#include <utility>

namespace im::gateway {

BrpcGatewayRpcCaller::BrpcGatewayRpcCaller(
    std::shared_ptr<im::rpc::ServiceManager> services,
    int timeout_ms)
    : _services(std::move(services)),
      _timeout_ms(timeout_ms) {
} // BrpcGatewayRpcCaller：保存服务信道池与网关下游 RPC 有界超时

GatewayRpcResult BrpcGatewayRpcCaller::Call(
    const std::string& service_name,
    const google::protobuf::MethodDescriptor* method,
    const google::protobuf::Message& request,
    google::protobuf::Message* response) {
    if (_services == nullptr || service_name.empty() || method == nullptr ||
        response == nullptr || _timeout_ms <= 0) {
        return {GatewayRpcStatus::transport_error, "网关 RPC 调用参数不合法"};
    }
    const auto channel = _services->choose(service_name);
    if (channel == nullptr) {
        return {GatewayRpcStatus::service_unavailable, "当前没有可用的业务服务节点"};
    }

    brpc::Controller controller;
    controller.set_timeout_ms(_timeout_ms);
    channel->CallMethod(method, &controller, &request, response, nullptr);
    if (controller.Failed()) {
        return {GatewayRpcStatus::transport_error, controller.ErrorText()};
    }
    return {GatewayRpcStatus::success, {}};
} // Call：选择一个服务节点并以有界超时同步调用指定 Protobuf RPC 方法

} // namespace im::gateway
