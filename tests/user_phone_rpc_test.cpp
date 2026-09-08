#include "im/user/development_phone_code.h"
#include "im/user/phone_verification.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_login_state.h"
#include "im/user/user_repository.h"
#include "im/user/user_service_impl.h"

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
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

TEST(DevelopmentPhoneCodeTest, DistinguishesDisabledValidAndInvalidValues) {
    std::string error_message = "stale";
    EXPECT_FALSE(im::user::ParseDevelopmentPhoneCode(
        nullptr, &error_message).has_value());
    EXPECT_TRUE(error_message.empty());

    const auto valid = im::user::ParseDevelopmentPhoneCode(
        "4827", &error_message);
    ASSERT_TRUE(valid.has_value());
    EXPECT_EQ(*valid, "4827");
    EXPECT_TRUE(error_message.empty());

    EXPECT_FALSE(im::user::ParseDevelopmentPhoneCode(
        "", &error_message).has_value());
    EXPECT_FALSE(error_message.empty());
    EXPECT_FALSE(im::user::ParseDevelopmentPhoneCode(
        "12a4", &error_message).has_value());
    EXPECT_FALSE(im::user::ParseDevelopmentPhoneCode(
        "12345", &error_message).has_value());
} // DistinguishesDisabledValidAndInvalidValues：验证开发验证码默认关闭且只接受严格四位数字

class ControlledPhoneVerification final : public im::user::PhoneVerification {
public:
    im::user::RequestPhoneCodeResult RequestCode(
        const std::string& phone,
        std::string* code_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_request_count;
        _last_phone = phone;
        if (_throw_on_request) {
            throw std::runtime_error("request failed");
        }
        if (_request_result == im::user::RequestPhoneCodeResult::issued &&
            code_id != nullptr) {
            *code_id = _issued_code_id;
        }
        return code_id == nullptr
            ? im::user::RequestPhoneCodeResult::storage_error
            : _request_result;
    } // RequestCode：记录验证码签发调用并返回测试指定结果或异常

    im::user::ConsumePhoneCodeResult Consume(
        const std::string& phone,
        const std::string& code_id,
        const std::string& verification_code) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_consume_count;
        _last_phone = phone;
        _last_code_id = code_id;
        _last_code = verification_code;
        return _consume_result;
    } // Consume：记录凭证消费参数并返回测试指定结果

    void request_result(im::user::RequestPhoneCodeResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _request_result = result;
        _throw_on_request = false;
    } // request_result：设置验证码签发应返回的业务结果

    void consume_result(im::user::ConsumePhoneCodeResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _consume_result = result;
    } // consume_result：设置验证码消费应返回的业务结果

    void throw_on_request(bool value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _throw_on_request = value;
    } // throw_on_request：控制验证码签发替身是否抛出异常

    int request_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _request_count;
    } // request_count：返回验证码签发调用次数

    int consume_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _consume_count;
    } // consume_count：返回验证码消费调用次数

    std::string last_phone() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_phone;
    } // last_phone：返回最近一次验证码调用收到的手机号

private:
    mutable std::mutex _mutex;
    im::user::RequestPhoneCodeResult _request_result{
        im::user::RequestPhoneCodeResult::issued};
    im::user::ConsumePhoneCodeResult _consume_result{
        im::user::ConsumePhoneCodeResult::consumed};
    std::string _issued_code_id{"phone-code-id"};
    std::string _last_phone;
    std::string _last_code_id;
    std::string _last_code;
    int _request_count{0};
    int _consume_count{0};
    bool _throw_on_request{false};
};

class ControlledPhoneRepository final : public im::user::UserRepository {
public:
    im::user::NicknameLookupResult CheckNickname(const std::string&) override {
        return im::user::NicknameLookupResult::storage_error;
    } // CheckNickname：手机号测试替身不支持用户名预查询

    im::user::CreateUserResult CreateUser(
        const std::string&,
        const std::string&,
        const std::string&) override {
        return im::user::CreateUserResult::storage_error;
    } // CreateUser：手机号测试替身不支持用户名注册

