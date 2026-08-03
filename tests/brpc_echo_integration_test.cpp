#include "echo.pb.h"

#include <brpc/channel.h>
#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/errno.pb.h>
#include <brpc/server.h>
#include <bthread/bthread.h>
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
    explicit EchoServiceImpl(int response_delay_ms)
        : response_delay_ms_(response_delay_ms) {
    } // EchoServiceImpl：创建具有指定响应延迟的 Echo 测试服务

    void Echo(
        google::protobuf::RpcController* controller,
        const im::rpc::smoke::EchoRequest* request,
        im::rpc::smoke::EchoResponse* response,
        google::protobuf::Closure* done) override {
        brpc::ClosureGuard done_guard(done);
        static_cast<void>(controller);

        if (response_delay_ms_ > 0) {
            bthread_usleep(static_cast<std::uint64_t>(response_delay_ms_) * 1000U);
        }

        response->set_message(request->message());
    } // Echo：按配置延迟后将请求消息原样写入 RPC 响应

private:
    int response_delay_ms_;
};

class RunningEchoServer final {
public:
    explicit RunningEchoServer(int response_delay_ms)
        : service_(response_delay_ms) {
    } // RunningEchoServer：创建尚未启动且具有指定响应延迟的测试服务器

    ~RunningEchoServer() {
        Stop();
    } // ~RunningEchoServer：销毁对象前停止并等待测试服务器退出

    RunningEchoServer(const RunningEchoServer&) = delete;
    RunningEchoServer& operator=(const RunningEchoServer&) = delete;

    bool Start() {
        if (server_.AddService(&service_, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }

        port_ = FindAvailablePort();
        if (port_ <= 0) {
            return false;
        }

        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;

        if (server_.Start(port_, &options) != 0) {
            return false;
        }

        running_ = true;
        return true;
    } // Start：添加 Echo 服务并在本机临时端口启动 brpc 测试服务器

    void Stop() {
        if (!running_) {
            return;
        }

        server_.Stop(0);
        server_.Join();
        running_ = false;
    } // Stop：停止 brpc 测试服务器并等待所有请求处理完成

    int port() const {
        return port_;
    } // port：返回测试服务器当前监听的端口

private:
    EchoServiceImpl service_;
    brpc::Server server_;
    int port_{-1};
    bool running_{false};
};

bool InitializeChannel(brpc::Channel* channel, int port, int timeout_ms) {
    brpc::ChannelOptions options;
    options.protocol = "baidu_std";
    options.connect_timeout_ms = timeout_ms;
    options.timeout_ms = timeout_ms;
    options.max_retry = 0;

    const std::string address = "127.0.0.1:" + std::to_string(port);
    return channel->Init(address.c_str(), &options) == 0;
} // InitializeChannel：创建指向本机指定端口且关闭重试的 brpc 通道

TEST(BrpcEchoIntegrationTest, ReturnsEchoResponse) {
    RunningEchoServer server(0);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeChannel(&channel, server.port(), 500));

    im::rpc::smoke::EchoService_Stub stub(&channel);
    im::rpc::smoke::EchoRequest request;
    im::rpc::smoke::EchoResponse response;
    brpc::Controller controller;
    request.set_message("hello project brpc");

    stub.Echo(&controller, &request, &response, nullptr);

    ASSERT_FALSE(controller.Failed()) << controller.ErrorText();
    EXPECT_EQ(response.message(), request.message());
} // ReturnsEchoResponse：验证项目生成的 Stub 能通过真实 brpc Server 完成正常回显调用

TEST(BrpcEchoIntegrationTest, SupportsEmptyMessageBoundary) {
    RunningEchoServer server(0);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeChannel(&channel, server.port(), 500));

    im::rpc::smoke::EchoService_Stub stub(&channel);
    im::rpc::smoke::EchoRequest request;
    im::rpc::smoke::EchoResponse response;
    brpc::Controller controller;

    stub.Echo(&controller, &request, &response, nullptr);

    ASSERT_FALSE(controller.Failed()) << controller.ErrorText();
    EXPECT_TRUE(response.message().empty());
} // SupportsEmptyMessageBoundary：验证空消息可以通过真实 RPC 链路成功往返

TEST(BrpcEchoIntegrationTest, ReportsConnectionFailureWithoutServer) {
    const int unused_port = FindAvailablePort();
    ASSERT_GT(unused_port, 0);

    brpc::Channel channel;
    ASSERT_TRUE(InitializeChannel(&channel, unused_port, 200));

    im::rpc::smoke::EchoService_Stub stub(&channel);
    im::rpc::smoke::EchoRequest request;
    im::rpc::smoke::EchoResponse response;
    brpc::Controller controller;
    request.set_message("server is absent");

    stub.Echo(&controller, &request, &response, nullptr);

    EXPECT_TRUE(controller.Failed());
    EXPECT_NE(controller.ErrorCode(), 0);
    EXPECT_FALSE(controller.ErrorText().empty());
} // ReportsConnectionFailureWithoutServer：验证目标端口没有服务时 RPC 返回明确失败信息

TEST(BrpcEchoIntegrationTest, ReportsRpcTimeout) {
    RunningEchoServer server(200);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeChannel(&channel, server.port(), 30));

    im::rpc::smoke::EchoService_Stub stub(&channel);
    im::rpc::smoke::EchoRequest request;
    im::rpc::smoke::EchoResponse response;
    brpc::Controller controller;
    request.set_message("slow response");

    stub.Echo(&controller, &request, &response, nullptr);

    ASSERT_TRUE(controller.Failed());
    EXPECT_EQ(controller.ErrorCode(), brpc::ERPCTIMEDOUT);
    EXPECT_FALSE(controller.ErrorText().empty());
} // ReportsRpcTimeout：验证服务端响应超过截止时间时客户端返回 brpc RPC 超时错误

} // namespace
