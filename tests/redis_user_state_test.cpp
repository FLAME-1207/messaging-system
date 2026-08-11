#include "im/logging/logger.h"
#include "im/redis/online_status_store.h"
#include "im/redis/redis_client_factory.h"
#include "im/redis/session_store.h"
#include "im/redis/verification_code_store.h"
#ifdef IM_USER_LOGIN_REDIS_AVAILABLE
#include "im/user/redis_user_login_state.h"
#endif

#include <sw/redis++/redis++.h>

#include <gtest/gtest.h>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include <chrono>
#include <array>
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

int CurrentProcessId() {
#ifdef _WIN32
    return ::_getpid();
#else
    return ::getpid();
#endif
} // CurrentProcessId：跨平台取得进程号供 Redis 测试生成唯一 Key

int ReadIntegerEnvironment(const char* name, int default_value) {
    const char* text = std::getenv(name);
    if (text == nullptr || std::string(text).empty()) {
        return default_value;
    }
    std::size_t parsed_size = 0;
    const int value = std::stoi(text, &parsed_size);
    if (parsed_size != std::string(text).size()) {
        throw std::invalid_argument(std::string(name) + " must be an integer");
    }
    return value;
} // ReadIntegerEnvironment：读取并严格解析 Redis 测试整数环境变量

std::string BuildUniqueKeyPrefix() {
    const auto nonce = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "im_redis_test_" + std::to_string(CurrentProcessId()) + "_" +
        std::to_string(nonce);
} // BuildUniqueKeyPrefix：用进程号与纳秒时间构造低冲突测试 Key 前缀

class RedisUserStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_REDIS_HOST");
        if (host == nullptr || std::string(host).empty()) {
            FAIL() << "已启用 Redis 测试但未设置 IM_REDIS_HOST";
            return;
        }

        try {
            const int port = ReadIntegerEnvironment("IM_REDIS_PORT", 6379);
            const int database = ReadIntegerEnvironment("IM_REDIS_DB", 0);
            _client = im::redis::RedisClientFactory::Create(
                host, port, database, true);
            ASSERT_NE(_client, nullptr);
            ASSERT_EQ(_client->ping(), "PONG");

            _key_prefix = BuildUniqueKeyPrefix();
            _session_id = _key_prefix + "_session";
            _alternate_session_id = _key_prefix + "_alternate_session";
            _user_id = _key_prefix + "_user";
            _code_id = _key_prefix + "_code";
            _expiring_code_id = _key_prefix + "_expiring_code";
            CleanupKeys();
        } catch (const std::exception& exception) {
            FAIL() << "初始化 Redis 集成测试失败: " << exception.what();
        }
    } // SetUp：读取显式 Redis 环境、验证 PING 并生成当前测试的唯一 Key

    void TearDown() override {
        if (_client == nullptr) {
            return;
        }
        try {
            CleanupKeys();
        } catch (const std::exception& exception) {
            ADD_FAILURE() << "清理 Redis 测试 Key 失败: " << exception.what();
        }
    } // TearDown：无论测试结果如何都只删除当前测试创建的精确 Key

    void CleanupKeys() {
        if (_client == nullptr) {
            return;
        }
        if (!_session_id.empty()) {
            _client->del(_session_id);
        }
        if (!_alternate_session_id.empty()) {
            _client->del(_alternate_session_id);
        }
        if (!_user_id.empty()) {
            _client->del(_user_id);
        }
        if (!_code_id.empty()) {
            _client->del(_code_id);
        }
        if (!_expiring_code_id.empty()) {
            _client->del(_expiring_code_id);
        }
    } // CleanupKeys：逐个删除 Fixture 拥有的会话、状态与验证码 Key

    std::shared_ptr<::sw::redis::Redis> _client;
    std::string _key_prefix;
    std::string _session_id;
    std::string _alternate_session_id;
    std::string _user_id;
    std::string _code_id;
    std::string _expiring_code_id;
};

