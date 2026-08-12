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
#include <atomic>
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

    bite_im::GetUserInfoRsp GetProfile(
        im::user::UserServiceImpl* service,
        const std::string& request_id,
        const std::string& user_id) const {
        bite_im::GetUserInfoReq request;
        request.set_request_id(request_id);
        request.set_user_id(user_id);
        bite_im::GetUserInfoRsp response;
        TestClosure done;
        service->GetUserInfo(nullptr, &request, &response, &done);
        EXPECT_TRUE(done.called());
        return response;
    } // GetProfile：直接调用服务实现按可信用户 ID 查询真实 MySQL 资料

    bite_im::SetUserNicknameRsp SetNickname(
        im::user::UserServiceImpl* service,
        const std::string& request_id,
        const std::string& user_id,
        const std::string& nickname) const {
        bite_im::SetUserNicknameReq request;
        request.set_request_id(request_id);
        request.set_user_id(user_id);
        request.set_nickname(nickname);
        bite_im::SetUserNicknameRsp response;
        TestClosure done;
        service->SetUserNickname(nullptr, &request, &response, &done);
        EXPECT_TRUE(done.called());
        return response;
    } // SetNickname：直接调用服务实现字段级修改真实 MySQL 昵称

    bite_im::SetUserDescriptionRsp SetDescription(
        im::user::UserServiceImpl* service,
        const std::string& request_id,
        const std::string& user_id,
        const std::string& description) const {
        bite_im::SetUserDescriptionReq request;
        request.set_request_id(request_id);
        request.set_user_id(user_id);
        request.set_description(description);
        bite_im::SetUserDescriptionRsp response;
        TestClosure done;
        service->SetUserDescription(nullptr, &request, &response, &done);
        EXPECT_TRUE(done.called());
        return response;
    } // SetDescription：直接调用服务实现字段级修改真实 MySQL 签名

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

TEST_F(UserRegistrationMysqlTest, ProfileUpdatesPersistAcrossServiceInstances) {
    const auto hasher = std::make_shared<im::user::PasswordHasher>(1000U);
    const auto index_writer = std::make_shared<SuccessfulUserIndexWriter>();
    const auto login_state = std::make_shared<SuccessfulUserLoginState>();
    auto first_repository = MakeRepository();
    im::user::UserServiceImpl first_service(
        first_repository, index_writer, login_state, hasher);
    ASSERT_TRUE(Register(
        &first_service,
        "mysql-profile-register",
        "mysql_profile_1",
        "Pass123").success());

    im::user::UserAuthRecord auth_record;
    ASSERT_EQ(
        first_repository->FindAuthByNickname("mysql_profile_1", &auth_record),
        im::user::UserAuthLookupResult::found);
    ASSERT_TRUE(SetNickname(
        &first_service,
        "mysql-profile-nickname",
        auth_record.user_id,
        "profile_new").success());
    ASSERT_TRUE(SetDescription(
        &first_service,
        "mysql-profile-description",
        auth_record.user_id,
        "持久化签名").success());

    auto restarted_repository = MakeRepository();
    im::user::UserServiceImpl restarted_service(
        restarted_repository, index_writer, login_state, hasher);
    const auto profile = GetProfile(
        &restarted_service, "mysql-profile-get", auth_record.user_id);
    ASSERT_TRUE(profile.success()) << profile.errmsg();
    EXPECT_EQ(profile.user_info().nickname(), "profile_new");
    EXPECT_EQ(profile.user_info().description(), "持久化签名");

    im::user::UserAuthRecord renamed_auth;
    EXPECT_EQ(
        restarted_repository->FindAuthByNickname("mysql_profile_1", &renamed_auth),
        im::user::UserAuthLookupResult::not_found);
    EXPECT_EQ(
        restarted_repository->FindAuthByNickname("profile_new", &renamed_auth),
        im::user::UserAuthLookupResult::found);
} // ProfileUpdatesPersistAcrossServiceInstances：验证昵称和签名修改持久化且新昵称继续用于登录查询