    im::user::CreateUserResult CreateUserByPhone(
        const std::string& user_id,
        const std::string& phone,
        im::user::UserProfileRecord* created_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_create_count;
        if (_create_result == im::user::CreateUserResult::created &&
            created_profile != nullptr) {
            created_profile->user_id = user_id;
            created_profile->nickname = user_id;
            created_profile->phone = phone;
        }
        return created_profile == nullptr
            ? im::user::CreateUserResult::storage_error
            : _create_result;
    } // CreateUserByPhone：记录手机号用户创建并返回指定持久化结果

    im::user::UserAuthLookupResult FindAuthByNickname(
        const std::string&,
        im::user::UserAuthRecord*) override {
        return im::user::UserAuthLookupResult::not_found;
    } // FindAuthByNickname：手机号测试替身不提供用户名认证记录

    im::user::UserProfileLookupResult FindProfileByPhone(
        const std::string& phone,
        im::user::UserProfileRecord* profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_phone_lookup_count;
        if (_phone_lookup_result == im::user::UserProfileLookupResult::found &&
            profile != nullptr) {
            *profile = _profile;
            profile->phone = phone;
        }
        return profile == nullptr
            ? im::user::UserProfileLookupResult::storage_error
            : _phone_lookup_result;
    } // FindProfileByPhone：记录手机号查询并返回指定资料或故障

    im::user::UserProfileLookupResult FindProfileById(
        const std::string&,
        im::user::UserProfileRecord* profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_id_lookup_result == im::user::UserProfileLookupResult::found &&
            profile != nullptr) {
            *profile = _profile;
        }
        return profile == nullptr
            ? im::user::UserProfileLookupResult::storage_error
            : _id_lookup_result;
    } // FindProfileById：返回换绑前可信用户资料的测试结果

    im::user::UserProfileLookupResult FindProfilesByIds(
        const std::vector<std::string>&,
        std::vector<im::user::UserProfileRecord>*) override {
        return im::user::UserProfileLookupResult::storage_error;
    } // FindProfilesByIds：手机号测试替身不支持批量资料查询

    im::user::UserProfileUpdateResult UpdateNickname(
        const std::string&,
        const std::string&,
        im::user::UserProfileRecord*) override {
        return im::user::UserProfileUpdateResult::storage_error;
    } // UpdateNickname：手机号测试替身不支持昵称修改

    im::user::UserProfileUpdateResult UpdateDescription(
        const std::string&,
        const std::string&,
        im::user::UserProfileRecord*) override {
        return im::user::UserProfileUpdateResult::storage_error;
    } // UpdateDescription：手机号测试替身不支持签名修改

    im::user::UserProfileUpdateResult UpdateAvatarId(
        const std::string&,
        const std::string&,
        im::user::UserProfileRecord*) override {
        return im::user::UserProfileUpdateResult::storage_error;
    } // UpdateAvatarId：手机号测试替身不支持头像修改

    im::user::UserProfileUpdateResult UpdatePhone(
        const std::string& user_id,
        const std::string& phone,
        im::user::UserProfileRecord* updated_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_update_count;
        if (_update_result == im::user::UserProfileUpdateResult::updated &&
            updated_profile != nullptr) {
            *updated_profile = _profile;
            updated_profile->user_id = user_id;
            updated_profile->phone = phone;
        }
        return updated_profile == nullptr
            ? im::user::UserProfileUpdateResult::storage_error
            : _update_result;
    } // UpdatePhone：记录手机号字段更新并返回指定结果和完整资料

    void create_result(im::user::CreateUserResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _create_result = result;
    } // create_result：设置手机号创建持久化结果

    void phone_lookup_result(im::user::UserProfileLookupResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _phone_lookup_result = result;
    } // phone_lookup_result：设置手机号资料查询结果

    void id_lookup_result(im::user::UserProfileLookupResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _id_lookup_result = result;
    } // id_lookup_result：设置可信用户 ID 查询结果

    void update_result(im::user::UserProfileUpdateResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _update_result = result;
    } // update_result：设置手机号字段更新结果

    void profile(im::user::UserProfileRecord value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _profile = std::move(value);
        _phone_lookup_result = im::user::UserProfileLookupResult::found;
        _id_lookup_result = im::user::UserProfileLookupResult::found;
    } // profile：设置手机号登录或换绑查询命中的完整资料

    int create_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _create_count;
    } // create_count：返回手机号创建调用次数

    int update_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _update_count;
    } // update_count：返回手机号字段更新调用次数

