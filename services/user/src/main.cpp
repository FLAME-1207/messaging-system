#include "im/config/rpc_server_config.h"
#include "im/es/es_client_factory.h"
#include "im/es/user_index.h"
#include "im/etcd/discovery.h"
#include "im/etcd/registry.h"
#include "im/logging/logger.h"
#include "im/odb/database_factory.h"
#include "im/redis/online_status_store.h"
#include "im/redis/redis_client_factory.h"
#include "im/redis/session_store.h"
#include "im/redis/verification_code_store.h"
#include "im/rpc/channel.h"
#include "im/service/options.h"
#include "im/user/brpc_user_avatar_storage.h"
#include "im/user/development_phone_code.h"
#include "im/user/mock_sms_sender.h"
#include "im/user/odb_user_repository.h"
#include "im/user/redis_phone_verification.h"
#include "im/user/redis_user_login_state.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_service_impl.h"
#include "im/user/user_table.h"

#include <brpc/server.h>
#include <gflags/gflags.h>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>

DEFINE_string(mysql_user, "root", "MySQL user name");
DEFINE_string(mysql_pswd, "", "MySQL password");
DEFINE_string(mysql_db, "im", "MySQL database name");
DEFINE_string(mysql_host, "127.0.0.1", "MySQL server host");
DEFINE_int32(mysql_port, 3306, "MySQL server port");
DEFINE_string(mysql_cset, "utf8mb4", "MySQL connection character set");
DEFINE_int32(mysql_pool_count, 4, "MySQL connection pool size");
DEFINE_string(es_host, "http://127.0.0.1:9200", "Elasticsearch server URL");
DEFINE_string(redis_host, "127.0.0.1", "Redis server host");
DEFINE_int32(redis_port, 6379, "Redis server port");
DEFINE_int32(redis_db, 0, "Redis database number");
DEFINE_bool(redis_keep_alive, true, "Enable TCP keep-alive for Redis connections");
DEFINE_string(file_service, "/service/file_service", "File service discovery name");

namespace {

class ElasticsearchUserIndexWriter final : public im::user::UserIndexWriter {
public:
    explicit ElasticsearchUserIndexWriter(
        std::shared_ptr<im::es::UserIndex> user_index)
        : _user_index(std::move(user_index)) {
        if (_user_index == nullptr) {
            throw std::invalid_argument("user index must not be null");
        }
    } // ElasticsearchUserIndexWriter：绑定正式 Elasticsearch 用户索引实现

    bool Initialize() {
        return _user_index->CreateIndex();
    } // Initialize：在服务启动时尽力创建或复用课程用户索引

    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) override {
        const std::lock_guard<std::mutex> lock(_mutex);
        if (!_user_index->CreateIndex()) {
            return false;
        }
        return _user_index->AppendData(
            user_id, phone, nickname, description, avatar_id);
    } // AppendData：确保索引可用后写入或覆盖注册用户的搜索文档

private:
    std::shared_ptr<im::es::UserIndex> _user_index;
    std::mutex _mutex;
};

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

std::shared_ptr<im::user::UserIndexWriter> CreateUserIndexWriter() {
    if (FLAGS_es_host.empty()) {
        return nullptr;
    }

    try {
        auto client = im::es::ESClientFactory::Create({FLAGS_es_host});
        auto user_index = std::make_shared<im::es::UserIndex>(std::move(client));
        auto writer =
            std::make_shared<ElasticsearchUserIndexWriter>(std::move(user_index));
        if (!writer->Initialize()) {
            IM_LOG_WARN(
                "Elasticsearch 用户索引暂不可用，服务继续启动并按 MySQL 结果完成注册");
        }
        return writer;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("Elasticsearch 配置无效: {}", exception.what());
        return nullptr;
    }
} // CreateUserIndexWriter：组装可在 ES 故障时安全降级的用户索引写入器

std::shared_ptr<im::user::UserLoginState> CreateUserLoginState() {
    try {
        auto client = im::redis::RedisClientFactory::Create(
            FLAGS_redis_host,
            FLAGS_redis_port,
            FLAGS_redis_db,
            FLAGS_redis_keep_alive);
        auto sessions = std::make_shared<im::redis::SessionStore>(client);
        auto statuses = std::make_shared<im::redis::OnlineStatusStore>(client);
        return std::make_shared<im::user::RedisUserLoginState>(
            std::move(sessions), std::move(statuses));
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("Redis 配置无效: {}", exception.what());
        return nullptr;
    }
} // CreateUserLoginState：校验 Redis 参数并组装原子在线抢占与会话存储适配器

