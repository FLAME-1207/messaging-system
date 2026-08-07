#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace google {
namespace protobuf {
class Service;
} // namespace protobuf
} // namespace google

namespace brpc {
class Server;
} // namespace brpc

namespace im::etcd {
class Registry;
} // namespace im::etcd

namespace im::service {

// Server：持有 brpc Server 与 Etcd 注册客户端；Start 阻塞运行、Stop 停止、析构自动撤销注册租约
class Server {
public:
    using ptr = std::shared_ptr<Server>;

    Server(std::shared_ptr<brpc::Server> rpc_server,
           std::shared_ptr<im::etcd::Registry> registry);
    ~Server();

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Start：阻塞运行 brpc Server，直到进程收到退出信号后返回
    void Start();

    // Stop：停止 brpc Server 并等待工作线程退出，供测试与优雅退出使用
    void Stop();

private:
    std::shared_ptr<brpc::Server> _rpc_server;
    std::shared_ptr<im::etcd::Registry> _registry;
};

// ServerBuilder：统一服务组装器，先注册 RPC 与 Etcd，build 校验完整性后产出 Server
class ServerBuilder {
public:
    ServerBuilder() = default;
    ~ServerBuilder() = default;

    ServerBuilder(const ServerBuilder&) = delete;
    ServerBuilder& operator=(const ServerBuilder&) = delete;

    // make_rpc_server：创建 brpc Server，注册 RPC 服务并绑定监听端口，任一环节失败即终止进程
    void make_rpc_server(google::protobuf::Service* service,
                         std::uint16_t port,
                         std::int32_t timeout,
                         std::uint8_t num_threads);

    // make_registry_object：创建 Etcd 注册客户端，并把服务 key 注册为本实例访问地址，注册失败即终止进程
    void make_registry_object(const std::string& reg_host,
                              const std::string& service_name,
                              const std::string& access_host);

    // build：校验 RPC Server 与 Etcd 注册客户端均已构造，完整时组装出 Server，缺模块返回空指针
    Server::ptr build();

private:
    std::shared_ptr<brpc::Server> _rpc_server;
    std::shared_ptr<im::etcd::Registry> _registry;
};

} // namespace im::service
