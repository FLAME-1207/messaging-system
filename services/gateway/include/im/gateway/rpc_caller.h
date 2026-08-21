#pragma once

#include <memory>
#include <string>

namespace google::protobuf {
class Message;
class MethodDescriptor;
} // namespace google::protobuf

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::gateway {

enum class GatewayRpcStatus {
    success,
    service_unavailable,
    transport_error,
};

struct GatewayRpcResult {
    GatewayRpcStatus status{GatewayRpcStatus::transport_error};
    std::string error_message;
};

class GatewayRpcCaller {
public:
    virtual ~GatewayRpcCaller() = default; // ~GatewayRpcCaller：通过接口安全释放可替换 RPC 调用器

    virtual GatewayRpcResult Call(
        const std::string& service_name,
        const google::protobuf::MethodDescriptor* method,
        const google::protobuf::Message& request,
        google::protobuf::Message* response) = 0;
};

class BrpcGatewayRpcCaller final : public GatewayRpcCaller {
public:
    BrpcGatewayRpcCaller(
        std::shared_ptr<im::rpc::ServiceManager> services,
        int timeout_ms);

    GatewayRpcResult Call(
        const std::string& service_name,
        const google::protobuf::MethodDescriptor* method,
        const google::protobuf::Message& request,
        google::protobuf::Message* response) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _services;
    int _timeout_ms;
};

} // namespace im::gateway
