#include "im/chat/chat_session_member_table.h"
#include "im/etcd/discovery.h"
#include "im/logging/logger.h"
#include "im/odb/database_factory.h"
#include "im/rabbitmq/amqp_message_publisher.h"
#include "im/rpc/channel.h"
#include "im/service/options.h"
#include "im/service/server.h"
#include "im/transmit/brpc_user_profile_reader.h"
#include "im/transmit/message_transmit_service_impl.h"
#include "im/transmit/odb_chat_session_member_repository.h"

#include <gflags/gflags.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <utility>

DEFINE_string(user_service, "/service/user_service", "用户服务发现名称");
DEFINE_string(mysql_host, "127.0.0.1", "MySQL 服务地址");
DEFINE_string(mysql_user, "root", "MySQL 用户名");
DEFINE_string(mysql_pswd, "", "MySQL 密码");
DEFINE_string(mysql_db, "im", "MySQL 数据库名称");
DEFINE_string(mysql_cset, "utf8mb4", "MySQL 客户端字符集");
DEFINE_int32(mysql_port, 3306, "MySQL 服务端口");
DEFINE_int32(mysql_pool_count, 4, "MySQL 连接池大小");
DEFINE_string(mq_uri, "", "RabbitMQ AMQP URI");
DEFINE_string(mq_exchange, "msg_exchange", "消息交换机名称");
DEFINE_string(mq_queue, "msg_queue", "消息存储队列名称");
DEFINE_string(mq_routing_key, "msg_queue", "消息路由键");

namespace {

std::string LoadRabbitMqUri() {
    if (!FLAGS_mq_uri.empty()) {
        return FLAGS_mq_uri;
    }
    const char* environment_uri = std::getenv("IM_RABBITMQ_URI");
    return environment_uri == nullptr ? std::string() : environment_uri;
} // LoadRabbitMqUri：优先读取显式参数，否则从不入库的环境变量取 RabbitMQ URI

bool HasValidDependencyFlags(const std::string& rabbitmq_uri) {
    return !FLAGS_user_service.empty() && !FLAGS_mysql_host.empty() &&
        !FLAGS_mysql_user.empty() && !FLAGS_mysql_db.empty() &&
        !FLAGS_mysql_cset.empty() && FLAGS_mysql_port > 0 &&
        FLAGS_mysql_port <= 65535 && FLAGS_mysql_pool_count > 0 &&
        !rabbitmq_uri.empty() && !FLAGS_mq_exchange.empty() &&
        !FLAGS_mq_queue.empty() && !FLAGS_mq_routing_key.empty();
} // HasValidDependencyFlags：检查用户服务、MySQL 与 RabbitMQ 必填配置是否有效

} // namespace

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return 1;
    }
    const std::string rabbitmq_uri = LoadRabbitMqUri();
    if (!HasValidDependencyFlags(rabbitmq_uri)) {
        IM_LOG_ERROR("消息转发服务依赖配置不合法");
        im::logging::Shutdown();
        return 1;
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
        auto member_table =
            std::make_shared<im::chat::ChatSessionMemberTable>(database);
        auto member_repository =
            std::make_shared<im::transmit::OdbChatSessionMemberRepository>(
                std::move(member_table));

        auto service_manager = std::make_shared<im::rpc::ServiceManager>();
        service_manager->declared(FLAGS_user_service);
        const auto online_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOnline(key, value);
            };
        const auto offline_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOffline(key, value);
            };
        auto discovery = std::make_shared<im::etcd::Discovery>(
            FLAGS_registry_host,
            FLAGS_base_service,
            online_callback,
            offline_callback);
        auto user_profile_reader =
            std::make_shared<im::transmit::BrpcUserProfileReader>(
                service_manager, FLAGS_user_service);
        auto publisher = std::make_shared<im::rabbitmq::AmqpMessagePublisher>(
            rabbitmq_uri,
            FLAGS_mq_exchange,
            FLAGS_mq_queue,
            FLAGS_mq_routing_key);

        im::service::ServerBuilder builder;
        builder.make_rpc_server(
            new im::transmit::MessageTransmitServiceImpl(
                std::move(user_profile_reader),
                std::move(member_repository),
                std::move(publisher)),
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
            return 1;
        }
        server->Start();
        static_cast<void>(discovery);
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("消息转发服务启动失败: {}", exception.what());
        im::logging::Shutdown();
        return 1;
    }

    im::logging::Shutdown();
    return 0;
} // main：组装 MySQL、用户服务发现、RabbitMQ 与 brpc 并启动消息转发服务
