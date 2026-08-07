#include "im/rpc/channel.h"
#include "echo.pb.h"

#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <string>

namespace {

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
    if (::getsockname(
            socket_fd,
            reinterpret_cast<sockaddr*>(&address),
            &address_length) != 0) {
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

class RunningEchoServer final {
public:
    RunningEchoServer() = default;
    ~RunningEchoServer() {
        Stop();
    } // ~RunningEchoServer：销毁对象前停止并等待测试服务器退出

    RunningEchoServer(const RunningEchoServer&) = delete;
    RunningEchoServer& operator=(const RunningEchoServer&) = delete;

    bool Start() {
        if (_server.AddService(&_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }
        _port = FindAvailablePort();
        if (_port <= 0) {
            return false;
        }
        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;
        if (_server.Start(_port, &options) != 0) {
            return false;
        }
        _running = true;
        return true;
    } // Start：添加 Echo 服务并在本机临时端口启动 brpc 测试服务器

    void Stop() {
        if (!_running) {
            return;
        }
        _server.Stop(0);
        _server.Join();
        _running = false;
    } // Stop：停止 brpc 测试服务器并等待所有请求处理完成

    std::string address() const {
        return "127.0.0.1:" + std::to_string(_port);
    } // address：返回本机回环地址与监听端口拼接成的节点地址

private:
    EchoServiceImpl _service;
    brpc::Server _server;
    int _port{-1};
    bool _running{false};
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

TEST(ServiceChannelTest, AppendsChoosesRoundRobinAndRemoves) {
    RunningEchoServer server_one;
    RunningEchoServer server_two;
    ASSERT_TRUE(server_one.Start());
    ASSERT_TRUE(server_two.Start());

    im::rpc::ServiceChannel pool("/service/user");
    pool.append(server_one.address());
    pool.append(server_two.address());

    const auto first = pool.choose();
    const auto second = pool.choose();
    const auto third = pool.choose();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(third, nullptr);
    EXPECT_NE(first.get(), second.get());
    EXPECT_EQ(first.get(), third.get());
    EXPECT_TRUE(CallEcho(first.get(), "round robin works"));
    EXPECT_TRUE(CallEcho(second.get(), "second node works"));

    pool.remove(server_one.address());
    const auto remaining = pool.choose();
    ASSERT_NE(remaining, nullptr);
    EXPECT_EQ(remaining.get(), second.get());
    EXPECT_TRUE(CallEcho(remaining.get(), "remaining node works"));

    pool.remove(server_two.address());
    EXPECT_EQ(pool.choose(), nullptr);
} // AppendsChoosesRoundRobinAndRemoves：验证信道池按轮转交替返回两个节点、删除后仅剩另一节点、空池返回空指针

TEST(ServiceManagerTest, FollowsOnlyDeclaredServices) {
    RunningEchoServer server;
    ASSERT_TRUE(server.Start());

    im::rpc::ServiceManager manager;
    manager.declared("/service/user");

    manager.onServiceOnline("/service/user/node1", server.address());
    const auto channel = manager.choose("/service/user");
    ASSERT_NE(channel, nullptr);
    EXPECT_TRUE(CallEcho(channel.get(), "declared service reachable"));

    manager.onServiceOffline("/service/user/node1", server.address());
    EXPECT_EQ(manager.choose("/service/user"), nullptr);

    manager.onServiceOnline("/service/file/node1", server.address());
    EXPECT_EQ(manager.choose("/service/file"), nullptr);
} // FollowsOnlyDeclaredServices：验证只管理已声明服务，下线后取空，未声明服务上下线都被忽略

TEST(ServiceManagerTest, ChooseReturnsEmptyForUnknownService) {
    im::rpc::ServiceManager manager;
    EXPECT_EQ(manager.choose("/service/unknown"), nullptr);
} // ChooseReturnsEmptyForUnknownService：验证未声明也从未上线的服务返回空信道

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "channel-manager-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行全部信道管理测试后按测试结果返回退出码
