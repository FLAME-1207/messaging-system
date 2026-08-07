#include "im/service/options.h"
#include "im/service/server.h"

#include "im/etcd/discovery.h"
#include "im/logging/logger.h"
#include "echo.pb.h"

#include <brpc/channel.h>
#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <etcd/Client.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace {

constexpr const char* kEtcdHost = "http://127.0.0.1:2379";
constexpr const char* kTestBaseDir = "/service/skeleton_test";

bool IsEtcdAvailable() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    return response.is_ok();
} // IsEtcdAvailable：探测本地 Etcd 是否可达

void CleanupTestKeys() {
    ::etcd::Client client(kEtcdHost);
    const auto response = client.ls(kTestBaseDir).get();
    if (!response.is_ok()) {
        return;
    }
    for (const auto& key : response.keys()) {
        client.rm(key).get();
    }
} // CleanupTestKeys：删除测试目录下可能残留的 key

template <typename Predicate>
bool WaitUntil(const Predicate& predicate, std::chrono::seconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
} // WaitUntil：轮询等待条件成立或超时返回

// CallbackRecorder：线程安全地记录 Discovery 的上下线回调
class CallbackRecorder {
public:
    void OnOnline(const std::string& key, const std::string& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _online[key] = value;
    } // OnOnline：记录上线事件

    void OnOffline(const std::string& key, const std::string& value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _offline[key] = value;
    } // OnOffline：记录下线事件

    bool HasOnline(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _online.count(key) != 0;
    } // HasOnline：判断是否已收到指定 key 的上线事件

    bool HasOffline(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _offline.count(key) != 0;
    } // HasOffline：判断是否已收到指定 key 的下线事件

    std::string OnlineValue(const std::string& key) const {
        std::lock_guard<std::mutex> lock(_mutex);
        const auto it = _online.find(key);
        return it == _online.end() ? std::string() : it->second;
    } // OnlineValue：返回指定 key 的上线 value

private:
    mutable std::mutex _mutex;
    std::map<std::string, std::string> _online;
    std::map<std::string, std::string> _offline;
};

int FindAvailablePort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);

    if (::bind(socket_fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }

    socklen_t address_length = sizeof(address);
    if (::getsockname(socket_fd, reinterpret_cast<sockaddr*>(&address), &address_length) != 0) {
        ::close(socket_fd);
        return -1;
    }

    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailablePort：向操作系统申请并返回一个可用于本机 RPC 测试的临时端口

class EchoServiceImpl final : public im::rpc::smoke::EchoService {
public:
    void Echo(
        google::protobuf::RpcController* controller,
        const im::rpc::smoke::EchoRequest* request,
        im::rpc::smoke::EchoResponse* response,
        google::protobuf::Closure* done) override {
        brpc::ClosureGuard done_guard(done);
        static_cast<void>(controller);
        response->set_message(request->message());
    } // Echo：把请求消息原样写入响应并完成测试回显
};

bool CallEcho(brpc::Channel* channel, const std::string& message) {
    im::rpc::smoke::EchoService_Stub stub(channel);
    im::rpc::smoke::EchoRequest request;
    im::rpc::smoke::EchoResponse response;
    brpc::Controller controller;
    request.set_message(message);
    stub.Echo(&controller, &request, &response, nullptr);
    return !controller.Failed() && response.message() == message;
} // CallEcho：通过给定信道发起一次 Echo RPC 并校验响应与原消息一致

TEST(ServiceSkeletonTest, BuildsAndRegistersServerServingRpc) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    const int port = FindAvailablePort();
    ASSERT_GT(port, 0);
    const std::string service_name = std::string(kTestBaseDir) + "/user_service/instance";
    const std::string access_host = "127.0.0.1:" + std::to_string(port);

    im::service::ServerBuilder builder;
    builder.make_rpc_server(new EchoServiceImpl(), static_cast<std::uint16_t>(port), -1, 2);
    builder.make_registry_object(kEtcdHost, service_name, access_host);
    const im::service::Server::ptr server = builder.build();
    ASSERT_NE(server, nullptr);

    // Discovery 全量发现应看到骨架注册的实例 key 与访问地址
    CallbackRecorder recorder;
    im::etcd::Discovery discovery(
        kEtcdHost, kTestBaseDir,
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOnline(k, v); },
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOffline(k, v); });
    EXPECT_TRUE(recorder.HasOnline(service_name));
    EXPECT_EQ(recorder.OnlineValue(service_name), access_host);

    // 通过 brpc Channel 访问骨架启动的服务器应成功回显
    brpc::ChannelOptions options;
    options.max_retry = 0;
    brpc::Channel channel;
    ASSERT_EQ(channel.Init("127.0.0.1", port, &options), 0);
    EXPECT_TRUE(CallEcho(&channel, "skeleton serves rpc"));

    server->Stop();
    CleanupTestKeys();
} // BuildsAndRegistersServerServingRpc：验证骨架能启动真实 RPC 服务、注册 Etcd 并可被发现和调用

