#include "im/odb/database_factory.h"
#include "im/user/odb_user_repository.h"
#include "im/user/password_hasher.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_login_state.h"
#include "im/user/user_service_impl.h"
#include "im/user/user_table.h"
#include "user.pb.h"

#include <gtest/gtest.h>

#include <odb/schema-catalog.hxx>
#include <odb/transaction.hxx>

#include <unistd.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace {

class SuccessfulUserIndexWriter final : public im::user::UserIndexWriter {
public:
    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) override {
        return !user_id.empty() && phone.empty() && !nickname.empty() &&
            description.empty() && avatar_id.empty();
    } // AppendData：为真实 MySQL 测试提供不访问 Elasticsearch 的成功索引替身
};

class SuccessfulUserLoginState final : public im::user::UserLoginState {
public:
    im::user::CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) override {
        return user_id.empty() || session_id.empty()
            ? im::user::CreateLoginResult::storage_error
            : im::user::CreateLoginResult::created;
    } // CreateLogin：为真实 MySQL 测试提供不访问 Redis 的成功登录状态替身
};

class TestClosure final : public google::protobuf::Closure {
public:
    void Run() override {
        _called = true;
    } // Run：记录用户注册服务已经执行完成回调

    bool called() const {
        return _called;
    } // called：返回测试完成回调是否已经被调用

private:
    bool _called{false};
};

class UserRegistrationMysqlTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_MYSQL_HOST");
        const char* user = std::getenv("IM_MYSQL_USER");
        const char* password = std::getenv("IM_MYSQL_PSWD");
        if (host == nullptr || user == nullptr || password == nullptr) {
            GTEST_SKIP()
                << "未设置 IM_MYSQL_HOST/IM_MYSQL_USER/IM_MYSQL_PSWD，跳过真实注册测试";
            return;
        }

        const char* port_value = std::getenv("IM_MYSQL_PORT");
        const int port = port_value == nullptr ? 3306 : std::atoi(port_value);
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        _database_name = "im_registration_test_" + std::to_string(::getpid()) +
            "_" + std::to_string(nonce);
        _admin_database = im::odb::DatabaseFactory::Create(
            user, password, host, "mysql", "utf8mb4", port, 1);
        {
            ::odb::transaction transaction(_admin_database->begin());
            _admin_database->execute(
                ("CREATE DATABASE `" + _database_name + "`").c_str());
            transaction.commit();
        }

        _database = im::odb::DatabaseFactory::Create(
            user, password, host, _database_name, "utf8mb4", port, 4);
        {
            ::odb::transaction transaction(_database->begin());
            ::odb::schema_catalog::create_schema(*_database);
            transaction.commit();
        }
    } // SetUp：按环境变量创建独立 MySQL 数据库并初始化真实注册表结构

    void TearDown() override {
        if (_admin_database == nullptr) {
            return;
        }

        ::odb::transaction transaction(_admin_database->begin());
        _admin_database->execute(
            ("DROP DATABASE IF EXISTS `" + _database_name + "`").c_str());
        transaction.commit();
    } // TearDown：精确删除当前测试创建的 MySQL 数据库避免污染其他用户数据

    std::shared_ptr<im::user::OdbUserRepository> MakeRepository() const {
        auto table = std::make_shared<im::user::UserTable>(_database);
        return std::make_shared<im::user::OdbUserRepository>(std::move(table));
    } // MakeRepository：基于同一测试数据库创建可模拟服务重启的独立 ODB 仓储

    bite_im::UserRegisterRsp Register(
        im::user::UserServiceImpl* service,
        const std::string& request_id,
        const std::string& nickname,
        const std::string& password) const {
        bite_im::UserRegisterReq request;
        request.set_request_id(request_id);
        request.set_nickname(nickname);
        request.set_password(password);
        bite_im::UserRegisterRsp response;
        TestClosure done;
        service->UserRegister(nullptr, &request, &response, &done);
        EXPECT_TRUE(done.called());
        return response;
    } // Register：直接调用服务实现完成一次不绕过业务校验的真实 MySQL 注册

    bite_im::UserLoginRsp Login(
        im::user::UserServiceImpl* service,
        const std::string& request_id,
        const std::string& nickname,
        const std::string& password) const {
        bite_im::UserLoginReq request;
        request.set_request_id(request_id);
        request.set_nickname(nickname);
        request.set_password(password);
        bite_im::UserLoginRsp response;
        TestClosure done;
        service->UserLogin(nullptr, &request, &response, &done);
        EXPECT_TRUE(done.called());
        return response;
    } // Login：直接调用服务实现完成一次使用真实 MySQL 密码摘要的登录

    std::shared_ptr<::odb::core::database> _database;
    std::shared_ptr<::odb::core::database> _admin_database;
    std::string _database_name;
};

