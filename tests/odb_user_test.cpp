#include "im/odb/database_factory.h"
#include "im/chat/chat_session_member_table.h"
#include "im/user/user.hxx"
#include "im/user/user_table.h"

#include "im/logging/logger.h"

#include <gtest/gtest.h>

#include <odb/schema-catalog.hxx>
#include <odb/transaction.hxx>

#include <unistd.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

TEST(OdbUserTest, UserNullableFieldsBoundary) {
    // 用户名注册：有昵称与密码，无手机号等可空字段
    im::user::User by_nickname("uid-1", "nick-1", "pass-1");
    EXPECT_EQ(by_nickname.user_id(), "uid-1");
    EXPECT_EQ(by_nickname.nickname(), "nick-1");
    EXPECT_EQ(by_nickname.password(), "pass-1");
    EXPECT_TRUE(by_nickname.phone().empty());
    EXPECT_TRUE(by_nickname.description().empty());
    EXPECT_TRUE(by_nickname.avatar_id().empty());

    // 手机号注册：昵称初始为用户 ID，无密码
    im::user::User by_phone("uid-2", "13800138000");
    EXPECT_EQ(by_phone.user_id(), "uid-2");
    EXPECT_EQ(by_phone.nickname(), "uid-2");
    EXPECT_EQ(by_phone.phone(), "13800138000");
    EXPECT_TRUE(by_phone.password().empty());

    // 可空字段赋值后可取回
    by_phone.description("hello");
    by_phone.avatar_id("avatar-1");
    EXPECT_EQ(by_phone.description(), "hello");
    EXPECT_EQ(by_phone.avatar_id(), "avatar-1");
} // UserNullableFieldsBoundary：验证两种构造方式下可空字段边界与取值

TEST(OdbUserTest, DatabaseFactoryCreatesLazyPooledDatabase) {
    // 懒连接：构造数据库对象不建立真实连接，不抛异常
    const auto db = im::odb::DatabaseFactory::Create(
        "im_test", "im_test_pwd", "127.0.0.1", "im_test", "utf8", 3306, 4);
    ASSERT_NE(db, nullptr);
} // DatabaseFactoryCreatesLazyPooledDatabase：验证连接池工厂可构造且懒连接不抛异常

// MySQL 集成测试：读取 IM_MYSQL_* 环境变量，缺失则跳过
class OdbMysqlTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_MYSQL_HOST");
        const char* user = std::getenv("IM_MYSQL_USER");
        const char* pswd = std::getenv("IM_MYSQL_PSWD");
        if (host == nullptr || user == nullptr || pswd == nullptr) {
            GTEST_SKIP() << "未设置 IM_MYSQL_HOST/IM_MYSQL_USER/IM_MYSQL_PSWD，跳过 MySQL 集成测试";
            return;
        }
        const char* port_str = std::getenv("IM_MYSQL_PORT");
        const int port = port_str == nullptr ? 3306 : std::atoi(port_str);

        // 通过系统库连接创建临时测试库，不污染正式库
        _db_name = "im_odb_test_" + std::to_string(::getpid());
        _admin_db = im::odb::DatabaseFactory::Create(user, pswd, host, "mysql", "utf8", port, 1);
        {
            ::odb::transaction trans(_admin_db->begin());
            _admin_db->execute(("CREATE DATABASE IF NOT EXISTS `" + _db_name + "`").c_str());
            trans.commit();
        }
        _db = im::odb::DatabaseFactory::Create(user, pswd, host, _db_name, "utf8", port, 2);
        // 用 ODB 生成的嵌入式 schema 建表
        {
            ::odb::transaction trans(_db->begin());
            ::odb::schema_catalog::create_schema(*_db);
            trans.commit();
        }
    } // SetUp：根据环境变量创建临时 MySQL 测试库并用 ODB 初始化表结构

    void TearDown() override {
        if (_admin_db != nullptr) {
            ::odb::transaction trans(_admin_db->begin());
            _admin_db->execute(("DROP DATABASE IF EXISTS `" + _db_name + "`").c_str());
            trans.commit();
        }
    } // TearDown：删除临时 MySQL 测试库并释放测试资源

    std::shared_ptr<::odb::core::database> _db;
    std::shared_ptr<::odb::core::database> _admin_db;
    std::string _db_name;
};

