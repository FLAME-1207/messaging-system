#include "im/config/rpc_server_config.h"
#include "im/logging/logger.h"
#include "im/user/in_memory_user_repository.h"
#include "im/user/user_service_impl.h"

#include <brpc/server.h>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

namespace {

bool InitializeUserServiceLogging() {
    im::logging::LoggerConfig config;
    config.name = "user-service";

    std::string error_message;
    if (!im::logging::Initialize(config, &error_message)) {
        std::cerr << "日志初始化失败: " << error_message << '\n';
        return false;
    }
    return true;
} // InitializeUserServiceLogging：初始化用户服务使用的控制台日志器

} // namespace

int main(int argc, char* argv[]) {
    if (!InitializeUserServiceLogging()) {
        return EXIT_FAILURE;
    }

    im::config::RpcServerConfig config;
    std::string error_message;
    char** argument_values = argv;
    if (!im::config::ParseRpcServerConfigFlags(
            &argc,
            &argument_values,
            &config,
            &error_message)) {
        IM_LOG_ERROR("RPC 配置错误: {}", error_message);
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    auto repository = std::make_shared<im::user::InMemoryUserRepository>();
    im::user::UserServiceImpl service(repository);
    brpc::Server server;
    if (server.AddService(&service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
        IM_LOG_ERROR("用户 RPC 服务注册到 brpc Server 失败");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    brpc::ServerOptions options;
    options.has_builtin_services = false;
    options.idle_timeout_sec = config.idle_timeout_seconds;
    options.num_threads = config.thread_count;

    const std::string endpoint =
        config.listen_address + ":" + std::to_string(config.listen_port);
    if (server.Start(endpoint.c_str(), &options) != 0) {
        IM_LOG_ERROR("用户 RPC 服务启动失败，监听地址 {}", endpoint);
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    IM_LOG_INFO("用户 RPC 服务已启动，监听地址 {}", endpoint);
    server.RunUntilAskedToQuit();
    im::logging::Shutdown();
    return EXIT_SUCCESS;
} // main：初始化日志与监听配置，将用户服务注册到 brpc 并在指定地址启动