TEST_F(UserRegistrationMysqlTest, PersistsHashAndRejectsAcrossServiceInstances) {
    const auto hasher = std::make_shared<im::user::PasswordHasher>(1000U);
    const auto index_writer = std::make_shared<SuccessfulUserIndexWriter>();
    const auto login_state = std::make_shared<SuccessfulUserLoginState>();
    im::user::UserServiceImpl first_service(
        MakeRepository(), index_writer, login_state, hasher);
    const auto first_response =
        Register(&first_service, "mysql-register-1", "mysql_user_01", "Pass123");
    ASSERT_TRUE(first_response.success()) << first_response.errmsg();

    im::user::UserTable table(_database);
    const auto persisted = table.SelectByNickname("mysql_user_01");
    ASSERT_NE(persisted, nullptr);
    EXPECT_FALSE(persisted->user_id().empty());
    EXPECT_NE(persisted->password(), "Pass123");
    EXPECT_TRUE(hasher->Verify("Pass123", persisted->password()));

    im::user::UserServiceImpl restarted_service(
        MakeRepository(), index_writer, login_state, hasher);
    const auto duplicate_response =
        Register(&restarted_service, "mysql-register-2", "mysql_user_01", "Other456");
    EXPECT_FALSE(duplicate_response.success());
    EXPECT_EQ(duplicate_response.errmsg(), "用户名已存在");
} // PersistsHashAndRejectsAcrossServiceInstances：验证密码摘要持久化且新服务实例仍能预查询重复昵称

TEST_F(UserRegistrationMysqlTest, UniqueIndexResolvesConcurrentCreateRace) {
    auto first_repository = MakeRepository();
    auto second_repository = MakeRepository();
    ASSERT_EQ(
        first_repository->CheckNickname("mysql_race_01"),
        im::user::NicknameLookupResult::available);
    ASSERT_EQ(
        second_repository->CheckNickname("mysql_race_01"),
        im::user::NicknameLookupResult::available);

    std::array<im::user::CreateUserResult, 2U> results{};
    std::thread first_thread([&first_repository, &results]() {
        results[0] = first_repository->CreateUser(
            "race-user-1", "mysql_race_01", "encoded-password-1");
    });
    std::thread second_thread([&second_repository, &results]() {
        results[1] = second_repository->CreateUser(
            "race-user-2", "mysql_race_01", "encoded-password-2");
    });
    first_thread.join();
    second_thread.join();

    const int created_count =
        (results[0] == im::user::CreateUserResult::created ? 1 : 0) +
        (results[1] == im::user::CreateUserResult::created ? 1 : 0);
    const int conflict_count =
        (results[0] == im::user::CreateUserResult::already_exists ? 1 : 0) +
        (results[1] == im::user::CreateUserResult::already_exists ? 1 : 0);
    EXPECT_EQ(created_count, 1);
    EXPECT_EQ(conflict_count, 1);
} // UniqueIndexResolvesConcurrentCreateRace：验证两个预查询均可用时数据库唯一索引仍只允许一个创建成功

TEST_F(UserRegistrationMysqlTest, LogsInAcrossServiceInstancesWithPersistedHash) {
    const auto hasher = std::make_shared<im::user::PasswordHasher>(1000U);
    const auto index_writer = std::make_shared<SuccessfulUserIndexWriter>();
    const auto login_state = std::make_shared<SuccessfulUserLoginState>();
    im::user::UserServiceImpl registration_service(
        MakeRepository(), index_writer, login_state, hasher);
    ASSERT_TRUE(Register(
        &registration_service,
        "mysql-login-register",
        "mysql_login_01",
        "Pass123").success());

    im::user::UserServiceImpl login_service(
        MakeRepository(), index_writer, login_state, hasher);
    const auto success = Login(
        &login_service, "mysql-login-success", "mysql_login_01", "Pass123");
    const auto wrong = Login(
        &login_service, "mysql-login-wrong", "mysql_login_01", "Wrong456");
    EXPECT_TRUE(success.success()) << success.errmsg();
    EXPECT_FALSE(success.login_session_id().empty());
    EXPECT_FALSE(wrong.success());
    EXPECT_EQ(wrong.errmsg(), "用户名或密码错误");
} // LogsInAcrossServiceInstancesWithPersistedHash：验证重启后的服务能用 MySQL 持久化摘要登录且拒绝错误密码

} // namespace