private:
    mutable std::mutex _mutex;
    im::user::CreateUserResult _create_result{im::user::CreateUserResult::created};
    im::user::UserProfileLookupResult _phone_lookup_result{
        im::user::UserProfileLookupResult::not_found};
    im::user::UserProfileLookupResult _id_lookup_result{
        im::user::UserProfileLookupResult::not_found};
    im::user::UserProfileUpdateResult _update_result{
        im::user::UserProfileUpdateResult::updated};
    im::user::UserProfileRecord _profile;
    int _create_count{0};
    int _phone_lookup_count{0};
    int _update_count{0};
};

class ControlledIndexWriter final : public im::user::UserIndexWriter {
public:
    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_call_count;
        _profile = {user_id, nickname, description, phone, avatar_id};
        return _result;
    } // AppendData：记录手机号资料索引写入并返回测试指定结果

    void result(bool value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _result = value;
    } // result：设置 Elasticsearch 测试替身写入结果

    int call_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _call_count;
    } // call_count：返回索引写入调用次数

    im::user::UserProfileRecord profile() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _profile;
    } // profile：返回最近写入索引的完整手机号资料

private:
    mutable std::mutex _mutex;
    bool _result{true};
    int _call_count{0};
    im::user::UserProfileRecord _profile;
};

class ControlledLoginState final : public im::user::UserLoginState {
public:
    im::user::CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_call_count;
        _last_user_id = user_id;
        _last_session_id = session_id;
        return _result;
    } // CreateLogin：记录手机号登录的用户与会话并返回指定 B1 结果

    void result(im::user::CreateLoginResult value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _result = value;
    } // result：设置 B1 登录状态替身返回结果

    int call_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _call_count;
    } // call_count：返回创建登录状态调用次数

    std::string last_user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_user_id;
    } // last_user_id：返回最近创建登录状态的用户 ID

private:
    mutable std::mutex _mutex;
    im::user::CreateLoginResult _result{im::user::CreateLoginResult::created};
    int _call_count{0};
    std::string _last_user_id;
    std::string _last_session_id;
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
    if (::bind(
            socket_fd,
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)) != 0) {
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
} // FindAvailablePort：向操作系统申请手机号 brpc 测试使用的临时端口

class RunningPhoneService final {
public:
    RunningPhoneService(
        std::shared_ptr<ControlledPhoneRepository> repository,
        std::shared_ptr<ControlledIndexWriter> index_writer,
        std::shared_ptr<ControlledLoginState> login_state,
        std::shared_ptr<ControlledPhoneVerification> verification)
        : _repository(std::move(repository)),
          _index_writer(std::move(index_writer)),
          _login_state(std::move(login_state)),
          _verification(std::move(verification)),
          _service(
              _repository,
              _index_writer,
              _login_state,
              nullptr,
              nullptr,
              _verification) {
    } // RunningPhoneService：组装带可控手机号依赖的用户 RPC 测试服务

    ~RunningPhoneService() {
        if (_running) {
            _server.Stop(0);
            _server.Join();
        }
    } // ~RunningPhoneService：停止并等待手机号 RPC 测试服务退出