TEST_F(RedisUserStateTest, FactoryRejectsInvalidInputAndIsolatesConnectionFailure) {
    EXPECT_THROW(
        im::redis::RedisClientFactory::Create("", 6379, 0),
        std::invalid_argument);
    EXPECT_THROW(
        im::redis::RedisClientFactory::Create(" \t", 6379, 0),
        std::invalid_argument);
    EXPECT_THROW(
        im::redis::RedisClientFactory::Create("127.0.0.1", 0, 0),
        std::invalid_argument);
    EXPECT_THROW(
        im::redis::RedisClientFactory::Create("127.0.0.1", 65536, 0),
        std::invalid_argument);
    EXPECT_THROW(
        im::redis::RedisClientFactory::Create("127.0.0.1", 6379, -1),
        std::invalid_argument);

    im::redis::SessionStore missing_client(nullptr);
    EXPECT_FALSE(missing_client.Save(_session_id, _user_id));
    EXPECT_FALSE(missing_client.FindUserId(_session_id).has_value());
    EXPECT_FALSE(missing_client.Remove(_session_id));

    im::redis::OnlineStatusStore missing_status_client(nullptr);
    EXPECT_FALSE(missing_status_client.IsOnline(_user_id).has_value());

#ifdef IM_USER_LOGIN_REDIS_AVAILABLE
    auto unavailable_sessions =
        std::make_shared<im::redis::SessionStore>(nullptr);
    auto available_statuses =
        std::make_shared<im::redis::OnlineStatusStore>(_client);
    im::user::RedisUserLoginState compensating_login(
        unavailable_sessions, available_statuses);
    EXPECT_EQ(
        compensating_login.CreateLogin(_user_id, _session_id),
        im::user::CreateLoginResult::storage_error);
    const auto online_after_compensation =
        available_statuses->IsOnline(_user_id);
    ASSERT_TRUE(online_after_compensation.has_value());
    EXPECT_FALSE(*online_after_compensation);
#endif

    im::redis::VerificationCodeStore valid_client(_client);
    EXPECT_FALSE(valid_client.Save(_code_id, "1234", std::chrono::milliseconds{0}));

    const auto unavailable_client = im::redis::RedisClientFactory::Create(
        "127.0.0.1", 1, 0, true);
    im::redis::SessionStore unavailable_store(unavailable_client);
    EXPECT_FALSE(unavailable_store.Save(_session_id, _user_id));
} // FactoryRejectsInvalidInputAndIsolatesConnectionFailure：验证参数边界、连接故障与会话失败补偿均安全处理

TEST_F(RedisUserStateTest, SessionRoundTripOverwriteRemoveAndMissing) {
    im::redis::SessionStore sessions(_client);

    EXPECT_FALSE(sessions.Save("", _user_id));
    EXPECT_FALSE(sessions.Save(_session_id, ""));
    EXPECT_FALSE(sessions.FindUserId(_session_id).has_value());
    ASSERT_TRUE(sessions.Save(_session_id, _user_id));
    EXPECT_EQ(_client->ttl(_session_id), -1);

    const auto first_user_id = sessions.FindUserId(_session_id);
    ASSERT_TRUE(first_user_id.has_value());
    EXPECT_EQ(*first_user_id, _user_id);

    const std::string replacement_user_id = _user_id + "_replacement";
    ASSERT_TRUE(sessions.Save(_session_id, replacement_user_id));
    const auto replaced_user_id = sessions.FindUserId(_session_id);
    ASSERT_TRUE(replaced_user_id.has_value());
    EXPECT_EQ(*replaced_user_id, replacement_user_id);

    EXPECT_TRUE(sessions.Remove(_session_id));
    EXPECT_FALSE(sessions.FindUserId(_session_id).has_value());
    EXPECT_TRUE(sessions.Remove(_session_id));
} // SessionRoundTripOverwriteRemoveAndMissing：验证无 TTL 会话的保存、覆盖、查询和幂等删除闭环

TEST_F(RedisUserStateTest, OnlineStatusRoundTripAndIdempotence) {
    im::redis::OnlineStatusStore statuses(_client);

    EXPECT_FALSE(statuses.MarkOnline(""));
    EXPECT_FALSE(statuses.IsOnline("").has_value());

    const auto initially_online = statuses.IsOnline(_user_id);
    ASSERT_TRUE(initially_online.has_value());
    EXPECT_FALSE(*initially_online);

    ASSERT_TRUE(statuses.MarkOnline(_user_id));
    EXPECT_EQ(_client->ttl(_user_id), -1);
    const auto online = statuses.IsOnline(_user_id);
    ASSERT_TRUE(online.has_value());
    EXPECT_TRUE(*online);

    EXPECT_TRUE(statuses.MarkOnline(_user_id));
    const auto still_online = statuses.IsOnline(_user_id);
    ASSERT_TRUE(still_online.has_value());
    EXPECT_TRUE(*still_online);

    EXPECT_TRUE(statuses.MarkOffline(_user_id));
    const auto offline = statuses.IsOnline(_user_id);
    ASSERT_TRUE(offline.has_value());
    EXPECT_FALSE(*offline);
    EXPECT_TRUE(statuses.MarkOffline(_user_id));
} // OnlineStatusRoundTripAndIdempotence：验证在线、离线、重复操作和 Redis 故障可区分语义

