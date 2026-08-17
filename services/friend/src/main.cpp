#include "im/es/es_client_factory.h"
#include "im/es/user_index.h"
#include "im/etcd/discovery.h"
#include "im/friend/brpc_friend_user_reader.h"
#include "im/friend/brpc_recent_message_reader.h"
#include "im/friend/elasticsearch_friend_user_search.h"
#include "im/friend/friend_service_impl.h"
#include "im/friend/friend_table.h"
#include "im/friend/odb_friend_repository.h"
#include "im/id/uuid.h"
#include "im/logging/logger.h"
#include "im/odb/database_factory.h"
#include "im/rpc/channel.h"
#include "im/service/options.h"
#include "im/service/server.h"

#include <gflags/gflags.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>

DEFINE_string(user_service, "/service/user_service", "用户服务发现名称");
DEFINE_string(message_service, "/service/message_service", "消息存储服务发现名称");
DEFINE_string(mysql_host, "127.0.0.1", "MySQL 服务地址");
DEFINE_string(mysql_user, "root", "MySQL 用户名");
DEFINE_string(mysql_pswd, "", "MySQL 密码");
DEFINE_string(mysql_db, "im", "MySQL 数据库名称");
DEFINE_string(mysql_cset, "utf8mb4", "MySQL 客户端字符集");
DEFINE_int32(mysql_port, 3306, "MySQL 服务端口");
DEFINE_int32(mysql_pool_count, 4, "MySQL 连接池大小");
DEFINE_string(es_host, "http://127.0.0.1:9200", "Elasticsearch 服务地址");

namespace {

bool HasValidDependencyFlags() {
    return !FLAGS_user_service.empty() && !FLAGS_message_service.empty() &&
        !FLAGS_mysql_host.empty() && !FLAGS_mysql_user.empty() &&
        !FLAGS_mysql_db.empty() && !FLAGS_mysql_cset.empty() &&
        FLAGS_mysql_port > 0 && FLAGS_mysql_port <= 65535 &&
        FLAGS_mysql_pool_count > 0 && !FLAGS_es_host.empty();
} // HasValidDependencyFlags：检查好友服务用户、消息、MySQL 与 ES 配置

} // namespace

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return EXIT_FAILURE;
    }
    if (!HasValidDependencyFlags()) {
        IM_LOG_ERROR("好友服务依赖配置不合法");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    try {
        auto database = im::odb::DatabaseFactory::Create(
            FLAGS_mysql_user,
            FLAGS_mysql_pswd,
            FLAGS_mysql_host,
            FLAGS_mysql_db,
            FLAGS_mysql_cset,
            FLAGS_mysql_port,
            FLAGS_mysql_pool_count);
        auto table = std::make_shared<im::friend_data::FriendTable>(database);
        auto repository =
            std::make_shared<im::friend_service::OdbFriendRepository>(table);

        auto es_client = im::es::ESClientFactory::Create({FLAGS_es_host});
        auto user_index = std::make_shared<im::es::UserIndex>(es_client);
        if (!user_index->CreateIndex()) {
            IM_LOG_ERROR("好友服务初始化用户搜索索引失败");
            im::logging::Shutdown();
            return EXIT_FAILURE;
        }
        auto user_search =
            std::make_shared<im::friend_service::ElasticsearchFriendUserSearch>(
                user_index);

        auto service_manager = std::make_shared<im::rpc::ServiceManager>();
        service_manager->declared(FLAGS_user_service);
        service_manager->declared(FLAGS_message_service);
        const auto online_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOnline(key, value);
            }; // online_callback：把用户和消息服务上线节点加入 brpc 信道池
        const auto offline_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOffline(key, value);
            }; // offline_callback：从 brpc 信道池移除下线用户和消息服务节点
        auto discovery = std::make_shared<im::etcd::Discovery>(
            FLAGS_registry_host,
            FLAGS_base_service,
            online_callback,
            offline_callback);
        auto user_reader =
            std::make_shared<im::friend_service::BrpcFriendUserReader>(
                service_manager, FLAGS_user_service);
        auto recent_reader =
            std::make_shared<im::friend_service::BrpcRecentMessageReader>(
                service_manager, FLAGS_message_service);

        im::service::ServerBuilder builder;
        builder.make_rpc_server(
            new im::friend_service::FriendServiceImpl(
                repository,
                user_reader,
                user_search,
                recent_reader,
                im::id::Uuid,
                im::id::Uuid),
            static_cast<std::uint16_t>(FLAGS_listen_port),
            FLAGS_rpc_timeout,
            static_cast<std::uint8_t>(FLAGS_rpc_threads));
        builder.make_registry_object(
            FLAGS_registry_host,
            im::service::BuildServiceKey(
                FLAGS_base_service, FLAGS_instance_name),
            FLAGS_access_host);
        const auto server = builder.build();
        if (server == nullptr) {
            im::logging::Shutdown();
            return EXIT_FAILURE;
        }
        server->Start();
        static_cast<void>(discovery);
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("好友服务启动失败: {}", exception.what());
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    im::logging::Shutdown();
    return EXIT_SUCCESS;
} // main：组装 MySQL、ES、用户/消息发现与 1B + 2B 好友 brpc 服务