    bool Start() {
        if (_server.AddService(&_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }
        _port = FindAvailablePort();
        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;
        _running = _port > 0 && _server.Start(_port, &options) == 0;
        return _running;
    } // Start：在临时端口启动手机号用户 brpc 测试服务

    bool InitializeChannel(brpc::Channel* channel) const {
        brpc::ChannelOptions options;
        options.protocol = "baidu_std";
        options.connect_timeout_ms = 500;
        options.timeout_ms = 500;
        options.max_retry = 0;
        const std::string address = "127.0.0.1:" + std::to_string(_port);
        return channel != nullptr && channel->Init(address.c_str(), &options) == 0;
    } // InitializeChannel：连接当前手机号用户 RPC 测试服务

private:
    std::shared_ptr<ControlledPhoneRepository> _repository;
    std::shared_ptr<ControlledIndexWriter> _index_writer;
    std::shared_ptr<ControlledLoginState> _login_state;
    std::shared_ptr<ControlledPhoneVerification> _verification;
    im::user::UserServiceImpl _service;
    brpc::Server _server;
    int _port{-1};
    bool _running{false};
};

struct PhoneFixture {
    std::shared_ptr<ControlledPhoneRepository> repository{
        std::make_shared<ControlledPhoneRepository>()};
    std::shared_ptr<ControlledIndexWriter> index_writer{
        std::make_shared<ControlledIndexWriter>()};
    std::shared_ptr<ControlledLoginState> login_state{
        std::make_shared<ControlledLoginState>()};
    std::shared_ptr<ControlledPhoneVerification> verification{
        std::make_shared<ControlledPhoneVerification>()};
};

bite_im::PhoneVerifyCodeRsp RequestCode(
    bite_im::UserService_Stub* stub,
    const std::string& phone) {
    bite_im::PhoneVerifyCodeReq request;
    request.set_request_id("phone-code-request");
    request.set_phone_number(phone);
    bite_im::PhoneVerifyCodeRsp response;
    brpc::Controller controller;
    stub->GetPhoneVerifyCode(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RequestCode：通过 brpc 请求一次手机号验证码并返回业务响应

bite_im::PhoneRegisterRsp RegisterPhone(
    bite_im::UserService_Stub* stub,
    const std::string& phone,
    const std::string& code = "1234") {
    bite_im::PhoneRegisterReq request;
    request.set_request_id("phone-register-request");
    request.set_phone_number(phone);
    request.set_verify_code_id("phone-code-id");
    request.set_verify_code(code);
    bite_im::PhoneRegisterRsp response;
    brpc::Controller controller;
    stub->PhoneRegister(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RegisterPhone：通过 brpc 发起手机号注册并返回业务响应

bite_im::PhoneLoginRsp LoginPhone(
    bite_im::UserService_Stub* stub,
    const std::string& phone,
    const std::string& code = "1234") {
    bite_im::PhoneLoginReq request;
    request.set_request_id("phone-login-request");
    request.set_phone_number(phone);
    request.set_verify_code_id("phone-code-id");
    request.set_verify_code(code);
    bite_im::PhoneLoginRsp response;
    brpc::Controller controller;
    stub->PhoneLogin(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // LoginPhone：通过 brpc 发起手机号登录并返回业务响应

bite_im::SetUserPhoneNumberRsp RebindPhone(
    bite_im::UserService_Stub* stub,
    const std::string& user_id,
    const std::string& phone) {
    bite_im::SetUserPhoneNumberReq request;
    request.set_request_id("phone-rebind-request");
    if (!user_id.empty()) {
        request.set_user_id(user_id);
    }
    request.set_phone_number(phone);
    request.set_phone_verify_code_id("phone-code-id");
    request.set_phone_verify_code("1234");
    bite_im::SetUserPhoneNumberRsp response;
    brpc::Controller controller;
    stub->SetUserPhoneNumber(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RebindPhone：通过 brpc 使用可信用户 ID 发起手机号换绑并返回业务响应

template <typename Function>
void WithPhoneStub(PhoneFixture* fixture, Function function) {
    ASSERT_NE(fixture, nullptr);
    RunningPhoneService server(
        fixture->repository,
        fixture->index_writer,
        fixture->login_state,
        fixture->verification);
    ASSERT_TRUE(server.Start());
    brpc::Channel channel;
    ASSERT_TRUE(server.InitializeChannel(&channel));
    bite_im::UserService_Stub stub(&channel);
    function(&stub);
} // WithPhoneStub：启动一次隔离手机号服务并把可用 Stub 交给测试函数

TEST(PhoneCodeRpcTest, IssuesCodeWithoutPlaintextAndRejectsInvalidPhone) {
    PhoneFixture fixture;
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        const auto valid = RequestCode(stub, "13800138000");
        EXPECT_TRUE(valid.success());
        EXPECT_EQ(valid.verify_code_id(), "phone-code-id");
        EXPECT_EQ(fixture.verification->last_phone(), "13800138000");

        const auto invalid = RequestCode(stub, "12800138000");
        EXPECT_FALSE(invalid.success());
        EXPECT_TRUE(invalid.verify_code_id().empty());
        EXPECT_EQ(fixture.verification->request_count(), 1);
    });
} // IssuesCodeWithoutPlaintextAndRejectsInvalidPhone：验证成功只返回 ID 且非法手机号不触发发送

TEST(PhoneCodeRpcTest, MapsCooldownDeliveryStorageAndExceptionFailures) {
    PhoneFixture fixture;
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        fixture.verification->request_result(
            im::user::RequestPhoneCodeResult::cooldown);
        EXPECT_EQ(RequestCode(stub, "13800138000").errmsg(), "验证码发送过于频繁");
        fixture.verification->request_result(
            im::user::RequestPhoneCodeResult::delivery_error);
        EXPECT_EQ(RequestCode(stub, "13800138000").errmsg(), "验证码发送失败");
        fixture.verification->request_result(
            im::user::RequestPhoneCodeResult::storage_error);
        EXPECT_EQ(RequestCode(stub, "13800138000").errmsg(), "验证码服务暂不可用");
        fixture.verification->throw_on_request(true);
        EXPECT_EQ(RequestCode(stub, "13800138000").errmsg(), "验证码服务暂不可用");
    });
} // MapsCooldownDeliveryStorageAndExceptionFailures：验证签发各失败类型均无验证码 ID 泄露

TEST(PhoneRegistrationRpcTest, CreatesPhoneUserAndKeepsSuccessWhenIndexFails) {
    PhoneFixture fixture;
    fixture.index_writer->result(false);
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        const auto response = RegisterPhone(stub, "13800138000");
        EXPECT_TRUE(response.success());
        EXPECT_EQ(fixture.verification->consume_count(), 1);
        EXPECT_EQ(fixture.repository->create_count(), 1);
        ASSERT_EQ(fixture.index_writer->call_count(), 1);
        const auto indexed = fixture.index_writer->profile();
        EXPECT_EQ(indexed.phone, "13800138000");
        EXPECT_EQ(indexed.nickname, indexed.user_id);
    });
} // CreatesPhoneUserAndKeepsSuccessWhenIndexFails：验证手机号注册以 MySQL 成功为权威并完整侧写 ES

TEST(PhoneRegistrationRpcTest, ConsumesBeforeMappingConflictAndStorageFailures) {
    PhoneFixture fixture;
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        fixture.repository->create_result(im::user::CreateUserResult::already_exists);
        EXPECT_EQ(RegisterPhone(stub, "13800138000").errmsg(), "手机号已注册");
        fixture.repository->create_result(im::user::CreateUserResult::storage_error);
        EXPECT_EQ(RegisterPhone(stub, "13800138000").errmsg(), "注册服务暂不可用");
        EXPECT_EQ(fixture.verification->consume_count(), 2);
        EXPECT_EQ(fixture.index_writer->call_count(), 0);
    });
} // ConsumesBeforeMappingConflictAndStorageFailures：验证唯一冲突和存储故障发生后凭证均不恢复

TEST(PhoneRegistrationRpcTest, RejectsMalformedMissingAndCrossPhoneCredentials) {
    PhoneFixture fixture;
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        EXPECT_FALSE(RegisterPhone(stub, "13800138000", "12x4").success());
        fixture.verification->consume_result(
            im::user::ConsumePhoneCodeResult::missing);
        EXPECT_EQ(RegisterPhone(stub, "13800138000").errmsg(), "手机号或验证码错误");
        fixture.verification->consume_result(
            im::user::ConsumePhoneCodeResult::mismatch);
        EXPECT_EQ(RegisterPhone(stub, "13900139000").errmsg(), "手机号或验证码错误");
        EXPECT_EQ(fixture.repository->create_count(), 0);
    });
} // RejectsMalformedMissingAndCrossPhoneCredentials：验证无效、缺失和手机号不匹配凭证不能创建用户