TEST_F(UserRegistrationMysqlTest, ConcurrentProfileFieldsPreserveBothUpdates) {
    auto first_repository = MakeRepository();
    auto second_repository = MakeRepository();
    ASSERT_EQ(
        first_repository->CreateUser(
            "profile-race-user", "profile_race", "encoded-password"),
        im::user::CreateUserResult::created);

    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    im::user::UserProfileUpdateResult nickname_result{};
    im::user::UserProfileUpdateResult description_result{};
    im::user::UserProfileRecord nickname_profile;
    im::user::UserProfileRecord description_profile;
    std::thread nickname_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        nickname_result = first_repository->UpdateNickname(
            "profile-race-user", "profile_race_2", &nickname_profile);
    });
    std::thread description_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        description_result = second_repository->UpdateDescription(
            "profile-race-user", "并发签名", &description_profile);
    });
    while (ready.load() != 2) {
        std::this_thread::yield();
    }
    start.store(true);
    nickname_thread.join();
    description_thread.join();

    EXPECT_EQ(nickname_result, im::user::UserProfileUpdateResult::updated);
    EXPECT_EQ(description_result, im::user::UserProfileUpdateResult::updated);
    im::user::UserProfileRecord final_profile;
    ASSERT_EQ(
        MakeRepository()->FindProfileById("profile-race-user", &final_profile),
        im::user::UserProfileLookupResult::found);
    EXPECT_EQ(final_profile.nickname, "profile_race_2");
    EXPECT_EQ(final_profile.description, "并发签名");
} // ConcurrentProfileFieldsPreserveBothUpdates：验证 ODB 乐观并发重试不会让昵称和签名互相覆盖

TEST_F(UserRegistrationMysqlTest, ConcurrentAvatarAndDescriptionPreserveBothUpdates) {
    auto first_repository = MakeRepository();
    auto second_repository = MakeRepository();
    ASSERT_EQ(
        first_repository->CreateUser(
            "avatar-race-user", "avatar_race", "encoded-password"),
        im::user::CreateUserResult::created);

    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    im::user::UserProfileUpdateResult avatar_result{};
    im::user::UserProfileUpdateResult description_result{};
    im::user::UserProfileRecord avatar_profile;
    im::user::UserProfileRecord description_profile;
    std::thread avatar_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        avatar_result = first_repository->UpdateAvatarId(
            "avatar-race-user", "avatar-concurrent", &avatar_profile);
    });
    std::thread description_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        description_result = second_repository->UpdateDescription(
            "avatar-race-user", "头像并发签名", &description_profile);
    });
    while (ready.load() != 2) {
        std::this_thread::yield();
    }
    start.store(true);
    avatar_thread.join();
    description_thread.join();

    EXPECT_EQ(avatar_result, im::user::UserProfileUpdateResult::updated);
    EXPECT_EQ(description_result, im::user::UserProfileUpdateResult::updated);
    im::user::UserProfileRecord final_profile;
    ASSERT_EQ(
        MakeRepository()->FindProfileById("avatar-race-user", &final_profile),
        im::user::UserProfileLookupResult::found);
    EXPECT_EQ(final_profile.avatar_id, "avatar-concurrent");
    EXPECT_EQ(final_profile.description, "头像并发签名");
} // ConcurrentAvatarAndDescriptionPreserveBothUpdates：验证头像和签名乐观并发更新不会互相覆盖

