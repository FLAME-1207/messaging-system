#include "im/gateway/http_server.h"

#include "im/gateway/http_processor.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace im::gateway {
namespace {

bool IsProtobufContentType(const httplib::Request& request) {
    if (!request.has_header("Content-Type")) {
        return false;
    }
    std::string content_type = request.get_header_value("Content-Type");
    const auto separator = content_type.find(';');
    if (separator != std::string::npos) {
        content_type.erase(separator);
    }
    content_type.erase(
        std::remove_if(content_type.begin(), content_type.end(), [](unsigned char value) {
            return std::isspace(value) != 0;
        }),
        content_type.end());
    std::transform(
        content_type.begin(), content_type.end(), content_type.begin(),
        [](unsigned char value) { return static_cast<char>(std::tolower(value)); });
    return content_type == "application/x-protobuf";
} // IsProtobufContentType：按 HTTP 媒体类型规则校验 Protobuf POST 正文并容忍大小写和参数

} // namespace

GatewayHttpServer::GatewayHttpServer(
    std::shared_ptr<GatewayHttpProcessor> processor,
    std::string host,
    std::uint16_t port)
    : _processor(std::move(processor)),
      _host(std::move(host)),
      _port(port) {
    _server.set_payload_max_length(16U * 1024U * 1024U);
    RegisterRoutes();
} // GatewayHttpServer：保存监听参数并注册课程固定的 28 条 POST 路由

void GatewayHttpServer::RegisterRoutes() {
    for (const auto& route : GatewayRoutes()) {
        _server.Post(route.path, [this, path = route.path](
            const httplib::Request& request,
            httplib::Response& response) {
            if (_processor == nullptr) {
                response.status = 500;
                response.set_content("网关处理器不可用", "text/plain; charset=utf-8");
                return;
            }
            const auto result = IsProtobufContentType(request)
                ? _processor->Process(path, request.body)
                : _processor->Reject(
                    path, request.body, "Content-Type 必须为 application/x-protobuf");
            response.status = result.status_code;
            response.set_content(result.body, result.content_type);
        });
    }
} // RegisterRoutes：把路由表逐项绑定到统一 Protobuf 请求处理器

bool GatewayHttpServer::Bind() {
    if (_bound || _host.empty() || _port == 0) {
        return false;
    }
    _bound = _server.bind_to_port(_host, static_cast<int>(_port));
    return _bound;
} // Bind：在启动事件循环前同步绑定 HTTP 地址以便尽早报告端口错误

bool GatewayHttpServer::Run() {
    if (!_bound) {
        return false;
    }
    return _server.listen_after_bind();
} // Run：在已绑定套接字上阻塞运行 cpp-httplib 请求循环

void GatewayHttpServer::Stop() {
    _server.stop();
} // Stop：请求 cpp-httplib 停止接收并唤醒阻塞运行线程

} // namespace im::gateway
