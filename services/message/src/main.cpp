#include "im/es/es_client_factory.h"
#include "im/es/message_index.h"
#include "im/etcd/discovery.h"
#include "im/logging/logger.h"
#include "im/message/brpc_message_file_storage.h"
#include "im/message/brpc_message_user_reader.h"
#include "im/message/elasticsearch_message_text_index.h"
#include "im/message/message_persistence_handler.h"
#include "im/message/message_storage_service_impl.h"
#include "im/message/message_table.h"
#include "im/message/odb_message_repository.h"
#include "im/odb/database_factory.h"
#include "im/rabbitmq/amqp_message_consumer.h"
#include "im/rpc/channel.h"
#include "im/service/options.h"
#include "im/service/server.h"

#include <gflags/gflags.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <utility>

DEFINE_string(user_service, "/service/user_service", "用户服务发现名称");
DEFINE_string(file_service, "/service/file_service", "文件服务发现名称");
DEFINE_string(mysql_host, "127.0.0.1", "MySQL 服务地址");
DEFINE_string(mysql_user, "root", "MySQL 用户名");
DEFINE_string(mysql_pswd, "", "MySQL 密码");
DEFINE_string(mysql_db, "im", "MySQL 数据库名称");
DEFINE_string(mysql_cset, "utf8mb4", "MySQL 客户端字符集");
DEFINE_int32(mysql_port, 3306, "MySQL 服务端口");
DEFINE_int32(mysql_pool_count, 4, "MySQL 连接池大小");
DEFINE_string(es_host, "http://127.0.0.1:9200", "Elasticsearch 服务地址");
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
    return !FLAGS_user_service.empty() && !FLAGS_file_service.empty() &&
        !FLAGS_mysql_host.empty() && !FLAGS_mysql_user.empty() &&
        !FLAGS_mysql_db.empty() && !FLAGS_mysql_cset.empty() &&
        FLAGS_mysql_port > 0 && FLAGS_mysql_port <= 65535 &&
        FLAGS_mysql_pool_count > 0 && !FLAGS_es_host.empty() &&
        !rabbitmq_uri.empty() && !FLAGS_mq_exchange.empty() &&
        !FLAGS_mq_queue.empty() && !FLAGS_mq_routing_key.empty();
} // HasValidDependencyFlags：检查消息存储服务全部外部依赖配置

} // namespace

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return EXIT_FAILURE;
    }
    const std::string rabbitmq_uri = LoadRabbitMqUri();
    if (!HasValidDependencyFlags(rabbitmq_uri)) {
        IM_LOG_ERROR("消息存储服务依赖配置不合法");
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
        auto message_table =
            std::make_shared<im::message_data::MessageTable>(database);
        auto repository = std::make_shared<im::message::OdbMessageRepository>(
            std::move(message_table));

        auto es_client = im::es::ESClientFactory::Create({FLAGS_es_host});
        auto message_index =
            std::make_shared<im::es::MessageIndex>(std::move(es_client));
        auto text_index =
            std::make_shared<im::message::ElasticsearchMessageTextIndex>(
                std::move(message_index));
        if (!text_index->Initialize()) {
            IM_LOG_ERROR("Elasticsearch 消息索引初始化失败");
            im::logging::Shutdown();
            return EXIT_FAILURE;
        }

        auto service_manager = std::make_shared<im::rpc::ServiceManager>();
        service_manager->declared(FLAGS_user_service);
        service_manager->declared(FLAGS_file_service);
        const auto online_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOnline(key, value);
            }; // online_callback：把用户和文件服务上线节点加入 brpc 信道池
        const auto offline_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOffline(key, value);
            }; // offline_callback：从 brpc 信道池移除下线的用户和文件服务节点
        auto discovery = std::make_shared<im::etcd::Discovery>(
            FLAGS_registry_host,
            FLAGS_base_service,
            online_callback,
            offline_callback);
        auto file_storage =
            std::make_shared<im::message::BrpcMessageFileStorage>(
                service_manager, FLAGS_file_service);
        auto user_reader =
            std::make_shared<im::message::BrpcMessageUserReader>(
                service_manager, FLAGS_user_service);
        auto persistence_handler =
            std::make_shared<im::message::MessagePersistenceHandler>(
                repository, text_index, file_storage);

        im::service::ServerBuilder builder;
        builder.make_rpc_server(
            new im::message::MessageStorageServiceImpl(
                repository, text_index, file_storage, user_reader),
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

        im::rabbitmq::AmqpMessageConsumer consumer(
            rabbitmq_uri,
            FLAGS_mq_exchange,
            FLAGS_mq_queue,
            FLAGS_mq_routing_key);
        if (!consumer.Start(
                [persistence_handler](const std::string& serialized_message) {
                    persistence_handler->Handle(serialized_message);
                })) { // consumer_callback：把 RabbitMQ 字节交给 1B 消息持久化处理器
            IM_LOG_ERROR("RabbitMQ 1B 消费器启动失败");
            server->Stop();
            im::logging::Shutdown();
            return EXIT_FAILURE;
        }
        server->Start();
        static_cast<void>(discovery);
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("消息存储服务启动失败: {}", exception.what());
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    im::logging::Shutdown();
    return EXIT_SUCCESS;
} // main：组装 MySQL、Elasticsearch、用户/文件发现、1B RabbitMQ 消费器与 brpc 并启动消息存储服务