TEST_F(UserRegistrationMysqlTest, PhoneUniqueIndexResolvesConcurrentRegistration) {
    auto first_repository = MakeRepository();
    auto second_repository = MakeRepository();
    std::array<im::user::CreateUserResult, 2U> results{
        im::user::CreateUserResult::storage_error,
        im::user::CreateUserResult::storage_error};
    std::array<im::user::UserProfileRecord, 2U> profiles;

    std::thread first([&]() {
        results[0] = first_repository->CreateUserByPhone(
            "phone-race-user-1", "13800138000", &profiles[0]);
    });
    std::thread second([&]() {
        results[1] = second_repository->CreateUserByPhone(
            "phone-race-user-2", "13800138000", &profiles[1]);
    });
    first.join();
    second.join();

    const int created_count =
        (results[0] == im::user::CreateUserResult::created ? 1 : 0) +
        (results[1] == im::user::CreateUserResult::created ? 1 : 0);
    const int conflict_count =
        (results[0] == im::user::CreateUserResult::already_exists ? 1 : 0) +
        (results[1] == im::user::CreateUserResult::already_exists ? 1 : 0);
    EXPECT_EQ(created_count, 1);
    EXPECT_EQ(conflict_count, 1);

    im::user::UserProfileRecord stored_profile;
    ASSERT_EQ(
        MakeRepository()->FindProfileByPhone("13800138000", &stored_profile),
        im::user::UserProfileLookupResult::found);
    EXPECT_EQ(stored_profile.nickname, stored_profile.user_id);
    EXPECT_EQ(stored_profile.phone, "13800138000");
} // PhoneUniqueIndexResolvesConcurrentRegistration：验证并发手机号注册由 MySQL 唯一索引产生单一赢家

TEST_F(UserRegistrationMysqlTest, PhoneUpdatePreservesConcurrentFieldsAndMapsConflict) {
    auto first_repository = MakeRepository();
    auto second_repository = MakeRepository();
    im::user::UserProfileRecord created_profile;
    ASSERT_EQ(
        first_repository->CreateUserByPhone(
            "phone-update-user", "13800138000", &created_profile),
        im::user::CreateUserResult::created);
    ASSERT_EQ(
        first_repository->CreateUser(
            "phone-conflict-user", "phone_conflict", "encoded-password"),
        im::user::CreateUserResult::created);
    im::user::UserProfileRecord conflict_profile;
    ASSERT_EQ(
        first_repository->UpdatePhone(
            "phone-conflict-user", "13700137000", &conflict_profile),
        im::user::UserProfileUpdateResult::updated);

    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    im::user::UserProfileUpdateResult phone_result{};
    im::user::UserProfileUpdateResult description_result{};
    im::user::UserProfileRecord phone_profile;
    im::user::UserProfileRecord description_profile;
    std::thread phone_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        phone_result = first_repository->UpdatePhone(
            "phone-update-user", "13900139000", &phone_profile);
    });
    std::thread description_thread([&]() {
        ready.fetch_add(1);
        while (!start.load()) {
            std::this_thread::yield();
        }
        description_result = second_repository->UpdateDescription(
            "phone-update-user", "手机号并发签名", &description_profile);
    });
    while (ready.load() != 2) {
        std::this_thread::yield();
    }
    start.store(true);
    phone_thread.join();
    description_thread.join();

    EXPECT_EQ(phone_result, im::user::UserProfileUpdateResult::updated);
    EXPECT_EQ(description_result, im::user::UserProfileUpdateResult::updated);
    im::user::UserProfileRecord final_profile;
    ASSERT_EQ(
        MakeRepository()->FindProfileById("phone-update-user", &final_profile),
        im::user::UserProfileLookupResult::found);
    EXPECT_EQ(final_profile.phone, "13900139000");
    EXPECT_EQ(final_profile.description, "手机号并发签名");

    im::user::UserProfileRecord idempotent_profile;
    EXPECT_EQ(
        first_repository->UpdatePhone(
            "phone-update-user", "13900139000", &idempotent_profile),
        im::user::UserProfileUpdateResult::updated);
    im::user::UserProfileRecord rejected_profile;
    EXPECT_EQ(
        first_repository->UpdatePhone(
            "phone-update-user", "13700137000", &rejected_profile),
        im::user::UserProfileUpdateResult::already_exists);
} // PhoneUpdatePreservesConcurrentFieldsAndMapsConflict：验证字段级换绑保留并发资料、同号幂等并识别目标冲突

} // namespace