std::shared_ptr<im::user::PhoneVerification> CreatePhoneVerification() {
    try {
        std::string development_code_error;
        const auto development_code = im::user::ParseDevelopmentPhoneCode(
            std::getenv("IM_DEV_SMS_CODE"), &development_code_error);
        if (!development_code_error.empty()) {
            IM_LOG_ERROR("开发态短信验证码配置无效");
            return nullptr;
        }

        auto client = im::redis::RedisClientFactory::Create(
            FLAGS_redis_host,
            FLAGS_redis_port,
            FLAGS_redis_db,
            FLAGS_redis_keep_alive);
        auto store = std::make_shared<im::redis::VerificationCodeStore>(
            std::move(client));
        auto sms_sender = std::make_shared<im::user::MockSmsSender>();
        if (development_code.has_value()) {
            IM_LOG_WARN("已启用开发态固定短信验证码；明文不会写入日志或响应");
            const auto code_generator = [code = *development_code]() {
                return code;
            }; // code_generator：为显式开发模式返回调用者已知但不记录的固定验证码
            return std::make_shared<im::user::RedisPhoneVerification>(
                std::move(store), std::move(sms_sender), nullptr,
                code_generator);
        }
        return std::make_shared<im::user::RedisPhoneVerification>(
            std::move(store), std::move(sms_sender));
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("手机号验证码依赖配置无效: {}", exception.what());
        return nullptr;
    }
} // CreatePhoneVerification：按显式开发配置或安全随机方式组装 Redis 验证码服务

std::shared_ptr<im::user::UserAvatarStorage> CreateUserAvatarStorage(
    im::etcd::Discovery::ptr* discovery) {
    if (discovery == nullptr || FLAGS_registry_host.empty() ||
        FLAGS_base_service.empty() || FLAGS_file_service.empty()) {
        return nullptr;
    }

    auto service_manager = std::make_shared<im::rpc::ServiceManager>();
    service_manager->declared(FLAGS_file_service);
    const auto online_callback =
        [service_manager](const std::string& key, const std::string& value) {
            service_manager->onServiceOnline(key, value);
        };
    const auto offline_callback =
        [service_manager](const std::string& key, const std::string& value) {
            service_manager->onServiceOffline(key, value);
        };
    *discovery = std::make_shared<im::etcd::Discovery>(
        FLAGS_registry_host,
        FLAGS_base_service,
        online_callback,
        offline_callback);
    return std::make_shared<im::user::BrpcUserAvatarStorage>(
        std::move(service_manager), FLAGS_file_service);
} // CreateUserAvatarStorage：订阅 Etcd 文件服务节点并组装头像 brpc 存储适配器

std::shared_ptr<im::etcd::Registry> RegisterUserService() {
    if (FLAGS_registry_host.empty() || FLAGS_base_service.empty() ||
        FLAGS_instance_name.empty() || FLAGS_access_host.empty()) {
        return nullptr;
    }

    auto registry = std::make_shared<im::etcd::Registry>(FLAGS_registry_host);
    const std::string service_key = im::service::BuildServiceKey(
        FLAGS_base_service, FLAGS_instance_name);
    if (!registry->Register(service_key, FLAGS_access_host)) {
        return nullptr;
    }
    IM_LOG_INFO("用户服务已注册到 Etcd，实例 {} -> {}",
                service_key,
                FLAGS_access_host);
    return registry;
} // RegisterUserService：用统一服务 key 和带续租租约注册当前用户服务实例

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
    auto user_index_writer = CreateUserIndexWriter();
    if (user_index_writer == nullptr) {
        IM_LOG_ERROR("Elasticsearch 配置错误，请检查 es_host 参数");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }
    auto user_login_state = CreateUserLoginState();
    if (user_login_state == nullptr) {
        IM_LOG_ERROR("Redis 配置错误，请检查 redis_host、redis_port 与 redis_db 参数");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }
    auto phone_verification = CreatePhoneVerification();
    if (phone_verification == nullptr) {
        IM_LOG_ERROR("手机号验证码服务配置错误，请检查 Redis 参数和开发短信配置");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }
    im::etcd::Discovery::ptr file_service_discovery;
    auto user_avatar_storage = CreateUserAvatarStorage(&file_service_discovery);
    if (user_avatar_storage == nullptr || file_service_discovery == nullptr) {
        IM_LOG_ERROR("头像文件服务发现配置错误，请检查 registry_host、base_service 与 file_service 参数");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }
    im::user::UserServiceImpl service(
        repository,
        user_index_writer,
        user_login_state,
        nullptr,
        user_avatar_storage,
        phone_verification);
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

    auto registry = RegisterUserService();
    if (registry == nullptr) {
        IM_LOG_ERROR("用户服务注册失败，请检查 registry_host、base_service、instance_name 与 access_host");
        server.Stop(0);
        server.Join();
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    IM_LOG_INFO("用户 RPC 服务已启动，监听地址 {}", endpoint);
    server.RunUntilAskedToQuit();
    static_cast<void>(registry);
    im::logging::Shutdown();
    return EXIT_SUCCESS;
} // main：初始化正式依赖、启动用户 RPC 服务并用租约注册到 Etcd
