#include "im/friend/friend.hxx"
#include "im/friend/friend_table.h"
#include "im/odb/database_factory.h"

#include <gtest/gtest.h>

#include <odb/schema-catalog.hxx>
#include <odb/transaction.hxx>

#include <unistd.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {

class OdbFriendMysqlTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_MYSQL_HOST");
        const char* user = std::getenv("IM_MYSQL_USER");
        const char* pswd = std::getenv("IM_MYSQL_PSWD");
        if (host == nullptr || user == nullptr || pswd == nullptr) {
            GTEST_SKIP() << "未设置 MySQL 测试环境，跳过好友 ODB 集成测试";
            return;
        }
        const char* port_text = std::getenv("IM_MYSQL_PORT");
        const int port = port_text == nullptr ? 3306 : std::atoi(port_text);
        _db_name = "im_friend_odb_test_" + std::to_string(::getpid());
        _admin_db = im::odb::DatabaseFactory::Create(
            user, pswd, host, "mysql", "utf8mb4", port, 1);
        {
            ::odb::transaction transaction(_admin_db->begin());
            _admin_db->execute(
                ("CREATE DATABASE IF NOT EXISTS `" + _db_name + "`").c_str());
            transaction.commit();
        }
        _db = im::odb::DatabaseFactory::Create(
            user, pswd, host, _db_name, "utf8mb4", port, 2);
        {
            ::odb::transaction transaction(_db->begin());
            ::odb::schema_catalog::create_schema(*_db);
            transaction.commit();
        }
        _table = std::make_unique<im::friend_data::FriendTable>(_db);
    } // SetUp：创建独立临时 MySQL 库并初始化好友、会话与成员 ODB schema

    void TearDown() override {
        _table.reset();
        _db.reset();
        if (_admin_db != nullptr) {
            ::odb::transaction transaction(_admin_db->begin());
            _admin_db->execute(
                ("DROP DATABASE IF EXISTS `" + _db_name + "`").c_str());
            transaction.commit();
        }
    } // TearDown：释放连接后精确删除好友测试临时数据库

    std::shared_ptr<::odb::core::database> _db;
    std::shared_ptr<::odb::core::database> _admin_db;
    std::unique_ptr<im::friend_data::FriendTable> _table;
    std::string _db_name;
};

TEST_F(OdbFriendMysqlTest, EntityAndEmptyLookupBoundaries) {
    im::friend_data::FriendApplication application(
        "event-1", "user-a", "user-b");
    EXPECT_EQ(application.event_id(), "event-1");
    EXPECT_EQ(application.applicant_id(), "user-a");
    EXPECT_EQ(application.respondent_id(), "user-b");
    im::friend_data::ChatSession group(
        "group-1", "课程群", im::friend_data::ChatSessionType::group);
    EXPECT_EQ(group.session_name(), "课程群");
    EXPECT_EQ(group.session_type(), im::friend_data::ChatSessionType::group);
    std::vector<std::string> ids;
    EXPECT_EQ(
        _table->LoadFriendIds("missing-user", &ids),
        im::friend_data::FriendTableResult::success);
    EXPECT_TRUE(ids.empty());
} // EntityAndEmptyLookupBoundaries：验证实体字段以及真实数据库成功空好友结果

TEST_F(OdbFriendMysqlTest, ApplicationEventAndDirectionalPairRoundTrip) {
    const im::friend_data::FriendApplication application(
        "event-1", "user-a", "user-b");
    EXPECT_EQ(
        _table->InsertApplication(application),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->InsertApplication(application),
        im::friend_data::FriendTableResult::conflict);
    im::friend_data::FriendApplication loaded;
    EXPECT_EQ(
        _table->FindApplicationByPair("user-a", "user-b", &loaded),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(loaded.event_id(), "event-1");
    EXPECT_EQ(
        _table->FindApplicationByPair("user-b", "user-a", &loaded),
        im::friend_data::FriendTableResult::not_found);
    EXPECT_EQ(
        _table->LoadApplicationByEvent("event-1", &loaded),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->RemoveApplication("event-1"),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->RemoveApplication("event-1"),
        im::friend_data::FriendTableResult::not_found);
} // ApplicationEventAndDirectionalPairRoundTrip：验证事件精确闭环与 1B 同方向申请语义

TEST_F(OdbFriendMysqlTest, RelationPairLifecycleKeepsNonIdempotentDelete) {
    EXPECT_EQ(
        _table->InsertRelationPair("user-a", "user-b"),
        im::friend_data::FriendTableResult::success);
    bool exists = false;
    EXPECT_EQ(
        _table->RelationExists("user-a", "user-b", &exists),
        im::friend_data::FriendTableResult::success);
    EXPECT_TRUE(exists);
    std::vector<std::string> friends;
    EXPECT_EQ(
        _table->LoadFriendIds("user-b", &friends),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(friends, (std::vector<std::string>{"user-a"}));
    EXPECT_EQ(
        _table->RemoveRelationPair("user-a", "user-b"),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->RemoveRelationPair("user-a", "user-b"),
        im::friend_data::FriendTableResult::not_found);
} // RelationPairLifecycleKeepsNonIdempotentDelete：验证双向关系写删与 1B 重复删除失败

TEST_F(OdbFriendMysqlTest, SessionMembersAndSingleRemovalRoundTrip) {
    EXPECT_EQ(
        _table->InsertSession(im::friend_data::ChatSession(
            "single-1", "", im::friend_data::ChatSessionType::single)),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->InsertSession(im::friend_data::ChatSession(
            "single-1", "重复", im::friend_data::ChatSessionType::single)),
        im::friend_data::FriendTableResult::conflict);
    EXPECT_EQ(
        _table->InsertMembers(
            "single-1", {"user-a", "user-b", "user-b"}),
        im::friend_data::FriendTableResult::success);
    std::vector<std::string> members;
    EXPECT_EQ(
        _table->LoadMembers("single-1", &members),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(members.size(), 3U);
    std::vector<im::friend_data::SessionSummary> sessions;
    EXPECT_EQ(
        _table->LoadSessions("user-a", &sessions),
        im::friend_data::FriendTableResult::success);
    ASSERT_EQ(sessions.size(), 1U);
    EXPECT_EQ(sessions[0]._peer_id, "user-b");
    EXPECT_EQ(
        _table->RemoveSingleSession("user-a", "user-b"),
        im::friend_data::FriendTableResult::success);
    EXPECT_EQ(
        _table->RemoveSingleSession("user-a", "user-b"),
        im::friend_data::FriendTableResult::not_found);
} // SessionMembersAndSingleRemovalRoundTrip：验证课程重复成员、单聊查询与独立会话删除事务

} // namespace