TEST_F(OdbMysqlTest, InsertUpdateSelectRoundtrip) {
    im::user::UserTable table(_db);

    // 新增用户
    auto user = std::make_shared<im::user::User>("uid-1", "nick-1", "pass-1");
    EXPECT_TRUE(table.Insert(user));

    // 按 ID 与昵称均可命中，缺失手机号查询返回空指针
    auto by_id = table.SelectById("uid-1");
    ASSERT_NE(by_id, nullptr);
    EXPECT_EQ(by_id->nickname(), "nick-1");
    auto by_nickname = table.SelectByNickname("nick-1");
    ASSERT_NE(by_nickname, nullptr);
    EXPECT_EQ(by_nickname->user_id(), "uid-1");
    std::shared_ptr<im::user::User> typed_lookup;
    EXPECT_EQ(
        table.TrySelectByNickname("nick-1", &typed_lookup),
        im::user::UserLookupResult::found);
    ASSERT_NE(typed_lookup, nullptr);
    EXPECT_EQ(
        table.TrySelectByNickname("no-such-nick", &typed_lookup),
        im::user::UserLookupResult::not_found);
    EXPECT_EQ(typed_lookup, nullptr);
    EXPECT_EQ(table.SelectByPhone("no-such-phone"), nullptr);

    // 更新昵称与签名后重新查询验证
    user->nickname("nick-updated");
    user->description("hello im");
    EXPECT_TRUE(table.Update(user));
    auto fetched = table.SelectById("uid-1");
    ASSERT_NE(fetched, nullptr);
    EXPECT_EQ(fetched->nickname(), "nick-updated");
    EXPECT_EQ(fetched->description(), "hello im");

    // 手机号注册用户的可空字段回读为空
    auto phone_user = std::make_shared<im::user::User>("uid-2", "13800138000");
    EXPECT_TRUE(table.Insert(phone_user));
    auto by_phone_user = table.SelectById("uid-2");
    ASSERT_NE(by_phone_user, nullptr);
    EXPECT_EQ(by_phone_user->phone(), "13800138000");
    EXPECT_TRUE(by_phone_user->password().empty());

    // 批量查询
    auto multi = table.SelectMultiUsers({"uid-1", "uid-2"});
    EXPECT_EQ(multi.size(), 2u);
} // InsertUpdateSelectRoundtrip：验证用户实体在真实 MySQL 上的新增、查询、更新与批量查询闭环

TEST_F(OdbMysqlTest, UniqueConstraintAndMissingQuery) {
    im::user::UserTable table(_db);

    // 唯一约束：重复用户 ID 插入失败返回 false
    auto user = std::make_shared<im::user::User>("uid-1", "nick-1", "pass-1");
    EXPECT_TRUE(table.Insert(user));
    auto duplicate = std::make_shared<im::user::User>("uid-1", "nick-2", "pass-2");
    EXPECT_FALSE(table.Insert(duplicate));

    // 唯一约束：重复昵称插入失败返回 false
    auto duplicate_nickname = std::make_shared<im::user::User>("uid-2", "nick-1", "pass-3");
    EXPECT_FALSE(table.Insert(duplicate_nickname));

    // 查询不存在的用户返回空指针
    EXPECT_EQ(table.SelectById("no-such-id"), nullptr);
    EXPECT_EQ(table.SelectByNickname("no-such-nick"), nullptr);
    EXPECT_EQ(
        table.TrySelectByNickname("no-such-nick", nullptr),
        im::user::UserLookupResult::storage_error);
} // UniqueConstraintAndMissingQuery：验证唯一约束异常被隔离为 false 且缺失查询返回空指针

TEST_F(OdbMysqlTest, ChatSessionMembersRoundtripAndEmptyBoundary) {
    im::chat::ChatSessionMemberTable table(_db);
    EXPECT_TRUE(table.Insert(
        im::chat::ChatSessionMember("chat-1", "user-1")));
    EXPECT_TRUE(table.Insert(
        im::chat::ChatSessionMember("chat-1", "user-2")));
    EXPECT_TRUE(table.Insert(
        im::chat::ChatSessionMember("chat-2", "user-3")));

    std::vector<std::string> members;
    EXPECT_EQ(
        table.TrySelectMembers("chat-1", &members),
        im::chat::MemberLookupResult::loaded);
    ASSERT_EQ(members.size(), 2U);
    const std::unordered_set<std::string> member_set(
        members.begin(), members.end());
    EXPECT_EQ(
        member_set,
        (std::unordered_set<std::string>{"user-1", "user-2"}));

    EXPECT_EQ(
        table.TrySelectMembers("missing-chat", &members),
        im::chat::MemberLookupResult::loaded);
    EXPECT_TRUE(members.empty());
} // ChatSessionMembersRoundtripAndEmptyBoundary：验证真实 MySQL 会话成员持久化、会话隔离与空结果

TEST_F(OdbMysqlTest, ChatSessionMemberRejectsInvalidInputAndReportsStorageFailure) {
    im::chat::ChatSessionMemberTable table(_db);
    EXPECT_FALSE(table.Insert(im::chat::ChatSessionMember("", "user-1")));
    EXPECT_FALSE(table.Insert(im::chat::ChatSessionMember("chat-1", "")));

    std::vector<std::string> members{"stale"};
    EXPECT_EQ(
        table.TrySelectMembers("", &members),
        im::chat::MemberLookupResult::storage_error);
    EXPECT_TRUE(members.empty());
    EXPECT_EQ(
        table.TrySelectMembers("chat-1", nullptr),
        im::chat::MemberLookupResult::storage_error);

    im::chat::ChatSessionMemberTable unavailable(nullptr);
    EXPECT_EQ(
        unavailable.TrySelectMembers("chat-1", &members),
        im::chat::MemberLookupResult::storage_error);

    {
        ::odb::transaction trans(_db->begin());
        _db->execute("DROP TABLE `chat_session_member`");
        trans.commit();
    }
    members = {"stale"};
    EXPECT_EQ(
        table.TrySelectMembers("chat-1", &members),
        im::chat::MemberLookupResult::storage_error);
    EXPECT_TRUE(members.empty());
} // ChatSessionMemberRejectsInvalidInputAndReportsStorageFailure：验证非法关系不入库且真实表故障与空参数明确分型

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "odb-user-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行全部 ODB 数据层测试后按测试结果返回退出码
