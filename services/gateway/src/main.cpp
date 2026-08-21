#include "im/etcd/discovery.h"
#include "im/gateway/connection_registry.h"
#include "im/gateway/gateway_session.h"
#include "im/gateway/http_processor.h"
#include "im/gateway/http_server.h"
#include "im/gateway/rpc_caller.h"
#include "im/gateway/websocket_core.h"
#include "im/gateway/websocket_server.h"
#include "im/logging/logger.h"
#include "im/redis/online_status_store.h"
#include "im/redis/redis_client_factory.h"
#include "im/redis/session_store.h"
#include "im/rpc/channel.h"
#include "im/service/options.h"

#include <gflags/gflags.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <thread>

DEFINE_string(http_listen_host, "0.0.0.0", "网关 HTTP 监听地址");
DEFINE_int32(http_listen_port, 9000, "网关 HTTP 监听端口");
DEFINE_int32(websocket_listen_port, 9001, "网关 WebSocket 监听端口");
DEFINE_int32(gateway_rpc_timeout_ms, 3000, "网关调用业务服务的超时时间");
DEFINE_int32(websocket_auth_timeout_ms, 5000, "WebSocket 首帧鉴权等待时间");
DEFINE_int32(websocket_ping_interval_ms, 60000, "WebSocket ping 间隔");
DEFINE_string(redis_host, "127.0.0.1", "Redis 服务地址");
DEFINE_int32(redis_port, 6379, "Redis 服务端口");
DEFINE_int32(redis_db, 0, "Redis 数据库编号");
DEFINE_bool(redis_keep_alive, true, "Redis TCP keepalive 开关");
DEFINE_string(user_service, "/service/user_service", "用户服务发现名称");
DEFINE_string(friend_service, "/service/friend_service", "好友服务发现名称");
DEFINE_string(message_service, "/service/message_service", "消息存储服务发现名称");
DEFINE_string(transmite_service, "/service/transmite_service", "消息转发服务发现名称");
DEFINE_string(file_service, "/service/file_service", "文件服务发现名称");
DEFINE_string(speech_service, "/service/speech_service", "语音服务发现名称");

namespace {

bool IsValidPort(int port) {
    return port > 0 && port <= 65535;
} // IsValidPort：判断配置值能否安全转换为 TCP 端口

bool HasValidFlags() {
    return !FLAGS_http_listen_host.empty() &&
        IsValidPort(FLAGS_http_listen_port) &&
        IsValidPort(FLAGS_websocket_listen_port) &&
        FLAGS_http_listen_port != FLAGS_websocket_listen_port &&
        FLAGS_gateway_rpc_timeout_ms > 0 &&
        FLAGS_websocket_auth_timeout_ms > 0 &&
        FLAGS_websocket_ping_interval_ms > 0 &&
        !FLAGS_redis_host.empty() && IsValidPort(FLAGS_redis_port) &&
        FLAGS_redis_db >= 0 && !FLAGS_registry_host.empty() &&
        !FLAGS_base_service.empty() && !FLAGS_user_service.empty() &&
        !FLAGS_friend_service.empty() && !FLAGS_message_service.empty() &&
        !FLAGS_transmite_service.empty() && !FLAGS_file_service.empty() &&
        !FLAGS_speech_service.empty();
} // HasValidFlags：校验网关监听、Redis、Etcd、超时与六服务发现配置

im::gateway::GatewayServiceNames BuildServiceNames() {
    im::gateway::GatewayServiceNames names;
    names.user = FLAGS_user_service;
    names.friend_service = FLAGS_friend_service;
    names.message_storage = FLAGS_message_service;
    names.message_transmit = FLAGS_transmite_service;
    names.file = FLAGS_file_service;
    names.speech = FLAGS_speech_service;
    return names;
} // BuildServiceNames：把 gflags 中的六个服务名称组织为网关路由配置

} // namespace

int main(int argc, char** argv) {
    if (!im::service::InitFromFlags(&argc, &argv)) {
        return EXIT_FAILURE;
    }
    if (!HasValidFlags()) {
        IM_LOG_ERROR("网关服务配置不合法");
        im::logging::Shutdown();
        return EXIT_FAILURE;
    }

    int exit_code = EXIT_FAILURE;
    try {
        auto redis_client = im::redis::RedisClientFactory::Create(
            FLAGS_redis_host,
            FLAGS_redis_port,
            FLAGS_redis_db,
            FLAGS_redis_keep_alive);
        auto sessions = std::make_shared<im::redis::SessionStore>(redis_client);
        auto statuses = std::make_shared<im::redis::OnlineStatusStore>(redis_client);
        auto gateway_sessions = std::make_shared<im::gateway::RedisGatewaySession>(
            sessions, statuses);

        const auto names = BuildServiceNames();
        auto service_manager = std::make_shared<im::rpc::ServiceManager>();
        service_manager->declared(names.user);
        service_manager->declared(names.friend_service);
        service_manager->declared(names.message_storage);
        service_manager->declared(names.message_transmit);
        service_manager->declared(names.file);
        service_manager->declared(names.speech);
        const auto online_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOnline(key, value);
            }; // online_callback：把六个业务服务上线节点加入网关 Channel 池
        const auto offline_callback =
            [service_manager](const std::string& key, const std::string& value) {
                service_manager->onServiceOffline(key, value);
            }; // offline_callback：从网关 Channel 池移除下线业务服务节点
        auto discovery = std::make_shared<im::etcd::Discovery>(
            FLAGS_registry_host,
            FLAGS_base_service,
            online_callback,
            offline_callback);

        auto rpc = std::make_shared<im::gateway::BrpcGatewayRpcCaller>(
            service_manager, FLAGS_gateway_rpc_timeout_ms);
        auto connections = std::make_shared<im::gateway::ConnectionRegistry>();
        auto websocket_core = std::make_shared<im::gateway::GatewayWebSocketCore>(
            gateway_sessions, connections);
        auto websocket_server =
            std::make_shared<im::gateway::GatewayWebSocketServer>(
                websocket_core,
                connections,
                std::chrono::milliseconds{FLAGS_websocket_auth_timeout_ms},
                std::chrono::milliseconds{FLAGS_websocket_ping_interval_ms});
        auto processor = std::make_shared<im::gateway::GatewayHttpProcessor>(
            rpc, gateway_sessions, websocket_server, names);
        im::gateway::GatewayHttpServer http_server(
            processor,
            FLAGS_http_listen_host,
            static_cast<std::uint16_t>(FLAGS_http_listen_port));

        if (!http_server.Bind() || !websocket_server->Prepare(
                static_cast<std::uint16_t>(FLAGS_websocket_listen_port))) {
            IM_LOG_ERROR("网关 HTTP 或 WebSocket 端口绑定失败");
        } else {
            std::atomic<bool> http_succeeded{false};
            std::thread http_thread([&http_server, &http_succeeded, websocket_server]() {
                http_succeeded.store(http_server.Run());
                websocket_server->Stop();
            }); // http_thread：运行 HTTP 循环并在其异常结束时通知 WebSocket 停止
            const bool websocket_succeeded = websocket_server->Run();
            http_server.Stop();
            if (http_thread.joinable()) {
                http_thread.join();
            }
            exit_code = websocket_succeeded && http_succeeded.load()
                ? EXIT_SUCCESS
                : EXIT_FAILURE;
        }
        static_cast<void>(discovery);
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("网关服务启动或运行失败: {}", exception.what());
    }

    im::logging::Shutdown();
    return exit_code;
} // main：组装 Redis、Etcd/Channel、28 条 HTTP 路由与 1A WebSocket 网关并运行双事件循环
