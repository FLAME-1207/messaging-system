#include "im/user/in_memory_user_repository.h"
#include "im/user/password_hasher.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_login_state.h"
#include "im/user/user_repository.h"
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
#include <mutex>
#include <string>
#include <utility>

namespace {

class ControlledUserIndexWriter final : public im::user::UserIndexWriter {
public:
    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_append_count;
        _user_id = user_id;
        _phone = phone;
        _nickname = nickname;
        _description = description;
        _avatar_id = avatar_id;
        return _append_result;
    } // AppendData：记录注册服务提交的用户索引字段并返回测试指定结果

    void append_result(bool result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _append_result = result;
    } // append_result：设置索引写入在测试中应成功还是失败

    int append_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _append_count;
    } // append_count：返回测试索引写入器被调用的次数

    std::string user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _user_id;
    } // user_id：返回最近写入搜索索引的用户 ID

    std::string phone() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _phone;
    } // phone：返回最近写入搜索索引的手机号

    std::string nickname() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _nickname;
    } // nickname：返回最近写入搜索索引的昵称

    std::string description() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _description;
    } // description：返回最近写入搜索索引的签名

    std::string avatar_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _avatar_id;
    } // avatar_id：返回最近写入搜索索引的头像文件 ID

private:
    mutable std::mutex _mutex;
    bool _append_result{true};
    int _append_count{0};
    std::string _user_id;
    std::string _phone;
    std::string _nickname;
    std::string _description;
    std::string _avatar_id;
};

class ControlledUserLoginState final : public im::user::UserLoginState {
public:
    im::user::CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_create_count;
        _user_id = user_id;
        _session_id = session_id;
        return _result;
    } // CreateLogin：记录登录状态创建参数并返回测试指定结果

    void result(im::user::CreateLoginResult value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _result = value;
    } // result：设置登录状态创建在测试中应返回的结果

    int create_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _create_count;
    } // create_count：返回登录状态创建接口被调用的次数

    std::string user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _user_id;
    } // user_id：返回最近一次创建登录状态使用的用户 ID

    std::string session_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _session_id;
    } // session_id：返回最近一次创建登录状态使用的会话 ID