TEST(PhoneLoginRpcTest, CreatesB1SessionAfterConsumingCredential) {
    PhoneFixture fixture;
    fixture.repository->profile({"phone-user", "phone-user", "", "", ""});
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        const auto response = LoginPhone(stub, "13800138000");
        EXPECT_TRUE(response.success());
        EXPECT_FALSE(response.login_session_id().empty());
        EXPECT_EQ(fixture.verification->consume_count(), 1);
        EXPECT_EQ(fixture.login_state->call_count(), 1);
        EXPECT_EQ(fixture.login_state->last_user_id(), "phone-user");
    });
} // CreatesB1SessionAfterConsumingCredential：验证手机号登录消费凭证后复用 B1 创建会话

TEST(PhoneLoginRpcTest, HidesMissingUserAndWrongCodeBehindSameError) {
    PhoneFixture fixture;
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        fixture.verification->consume_result(
            im::user::ConsumePhoneCodeResult::mismatch);
        const auto wrong_code = LoginPhone(stub, "13800138000");
        fixture.verification->consume_result(
            im::user::ConsumePhoneCodeResult::consumed);
        fixture.repository->phone_lookup_result(
            im::user::UserProfileLookupResult::not_found);
        const auto missing_user = LoginPhone(stub, "13800138000");
        EXPECT_FALSE(wrong_code.success());
        EXPECT_EQ(wrong_code.errmsg(), missing_user.errmsg());
        EXPECT_TRUE(missing_user.login_session_id().empty());
    });
} // HidesMissingUserAndWrongCodeBehindSameError：验证手机号存在性不会通过公开错误被枚举

