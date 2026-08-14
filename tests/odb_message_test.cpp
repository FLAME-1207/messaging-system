#include "im/message/message.hxx"
#include "im/message/message_table.h"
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

TEST(OdbMessageTest, EntityFieldsAndNullableBoundaries) {
    im::message_data::Message message(
        "message-1", "chat-1", "user-1", 0, 1700000000);
    EXPECT_EQ(message.message_id(), "message-1");
    EXPECT_EQ(message.chat_session_id(), "chat-1");
    EXPECT_EQ(message.user_id(), "user-1");
    EXPECT_EQ(message.message_type(), 0);
    EXPECT_EQ(message.create_time(), 1700000000);
    EXPECT_TRUE(message.content().empty());
    EXPECT_TRUE(message.file_id().empty());
    EXPECT_TRUE(message.file_name().empty());
    EXPECT_EQ(message.file_size(), 0);

    message.content("你好");
    message.file_id("file-1");
    message.file_name("a.txt");
    message.file_size(3);
    EXPECT_EQ(message.content(), "你好");
    EXPECT_EQ(message.file_id(), "file-1");
    EXPECT_EQ(message.file_name(), "a.txt");
    EXPECT_EQ(message.file_size(), 3);
} // EntityFieldsAndNullableBoundaries：验证消息实体公共字段和可空正文附件字段的默认与赋值边界

class OdbMessageMysqlTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_MYSQL_HOST");
        const char* user = std::getenv("IM_MYSQL_USER");
        const char* pswd = std::getenv("IM_MYSQL_PSWD");
        if (host == nullptr || user == nullptr || pswd == nullptr) {
            GTEST_SKIP() << "未设置 IM_MYSQL_HOST/IM_MYSQL_USER/IM_MYSQL_PSWD，跳过消息 MySQL 集成测试";
            return;
        }
        const char* port_text = std::getenv("IM_MYSQL_PORT");
        const int port = port_text == nullptr ? 3306 : std::atoi(port_text);
        _db_name = "im_message_odb_test_" + std::to_string(::getpid());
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
    } // SetUp：创建独立临时 MySQL 库并用两组 ODB 映射初始化完整 schema

    void TearDown() override {
        if (_admin_db != nullptr) {
            ::odb::transaction transaction(_admin_db->begin());
            _admin_db->execute(
                ("DROP DATABASE IF EXISTS `" + _db_name + "`").c_str());
            transaction.commit();
        }
    } // TearDown：精确删除消息测试临时数据库

    std::shared_ptr<::odb::core::database> _db;
    std::shared_ptr<::odb::core::database> _admin_db;
    std::string _db_name;
};

TEST_F(OdbMessageMysqlTest, InsertRecentRangeAndStableOrdering) {
    im::message_data::MessageTable table(_db);
    im::message_data::Message first(
        "message-a", "chat-1", "user-1", 0, 100);
    first.content("第一条");
    im::message_data::Message second(
        "message-b", "chat-1", "user-2", 1, 100);
    second.file_id("image-1");
    second.file_size(4);
    im::message_data::Message third(
        "message-c", "chat-1", "user-1", 2, 200);
    third.file_id("file-1");
    third.file_name("a.txt");
    third.file_size(3);
    im::message_data::Message other(
        "message-z", "chat-2", "user-3", 0, 150);
    other.content("其他会话");

    EXPECT_EQ(table.Insert(first), im::message_data::MessageInsertResult::inserted);
    EXPECT_EQ(table.Insert(second), im::message_data::MessageInsertResult::inserted);
    EXPECT_EQ(table.Insert(third), im::message_data::MessageInsertResult::inserted);
    EXPECT_EQ(table.Insert(other), im::message_data::MessageInsertResult::inserted);

    std::vector<im::message_data::Message> recent;
    ASSERT_EQ(
        table.Recent("chat-1", 2, &recent),
        im::message_data::MessageQueryResult::loaded);
    ASSERT_EQ(recent.size(), 2U);
    EXPECT_EQ(recent[0].message_id(), "message-b");
    EXPECT_EQ(recent[1].message_id(), "message-c");
    EXPECT_EQ(recent[0].file_id(), "image-1");
    EXPECT_EQ(recent[1].file_name(), "a.txt");

    std::vector<im::message_data::Message> history;
    ASSERT_EQ(
        table.Range("chat-1", 100, 200, &history),
        im::message_data::MessageQueryResult::loaded);
    ASSERT_EQ(history.size(), 3U);
    EXPECT_EQ(history[0].message_id(), "message-a");
    EXPECT_EQ(history[1].message_id(), "message-b");
    EXPECT_EQ(history[2].message_id(), "message-c");
    EXPECT_EQ(history[0].content(), "第一条");

    std::vector<im::message_data::Message> empty;
    EXPECT_EQ(
        table.Range("chat-none", 0, 999, &empty),
        im::message_data::MessageQueryResult::loaded);
    EXPECT_TRUE(empty.empty());
} // InsertRecentRangeAndStableOrdering：验证真实消息持久化、会话隔离、闭区间与同秒消息稳定排序

TEST_F(OdbMessageMysqlTest, DuplicateAndStorageFailuresAreClassified) {
    im::message_data::MessageTable table(_db);
    im::message_data::Message message(
        "message-duplicate", "chat-1", "user-1", 0, 100);
    message.content("正文");
    EXPECT_EQ(
        table.Insert(message), im::message_data::MessageInsertResult::inserted);
    EXPECT_EQ(
        table.Insert(message), im::message_data::MessageInsertResult::duplicate);

    std::vector<im::message_data::Message> messages;
    EXPECT_EQ(
        table.Recent("", 1, &messages),
        im::message_data::MessageQueryResult::storage_error);
    EXPECT_EQ(
        table.Range("chat-1", 10, 9, &messages),
        im::message_data::MessageQueryResult::storage_error);

    {
        ::odb::transaction transaction(_db->begin());
        _db->execute("DROP TABLE `message`");
        transaction.commit();
    }
    EXPECT_EQ(
        table.Recent("chat-1", 1, &messages),
        im::message_data::MessageQueryResult::storage_error);

    im::message_data::MessageTable unavailable(nullptr);
    EXPECT_EQ(
        unavailable.Insert(message),
        im::message_data::MessageInsertResult::storage_error);
} // DuplicateAndStorageFailuresAreClassified：验证唯一冲突、非法查询、真实缺表和空数据库均明确分型

} // namespace