private:
    mutable std::mutex _mutex;
    im::user::CreateLoginResult _result{im::user::CreateLoginResult::created};
    int _create_count{0};
    std::string _user_id;
    std::string _session_id;
};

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
        : RunningUserService(
              std::make_shared<im::user::InMemoryUserRepository>(),
              std::make_shared<ControlledUserIndexWriter>(),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用独立内存仓储的用户 RPC 测试服务

    explicit RunningUserService(std::shared_ptr<im::user::UserRepository> repository)
        : RunningUserService(
              std::move(repository),
              std::make_shared<ControlledUserIndexWriter>(),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用指定仓储和成功索引替身的用户 RPC 测试服务

    RunningUserService(
        std::shared_ptr<im::user::UserRepository> repository,
        std::shared_ptr<im::user::UserIndexWriter> user_index_writer)
        : RunningUserService(
              std::move(repository),
              std::move(user_index_writer),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用指定仓储、索引写入器和成功登录状态替身的服务

    RunningUserService(
        std::shared_ptr<im::user::UserRepository> repository,
        std::shared_ptr<im::user::UserIndexWriter> user_index_writer,
        std::shared_ptr<im::user::UserLoginState> user_login_state)
        : _repository(std::move(repository)),
          _user_index_writer(std::move(user_index_writer)),
          _user_login_state(std::move(user_login_state)),
          _password_hasher(std::make_shared<im::user::PasswordHasher>(1000U)),
          _service(
              _repository,
              _user_index_writer,
              _user_login_state,
              _password_hasher) {
    } // RunningUserService：创建使用指定依赖和低迭代哈希器的 RPC 测试服务

    ~RunningUserService() {
        Stop();
    } // ~RunningUserService：销毁测试夹具前停止并等待用户 RPC 服务退出

    RunningUserService(const RunningUserService&) = delete;
    RunningUserService& operator=(const RunningUserService&) = delete;

    bool Start() {
        if (_server.AddService(&_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }

        _port = FindAvailableUserServicePort();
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
    } // Start：将用户业务实现加入 brpc 并在本机临时端口启动服务

    void Stop() {
        if (!_running) {
            return;
        }

        _server.Stop(0);
        _server.Join();
        _running = false;
    } // Stop：停止用户 RPC 测试服务并等待正在处理的请求结束

    int port() const {
        return _port;
    } // port：返回用户 RPC 测试服务当前监听端口

private:
    std::shared_ptr<im::user::UserRepository> _repository;
    std::shared_ptr<im::user::UserIndexWriter> _user_index_writer;
    std::shared_ptr<im::user::UserLoginState> _user_login_state;
    std::shared_ptr<im::user::PasswordHasher> _password_hasher;
    im::user::UserServiceImpl _service;
    brpc::Server _server;
    int _port{-1};
    bool _running{false};
};

bite_im::UserRegisterRsp RegisterUser(
    bite_im::UserService_Stub* stub,
    const std::string& request_id,
    const std::string& nickname,
    const std::string& password) {
    bite_im::UserRegisterReq request;
    request.set_request_id(request_id);
    request.set_nickname(nickname);
    request.set_password(password);

    bite_im::UserRegisterRsp response;
    brpc::Controller controller;
    stub->UserRegister(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RegisterUser：通过生成的 Stub 发起一次用户名注册 RPC 并返回业务响应

bite_im::UserLoginRsp LoginUser(
    bite_im::UserService_Stub* stub,
    const std::string& request_id,
    const std::string& nickname,
    const std::string& password) {
    bite_im::UserLoginReq request;
    request.set_request_id(request_id);
    request.set_nickname(nickname);
    request.set_password(password);

    bite_im::UserLoginRsp response;
    brpc::Controller controller;
    stub->UserLogin(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // LoginUser：通过生成的 Stub 发起一次用户名登录 RPC 并返回业务响应

class ControlledUserRepository final : public im::user::UserRepository {
public:
    im::user::NicknameLookupResult CheckNickname(const std::string& nickname) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_nickname = nickname;
        return _lookup_result;
    } // CheckNickname：记录预查询昵称并返回测试指定的查询结果

    im::user::CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        _last_nickname = nickname;
        _last_password_value = password_value;
        return _create_result;
    } // CreateUser：记录待创建用户并返回测试指定的持久化结果

    im::user::UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        im::user::UserAuthRecord* auth_record) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_nickname = nickname;
        if (_auth_result == im::user::UserAuthLookupResult::found &&
            auth_record != nullptr) {
            *auth_record = _auth_record;
        }
        return auth_record == nullptr
            ? im::user::UserAuthLookupResult::storage_error
            : _auth_result;
    } // FindAuthByNickname：记录登录查询并返回测试指定的认证记录或故障

    void lookup_result(im::user::NicknameLookupResult result) {
        _lookup_result = result;
    } // lookup_result：设置预查询阶段应返回的测试结果

    void create_result(im::user::CreateUserResult result) {
        _create_result = result;
    } // create_result：设置持久化阶段应返回的测试结果

    void auth_result(im::user::UserAuthLookupResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _auth_result = result;
    } // auth_result：设置登录认证查询应返回的测试结果

    void auth_record(im::user::UserAuthRecord value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _auth_record = std::move(value);
        _auth_result = im::user::UserAuthLookupResult::found;
    } // auth_record：设置登录认证查询成功时返回的用户记录

    std::string last_user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_user_id;
    } // last_user_id：返回最近一次创建请求记录的用户 ID

    std::string last_password_value() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_password_value;
    } // last_password_value：返回最近一次创建请求记录的密码表示

private:
    mutable std::mutex _mutex;
    im::user::NicknameLookupResult _lookup_result{
        im::user::NicknameLookupResult::available};
    im::user::CreateUserResult _create_result{im::user::CreateUserResult::created};
    im::user::UserAuthLookupResult _auth_result{
        im::user::UserAuthLookupResult::not_found};
    im::user::UserAuthRecord _auth_record;
    std::string _last_user_id;
    std::string _last_nickname;
    std::string _last_password_value;
};

TEST(UserRegistrationRpcTest, RegistersValidNickname) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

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
    bite_im::UserService_Stub stub(&channel);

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
    bite_im::UserService_Stub stub(&channel);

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
    bite_im::UserService_Stub stub(&channel);

    EXPECT_TRUE(RegisterUser(&stub, "min-pass", "user001", "Abc123").success());
    EXPECT_TRUE(RegisterUser(&stub, "max-pass", "user002", "Abcdefghijk1234").success());
    EXPECT_FALSE(RegisterUser(&stub, "short-pass", "user003", "Ab123").success());
    EXPECT_FALSE(RegisterUser(&stub, "long-pass", "user004", "Abcdefghijk12345").success());
    EXPECT_FALSE(RegisterUser(&stub, "bad-pass", "user005", "Pass_123").success());
} // EnforcesPasswordBoundaries：验证密码最短最长边界以及非字母数字字符都会被拒绝

