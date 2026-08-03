#include "im/user/in_memory_user_repository.h"
#include "im/user/user_service_impl.h"
#include "user.pb.h"

#include <brpc/channel.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <memory>
#include <string>

namespace {

int FindAvailableUserServicePort() {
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
} // FindAvailableUserServicePort：向操作系统申请用户 RPC 集成测试使用的临时端口

bool InitializeUserServiceChannel(brpc::Channel* channel, int port) {
    brpc::ChannelOptions options;
    options.protocol = "baidu_std";
    options.connect_timeout_ms = 500;
    options.timeout_ms = 500;
    options.max_retry = 0;

    const std::string address = "127.0.0.1:" + std::to_string(port);
    return channel->Init(address.c_str(), &options) == 0;
} // InitializeUserServiceChannel：创建连接本机用户 RPC 测试服务的 brpc 通道

class RunningUserService final {
public:
    RunningUserService()
        : repository_(std::make_shared<im::user::InMemoryUserRepository>()),
          service_(repository_) {
    } // RunningUserService：创建使用独立内存仓储的用户 RPC 测试服务

    ~RunningUserService() {
        Stop();
    } // ~RunningUserService：销毁测试夹具前停止并等待用户 RPC 服务退出

    RunningUserService(const RunningUserService&) = delete;
    RunningUserService& operator=(const RunningUserService&) = delete;

    bool Start() {
        if (server_.AddService(&service_, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }

        port_ = FindAvailableUserServicePort();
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
    } // Start：将用户业务实现加入 brpc 并在本机临时端口启动服务

    void Stop() {
        if (!running_) {
            return;
        }

        server_.Stop(0);
        server_.Join();
        running_ = false;
    } // Stop：停止用户 RPC 测试服务并等待正在处理的请求结束

    int port() const {
        return port_;
    } // port：返回用户 RPC 测试服务当前监听端口

private:
    std::shared_ptr<im::user::InMemoryUserRepository> repository_;
    im::user::UserServiceImpl service_;
    brpc::Server server_;
    int port_{-1};
    bool running_{false};
};

im::rpc::user::UserRegisterRsp RegisterUser(
    im::rpc::user::UserService_Stub* stub,
    const std::string& request_id,
    const std::string& nickname,
    const std::string& password) {
    im::rpc::user::UserRegisterReq request;
    request.set_request_id(request_id);
    request.set_nickname(nickname);
    request.set_password(password);

    im::rpc::user::UserRegisterRsp response;
    brpc::Controller controller;
    stub->UserRegister(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RegisterUser：通过生成的 Stub 发起一次用户名注册 RPC 并返回业务响应

TEST(UserRegistrationRpcTest, RegistersValidNickname) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    im::rpc::user::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "register-1", "alice_01", "Pass123");

    EXPECT_EQ(response.request_id(), "register-1");
    EXPECT_TRUE(response.success());
    EXPECT_TRUE(response.errmsg().empty());
} // RegistersValidNickname：验证合法昵称和密码能通过真实 brpc 链路完成注册

TEST(UserRegistrationRpcTest, RejectsDuplicateNickname) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    im::rpc::user::UserService_Stub stub(&channel);

    ASSERT_TRUE(RegisterUser(&stub, "register-1", "alice_01", "Pass123").success());
    const auto response = RegisterUser(&stub, "register-2", "alice_01", "Other456");

    EXPECT_EQ(response.request_id(), "register-2");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "用户名已存在");
} // RejectsDuplicateNickname：验证同一服务进程内重复昵称会返回明确的业务失败

TEST(UserRegistrationRpcTest, EnforcesNicknameBoundaries) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    im::rpc::user::UserService_Stub stub(&channel);

    EXPECT_TRUE(RegisterUser(&stub, "min-name", "abc", "Pass123").success());
    EXPECT_TRUE(RegisterUser(&stub, "max-name", "abcdefghijklmno", "Pass456").success());
    EXPECT_FALSE(RegisterUser(&stub, "short-name", "ab", "Pass789").success());
    EXPECT_FALSE(RegisterUser(&stub, "long-name", "abcdefghijklmnop", "Pass012").success());
    EXPECT_FALSE(RegisterUser(&stub, "bad-name", "bad name", "Pass345").success());
} // EnforcesNicknameBoundaries：验证用户名最短最长边界以及非法字符都会被正确处理

TEST(UserRegistrationRpcTest, EnforcesPasswordBoundaries) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    im::rpc::user::UserService_Stub stub(&channel);

    EXPECT_TRUE(RegisterUser(&stub, "min-pass", "user001", "Abc123").success());
    EXPECT_TRUE(RegisterUser(&stub, "max-pass", "user002", "Abcdefghijk1234").success());
    EXPECT_FALSE(RegisterUser(&stub, "short-pass", "user003", "Ab123").success());
    EXPECT_FALSE(RegisterUser(&stub, "long-pass", "user004", "Abcdefghijk12345").success());
    EXPECT_FALSE(RegisterUser(&stub, "bad-pass", "user005", "Pass_123").success());
} // EnforcesPasswordBoundaries：验证密码最短最长边界以及非字母数字字符都会被拒绝

} // namespace