TEST(PhoneLoginRpcTest, DoesNotRestoreCredentialWhenAlreadyOnlineOrRedisFails) {
    PhoneFixture fixture;
    fixture.repository->profile({"phone-user", "phone-user", "", "", ""});
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        fixture.login_state->result(im::user::CreateLoginResult::already_online);
        EXPECT_EQ(LoginPhone(stub, "13800138000").errmsg(), "用户已在其他地方登录");
        fixture.login_state->result(im::user::CreateLoginResult::storage_error);
        EXPECT_EQ(LoginPhone(stub, "13800138000").errmsg(), "登录服务暂不可用");
        EXPECT_EQ(fixture.verification->consume_count(), 2);
    });
} // DoesNotRestoreCredentialWhenAlreadyOnlineOrRedisFails：验证 B1 失败后已消费凭证不会恢复

TEST(PhoneRebindRpcTest, RequiresTrustedIdentityAndMakesSamePhoneIdempotent) {
    PhoneFixture fixture;
    fixture.repository->profile(
        {"phone-user", "nick", "description", "13800138000", "avatar"});
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        EXPECT_EQ(RebindPhone(stub, "", "13800138000").errmsg(), "用户身份无效");
        EXPECT_EQ(fixture.verification->consume_count(), 0);
        const auto response = RebindPhone(stub, "phone-user", "13800138000");
        EXPECT_TRUE(response.success());
        EXPECT_EQ(fixture.verification->consume_count(), 1);
        EXPECT_EQ(fixture.repository->update_count(), 0);
    });
} // RequiresTrustedIdentityAndMakesSamePhoneIdempotent：验证换绑可信身份与原手机号消费后幂等成功

TEST(PhoneRebindRpcTest, UpdatesOnlyPhoneAndMapsConflictStorageAndIndexFailure) {
    PhoneFixture fixture;
    fixture.repository->profile(
        {"phone-user", "nick", "description", "13800138000", "avatar"});
    fixture.index_writer->result(false);
    WithPhoneStub(&fixture, [&](bite_im::UserService_Stub* stub) {
        EXPECT_TRUE(RebindPhone(stub, "phone-user", "13900139000").success());
        ASSERT_EQ(fixture.index_writer->call_count(), 1);
        const auto indexed = fixture.index_writer->profile();
        EXPECT_EQ(indexed.phone, "13900139000");
        EXPECT_EQ(indexed.nickname, "nick");
        EXPECT_EQ(indexed.description, "description");
        EXPECT_EQ(indexed.avatar_id, "avatar");

        fixture.repository->update_result(
            im::user::UserProfileUpdateResult::already_exists);
        EXPECT_EQ(RebindPhone(stub, "phone-user", "13700137000").errmsg(), "手机号已被使用");
        fixture.repository->update_result(
            im::user::UserProfileUpdateResult::storage_error);
        EXPECT_EQ(RebindPhone(stub, "phone-user", "13600136000").errmsg(), "资料服务暂不可用");
    });
} // UpdatesOnlyPhoneAndMapsConflictStorageAndIndexFailure：验证字段级换绑、唯一冲突和 ES 尽力同步

} // namespace