TEST(UserRegistrationRpcTest, HashesPasswordBeforeCreatingUser) {
    auto repository = std::make_shared<ControlledUserRepository>();
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "hash-pass", "alice_02", "Pass123");

    ASSERT_TRUE(response.success());
    EXPECT_FALSE(repository->last_user_id().empty());
    const std::string password_value = repository->last_password_value();
    EXPECT_NE(password_value, "Pass123");
    EXPECT_TRUE(im::user::PasswordHasher(1000U).Verify("Pass123", password_value));
} // HashesPasswordBeforeCreatingUser：验证 RPC 层只把带盐慢哈希表示交给仓储且生成用户 ID

TEST(UserRegistrationRpcTest, WritesCreatedUserToSearchIndex) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response =
        RegisterUser(&stub, "index-success", "alice_06", "Pass123");

    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(index_writer->append_count(), 1);
    EXPECT_FALSE(repository->last_user_id().empty());
    EXPECT_EQ(index_writer->user_id(), repository->last_user_id());
    EXPECT_EQ(index_writer->nickname(), "alice_06");
    EXPECT_TRUE(index_writer->phone().empty());
    EXPECT_TRUE(index_writer->description().empty());
    EXPECT_TRUE(index_writer->avatar_id().empty());
} // WritesCreatedUserToSearchIndex：验证注册成功后使用同一用户 ID 写入课程五字段搜索文档

TEST(UserRegistrationRpcTest, KeepsRegistrationSuccessfulWhenIndexWriteFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    index_writer->append_result(false);
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response =
        RegisterUser(&stub, "index-failure", "alice_07", "Pass123");

    EXPECT_TRUE(response.success());
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_FALSE(repository->last_user_id().empty());
    EXPECT_EQ(index_writer->append_count(), 1);
} // KeepsRegistrationSuccessfulWhenIndexWriteFails：验证 ES 故障不会把已提交的 MySQL 注册误报为失败

TEST(UserRegistrationRpcTest, FailsClosedWhenNicknameLookupFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->lookup_result(im::user::NicknameLookupResult::storage_error);
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "lookup-fail", "alice_03", "Pass123");

    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "注册服务暂不可用");
    EXPECT_TRUE(repository->last_user_id().empty());
} // FailsClosedWhenNicknameLookupFails：验证预查询存储故障不会被误判为昵称可用

TEST(UserRegistrationRpcTest, MapsInsertRaceAndStorageFailure) {
    auto conflict_repository = std::make_shared<ControlledUserRepository>();
    conflict_repository->create_result(im::user::CreateUserResult::already_exists);
    RunningUserService conflict_server(conflict_repository);
    ASSERT_TRUE(conflict_server.Start());

    brpc::Channel conflict_channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&conflict_channel, conflict_server.port()));
    bite_im::UserService_Stub conflict_stub(&conflict_channel);
    const auto conflict_response =
        RegisterUser(&conflict_stub, "insert-conflict", "alice_04", "Pass123");
    EXPECT_FALSE(conflict_response.success());
    EXPECT_EQ(conflict_response.errmsg(), "用户名已存在");

    auto failure_repository = std::make_shared<ControlledUserRepository>();
    failure_repository->create_result(im::user::CreateUserResult::storage_error);
    RunningUserService failure_server(failure_repository);
    ASSERT_TRUE(failure_server.Start());

    brpc::Channel failure_channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&failure_channel, failure_server.port()));
    bite_im::UserService_Stub failure_stub(&failure_channel);
    const auto failure_response =
        RegisterUser(&failure_stub, "insert-fail", "alice_05", "Pass123");
    EXPECT_FALSE(failure_response.success());
    EXPECT_EQ(failure_response.errmsg(), "注册服务暂不可用");
} // MapsInsertRaceAndStorageFailure：验证唯一冲突与普通写入故障映射为不同 RPC 结果

