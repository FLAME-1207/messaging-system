#include "im/config/rpc_server_config.h"
#include "im/logging/logger.h"
#include "im/odb/database_factory.h"
#include "im/user/odb_user_repository.h"
#include "im/user/user_service_impl.h"
#include "im/user/user_table.h"

#include <brpc/server.h>
#include <gflags/gflags.h>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

DEFINE_string(mysql_user, "root", "MySQL user name");
DEFINE_string(mysql_pswd, "", "MySQL password");
DEFINE_string(mysql_db, "im", "MySQL database name");
DEFINE_string(mysql_host, "127.0.0.1", "MySQL server host");
DEFINE_int32(mysql_port, 3306, "MySQL server port");
DEFINE_string(mysql_cset, "utf8mb4", "MySQL connection character set");
DEFINE_int32(mysql_pool_count, 4, "MySQL connection pool size");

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

std::shared_ptr<im::user::UserRepository> CreateUserRepository() {
    if (FLAGS_mysql_user.empty() || FLAGS_mysql_db.empty() ||
        FLAGS_mysql_host.empty() || FLAGS_mysql_cset.empty() ||
        FLAGS_mysql_port <= 0 || FLAGS_mysql_port > 65535 ||
        FLAGS_mysql_pool_count <= 0) {
        return nullptr;
    }

    auto database = im::odb::DatabaseFactory::Create(
        FLAGS_mysql_user,
        FLAGS_mysql_pswd,
        FLAGS_mysql_host,
        FLAGS_mysql_db,
        FLAGS_mysql_cset,
        FLAGS_mysql_port,
        FLAGS_mysql_pool_count);
    auto user_table = std::make_shared<im::user::UserTable>(std::move(database));
    return std::make_shared<im::user::OdbUserRepository>(std::move(user_table));
} // CreateUserRepository：校验 MySQL 参数并组装正式 ODB 用户仓储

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

    auto repository = CreateUserRepository();
    if (repository == nullptr) {
        IM_LOG_ERROR("MySQL 配置错误，请检查用户、数据库、主机、端口、字符集和连接池参数");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }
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
} // main：初始化日志与 MySQL 仓储，将用户服务注册到 brpc 并在指定地址启动
