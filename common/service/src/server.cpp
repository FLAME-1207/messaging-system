#include "im/service/server.h"

#include "im/etcd/registry.h"
#include "im/logging/logger.h"

#include <brpc/server.h>
#include <google/protobuf/service.h>

#include <cstdlib>
#include <utility>

namespace im::service {

Server::Server(std::shared_ptr<brpc::Server> rpc_server,
               std::shared_ptr<im::etcd::Registry> registry)
    : _rpc_server(std::move(rpc_server)),
      _registry(std::move(registry)) {
} // Server：保存 brpc Server 与 Etcd 注册客户端的共享所有权

Server::~Server() {
    Stop();
} // ~Server：停止 brpc Server，随后成员析构（Registry 析构撤销 Etcd 注册租约）

void Server::Start() {
    _rpc_server->RunUntilAskedToQuit();
} // Start：阻塞运行 brpc Server，直到进程收到退出信号后返回

void Server::Stop() {
    if (_rpc_server != nullptr) {
        _rpc_server->Stop(0);
        _rpc_server->Join();
    }
} // Stop：停止 brpc Server 并等待所有工作线程退出

void ServerBuilder::make_rpc_server(google::protobuf::Service* service,
                                    std::uint16_t port,
                                    std::int32_t timeout,
                                    std::uint8_t num_threads) {
    if (service == nullptr) {
        IM_LOG_ERROR("未设置 RPC 服务实现，中止启动");
        std::abort();
    }
    _rpc_server = std::make_shared<brpc::Server>();
    const int add_result =
        _rpc_server->AddService(service, brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
    if (add_result != 0) {
        IM_LOG_ERROR("添加 RPC 服务失败，中止启动");
        std::abort();
    }
    brpc::ServerOptions options;
    options.idle_timeout_sec = timeout;
    options.num_threads = num_threads;
    const int start_result = _rpc_server->Start(port, &options);
    if (start_result != 0) {
        IM_LOG_ERROR("RPC 服务启动失败，中止启动");
        std::abort();
    }
} // make_rpc_server：创建 brpc Server，注册 RPC 服务并绑定监听端口，任一环节失败即终止进程

void ServerBuilder::make_registry_object(const std::string& reg_host,
                                         const std::string& service_name,
                                         const std::string& access_host) {
    _registry = std::make_shared<im::etcd::Registry>(reg_host);
    if (!_registry->Register(service_name, access_host)) {
        IM_LOG_ERROR("服务注册到 Etcd 失败，中止启动");
        std::abort();
    }
} // make_registry_object：创建 Etcd 注册客户端，并把服务 key 注册为本实例访问地址，注册失败即终止进程

Server::ptr ServerBuilder::build() {
    if (_rpc_server == nullptr || _registry == nullptr) {
        return nullptr;
    }
    return std::make_shared<Server>(_rpc_server, _registry);
} // build：校验 RPC Server 与 Etcd 注册客户端均已构造，完整时组装出 Server，缺模块返回空指针

} // namespace im::service