TEST_F(RedisUserStateTest, VerificationCodeExpiresAndCanBeRemoved) {
    im::redis::VerificationCodeStore codes(_client);

    EXPECT_FALSE(codes.Save("", "1234"));
    EXPECT_FALSE(codes.Save(_code_id, ""));
    ASSERT_TRUE(codes.Save(_code_id, "1234"));
    const long long default_ttl = _client->ttl(_code_id);
    EXPECT_GE(default_ttl, 295);
    EXPECT_LE(default_ttl, 300);

    const auto first_code = codes.FindCode(_code_id);
    ASSERT_TRUE(first_code.has_value());
    EXPECT_EQ(*first_code, "1234");

    ASSERT_TRUE(codes.Save(_code_id, "5678"));
    const auto replaced_code = codes.FindCode(_code_id);
    ASSERT_TRUE(replaced_code.has_value());
    EXPECT_EQ(*replaced_code, "5678");

    EXPECT_TRUE(codes.Remove(_code_id));
    EXPECT_FALSE(codes.FindCode(_code_id).has_value());
    EXPECT_TRUE(codes.Remove(_code_id));

    ASSERT_TRUE(codes.Save(
        _expiring_code_id, "9012", std::chrono::milliseconds{250}));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
    while (std::chrono::steady_clock::now() < deadline &&
           _client->exists(_expiring_code_id) != 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds{25});
    }
    EXPECT_EQ(_client->exists(_expiring_code_id), 0);
    EXPECT_FALSE(codes.FindCode(_expiring_code_id).has_value());
} // VerificationCodeExpiresAndCanBeRemoved：验证默认 TTL、覆盖、幂等删除和短 TTL 自动过期

#ifdef IM_USER_LOGIN_REDIS_AVAILABLE
TEST_F(RedisUserStateTest, AtomicClaimAllowsOnlyOneConcurrentLogin) {
    auto sessions = std::make_shared<im::redis::SessionStore>(_client);
    auto statuses = std::make_shared<im::redis::OnlineStatusStore>(_client);
    im::user::RedisUserLoginState first_login(sessions, statuses);
    im::user::RedisUserLoginState second_login(sessions, statuses);
    std::array<im::user::CreateLoginResult, 2U> results{
        im::user::CreateLoginResult::storage_error,
        im::user::CreateLoginResult::storage_error};

    std::thread first_thread([&]() {
        results[0] = first_login.CreateLogin(_user_id, _session_id);
    });
    std::thread second_thread([&]() {
        results[1] = second_login.CreateLogin(
            _user_id, _alternate_session_id);
    });
    first_thread.join();
    second_thread.join();

    const int created_count =
        (results[0] == im::user::CreateLoginResult::created ? 1 : 0) +
        (results[1] == im::user::CreateLoginResult::created ? 1 : 0);
    const int online_count =
        (results[0] == im::user::CreateLoginResult::already_online ? 1 : 0) +
        (results[1] == im::user::CreateLoginResult::already_online ? 1 : 0);
    EXPECT_EQ(created_count, 1);
    EXPECT_EQ(online_count, 1);
    EXPECT_EQ(_client->ttl(_user_id), -1);

    const bool first_created =
        results[0] == im::user::CreateLoginResult::created;
    const std::string& created_session =
        first_created ? _session_id : _alternate_session_id;
    const std::string& rejected_session =
        first_created ? _alternate_session_id : _session_id;
    const auto stored_user_id = sessions->FindUserId(created_session);
    ASSERT_TRUE(stored_user_id.has_value());
    EXPECT_EQ(*stored_user_id, _user_id);
    EXPECT_FALSE(sessions->FindUserId(rejected_session).has_value());
} // AtomicClaimAllowsOnlyOneConcurrentLogin：验证两个并发登录只有一个能用 SET NX 创建无 TTL 会话
#endif

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "redis-user-state-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行 Redis 临时状态数据层测试后返回测试退出码