TEST(UserLoginRpcTest, RegistersThenLogsInWithHashedPassword) {
    auto repository = std::make_shared<im::user::InMemoryUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    auto login_state = std::make_shared<ControlledUserLoginState>();
    RunningUserService server(repository, index_writer, login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    ASSERT_TRUE(RegisterUser(&stub, "login-register", "login_user_01", "Pass123").success());

    const auto response =
        LoginUser(&stub, "login-success", "login_user_01", "Pass123");
    EXPECT_EQ(response.request_id(), "login-success");
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_FALSE(response.login_session_id().empty());
    EXPECT_EQ(login_state->create_count(), 1);
    EXPECT_EQ(login_state->session_id(), response.login_session_id());
    EXPECT_FALSE(login_state->user_id().empty());
} // RegistersThenLogsInWithHashedPassword：验证注册摘要能通过真实 RPC 登录并生成同一会话标识

TEST(UserLoginRpcTest, HidesMissingUserAndWrongPasswordBehindSameError) {
    auto repository = std::make_shared<im::user::InMemoryUserRepository>();
    auto login_state = std::make_shared<ControlledUserLoginState>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    ASSERT_TRUE(RegisterUser(&stub, "login-register", "login_user_02", "Pass123").success());

    const auto missing =
        LoginUser(&stub, "login-missing", "missing_user", "Pass123");
    const auto wrong =
        LoginUser(&stub, "login-wrong", "login_user_02", "Wrong456");
    EXPECT_FALSE(missing.success());
    EXPECT_FALSE(wrong.success());
    EXPECT_EQ(missing.errmsg(), "用户名或密码错误");
    EXPECT_EQ(wrong.errmsg(), "用户名或密码错误");
    EXPECT_TRUE(missing.login_session_id().empty());
    EXPECT_TRUE(wrong.login_session_id().empty());
    EXPECT_EQ(login_state->create_count(), 0);
} // HidesMissingUserAndWrongPasswordBehindSameError：验证登录失败不泄露用户名是否存在

TEST(UserLoginRpcTest, FailsClosedWhenAuthStorageFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_result(im::user::UserAuthLookupResult::storage_error);
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-auth-failure", "login_user_03", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "登录服务暂不可用");
    EXPECT_TRUE(response.login_session_id().empty());
} // FailsClosedWhenAuthStorageFails：验证 MySQL 认证查询故障不会被误判为普通凭据错误或登录成功

TEST(UserLoginRpcTest, RejectsAtomicallyClaimedOnlineUser) {
    const auto password_value = im::user::PasswordHasher(1000U).Hash("Pass123");
    ASSERT_TRUE(password_value.has_value());
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_record({"online-user-id", *password_value});
    auto login_state = std::make_shared<ControlledUserLoginState>();
    login_state->result(im::user::CreateLoginResult::already_online);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-online", "login_user_04", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "用户已在其他地方登录");
    EXPECT_EQ(login_state->create_count(), 1);
    EXPECT_EQ(login_state->user_id(), "online-user-id");
} // RejectsAtomicallyClaimedOnlineUser：验证 SET NX 抢占失败会映射为用户已在线

TEST(UserLoginRpcTest, FailsClosedWhenRedisLoginStateFails) {
    const auto password_value = im::user::PasswordHasher(1000U).Hash("Pass123");
    ASSERT_TRUE(password_value.has_value());
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_record({"redis-failure-user-id", *password_value});
    auto login_state = std::make_shared<ControlledUserLoginState>();
    login_state->result(im::user::CreateLoginResult::storage_error);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-redis-failure", "login_user_05", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "登录服务暂不可用");
    EXPECT_TRUE(response.login_session_id().empty());
} // FailsClosedWhenRedisLoginStateFails：验证 Redis 登录状态故障时服务安全拒绝登录

} // namespace