TEST(ServiceSkeletonTest, StopStopsRpcAndRevokesLease) {
    if (!IsEtcdAvailable()) {
        GTEST_SKIP() << "本地 Etcd 不可达，跳过集成测试";
    }
    CleanupTestKeys();

    const int port = FindAvailablePort();
    ASSERT_GT(port, 0);
    const std::string service_name = std::string(kTestBaseDir) + "/file_service/instance";
    const std::string access_host = "127.0.0.1:" + std::to_string(port);

    CallbackRecorder recorder;
    im::etcd::Discovery discovery(
        kEtcdHost, kTestBaseDir,
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOnline(k, v); },
        [&recorder](const std::string& k, const std::string& v) { recorder.OnOffline(k, v); });

    {
        im::service::ServerBuilder builder;
        builder.make_rpc_server(new EchoServiceImpl(), static_cast<std::uint16_t>(port), -1, 2);
        builder.make_registry_object(kEtcdHost, service_name, access_host);
        const im::service::Server::ptr server = builder.build();
        ASSERT_NE(server, nullptr);
        ASSERT_TRUE(WaitUntil([&recorder, &service_name]() { return recorder.HasOnline(service_name); },
                              std::chrono::seconds(5)));

        brpc::ChannelOptions options;
        options.max_retry = 0;
        brpc::Channel channel;
        ASSERT_EQ(channel.Init("127.0.0.1", port, &options), 0);
        EXPECT_TRUE(CallEcho(&channel, "still alive"));

        // Stop 后监听关闭，新连接应立即失败
        server->Stop();
        brpc::Channel stopped_channel;
        ASSERT_EQ(stopped_channel.Init("127.0.0.1", port, &options), 0);
        EXPECT_FALSE(CallEcho(&stopped_channel, "server stopped"));
        // 离开作用域析构 Server，Registry 析构撤销租约
    }

    // 应收到下线事件
    EXPECT_TRUE(WaitUntil([&recorder, &service_name]() { return recorder.HasOffline(service_name); },
                          std::chrono::seconds(5)));

    CleanupTestKeys();
} // StopStopsRpcAndRevokesLease：验证 Stop 后 RPC 失败，Server 析构撤销 Etcd 租约并触发下线事件

TEST(ServiceSkeletonTest, BuildReturnsNullForIncompleteBuilder) {
    im::service::ServerBuilder builder;
    EXPECT_EQ(builder.build(), nullptr);
} // BuildReturnsNullForIncompleteBuilder：验证未构造任何依赖时 build 返回空指针

TEST(ServiceSkeletonTest, BuildServiceKeyConcatenatesBaseAndInstance) {
    EXPECT_EQ(im::service::BuildServiceKey("/service", "/user_service/instance"),
              "/service/user_service/instance");
    // 边界：base 带尾斜杠时按老师约定原样拼接
    EXPECT_EQ(im::service::BuildServiceKey("/service/", "/file_service/instance"),
              "/service//file_service/instance");
    // 边界：空 base 或空 instance 仍按原样拼接
    EXPECT_EQ(im::service::BuildServiceKey("", "/instance"), "/instance");
    EXPECT_EQ(im::service::BuildServiceKey("/service", ""), "/service");
} // BuildServiceKeyConcatenatesBaseAndInstance：验证注册 key 由 base_service 与 instance_name 原样拼接及其边界

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "service-skeleton-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行全部服务骨架测试后按测试结果返回退出码
