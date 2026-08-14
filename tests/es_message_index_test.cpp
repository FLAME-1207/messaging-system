#include "im/es/detail/message_index_json.h"
#include "im/es/es_client_factory.h"
#include "im/es/message_index.h"

#include <cpr/cpr.h>
#include <elasticlient/client.h>
#include <gtest/gtest.h>
#include <json/json.h>

#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <vector>

namespace {

Json::Value ParseMessageJsonForTest(const std::string& text) {
    Json::Value value;
    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    std::string error_message;
    EXPECT_TRUE(reader->parse(
        text.data(), text.data() + text.size(), &value, &error_message))
        << error_message;
    return value;
} // ParseMessageJsonForTest：解析消息索引 JSON 供 mapping、文档和查询断言

const im::es::IndexedMessage* FindIndexedMessage(
    const std::vector<im::es::IndexedMessage>& messages,
    const std::string& message_id) {
    for (const auto& message : messages) {
        if (message._message_id == message_id) {
            return &message;
        }
    }
    return nullptr;
} // FindIndexedMessage：在 Elasticsearch 搜索结果中按消息 ID 定位文档

std::string BuildMessageTestIndexName() {
    const auto nonce = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "im_message_test_" + std::to_string(::getpid()) + "_" +
        std::to_string(nonce);
} // BuildMessageTestIndexName：使用进程号与纳秒时间生成低冲突测试索引名

TEST(EsMessageIndexJsonTest, BuildsMappingSearchAndInputBoundaries) {
    const Json::Value mapping =
        ParseMessageJsonForTest(im::es::detail::BuildMessageIndexBody());
    const Json::Value& properties = mapping["mappings"]["properties"];
    ASSERT_TRUE(properties.isObject());
    EXPECT_EQ(properties.size(), 5U);
    EXPECT_EQ(properties["user_id"]["type"].asString(), "keyword");
    EXPECT_EQ(properties["message_id"]["type"].asString(), "keyword");
    EXPECT_EQ(properties["chat_session_id"]["type"].asString(), "keyword");
    EXPECT_EQ(properties["create_time"]["type"].asString(), "long");
    EXPECT_EQ(properties["content"]["type"].asString(), "text");
    EXPECT_EQ(properties["content"]["analyzer"].asString(), "ik_max_word");
    EXPECT_FALSE(mapping["mappings"]["dynamic"].asBool());

    const Json::Value document = ParseMessageJsonForTest(
        im::es::detail::BuildMessageDocumentBody(
            "user-1", "message-1", 1700000000, "chat-1", "即时通讯"));
    EXPECT_EQ(document["message_id"].asString(), "message-1");
    EXPECT_EQ(document["create_time"].asInt64(), 1700000000);

    const Json::Value search = ParseMessageJsonForTest(
        im::es::detail::BuildMessageSearchBody("即时", "chat-1"));
    const Json::Value& must = search["query"]["bool"]["must"];
    ASSERT_TRUE(must.isArray());
    ASSERT_EQ(must.size(), 2U);
    EXPECT_EQ(must[0]["term"]["chat_session_id"].asString(), "chat-1");
    EXPECT_EQ(must[1]["match"]["content"].asString(), "即时");

    im::es::MessageIndex missing_client(nullptr);
    std::vector<im::es::IndexedMessage> messages;
    EXPECT_FALSE(missing_client.CreateIndex());
    EXPECT_FALSE(missing_client.AppendData("u", "m", 1, "c", "text"));
    EXPECT_EQ(
        missing_client.Search("key", "chat", &messages),
        im::es::MessageIndexSearchResult::storage_error);
} // BuildsMappingSearchAndInputBoundaries：验证消息 mapping、文档、会话搜索 JSON 与空客户端边界

class EsMessageIndexIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_ES_HOST");
        if (host == nullptr || std::string(host).empty()) {
            GTEST_SKIP() << "未设置 IM_ES_HOST，跳过消息 Elasticsearch 集成测试";
            return;
        }
        _index_name = BuildMessageTestIndexName();
        try {
            _client = im::es::ESClientFactory::Create({host});
            const long status_code = DeleteIndex();
            ASSERT_TRUE(status_code == 200 || status_code == 404);
        } catch (const std::exception& exception) {
            FAIL() << "连接 Elasticsearch 失败: " << exception.what();
        }
    } // SetUp：读取 ES 地址、创建客户端并预清理独立消息测试索引

    void TearDown() override {
        if (_client == nullptr || _index_name.empty()) {
            return;
        }
        try {
            const long status_code = DeleteIndex();
            EXPECT_TRUE(status_code == 200 || status_code == 404);
        } catch (const std::exception& exception) {
            ADD_FAILURE() << "清理消息测试索引异常: " << exception.what();
        }
    } // TearDown：精确删除当前测试创建的 Elasticsearch 消息索引

    long DeleteIndex() {
        return _client->performRequest(
            ::elasticlient::Client::HTTPMethod::DELETE,
            _index_name,
            "").status_code;
    } // DeleteIndex：删除当前消息测试索引并返回 HTTP 状态码

    bool RefreshIndex() {
        const cpr::Response response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::POST,
            _index_name + "/_refresh",
            "");
        return response.status_code >= 200 && response.status_code < 300;
    } // RefreshIndex：同步刷新测试索引以消除 Elasticsearch 近实时窗口

    std::shared_ptr<::elasticlient::Client> _client;
    std::string _index_name;
};

TEST_F(EsMessageIndexIntegrationTest, CreateUpsertAndSearchRoundTrip) {
    im::es::MessageIndex index(_client, _index_name);
    ASSERT_TRUE(index.CreateIndex());
    EXPECT_TRUE(index.CreateIndex());
    ASSERT_TRUE(index.AppendData(
        "user-1", "message-1", 100, "chat-1", "即时通讯课程"));
    ASSERT_TRUE(index.AppendData(
        "user-2", "message-2", 101, "chat-2", "即时通讯课程"));
    ASSERT_TRUE(RefreshIndex());

    std::vector<im::es::IndexedMessage> messages;
    ASSERT_EQ(
        index.Search("即时通讯", "chat-1", &messages),
        im::es::MessageIndexSearchResult::loaded);
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0]._message_id, "message-1");
    EXPECT_EQ(messages[0]._user_id, "user-1");
    EXPECT_EQ(messages[0]._create_time, 100);
    EXPECT_EQ(messages[0]._content, "即时通讯课程");

    ASSERT_TRUE(index.AppendData(
        "user-1", "message-1", 100, "chat-1", "更新后的消息正文"));
    ASSERT_TRUE(RefreshIndex());
    EXPECT_EQ(
        index.Search("即时通讯", "chat-1", &messages),
        im::es::MessageIndexSearchResult::loaded);
    EXPECT_EQ(FindIndexedMessage(messages, "message-1"), nullptr);
    ASSERT_EQ(
        index.Search("更新", "chat-1", &messages),
        im::es::MessageIndexSearchResult::loaded);
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages[0]._content, "更新后的消息正文");
} // CreateUpsertAndSearchRoundTrip：验证真实索引创建、会话隔离、中文搜索和同消息 ID 覆盖

TEST_F(EsMessageIndexIntegrationTest, EmptyMissingAndInvalidSearchAreClassified) {
    im::es::MessageIndex index(_client, _index_name);
    std::vector<im::es::IndexedMessage> messages;
    EXPECT_EQ(
        index.Search("none", "chat-1", &messages),
        im::es::MessageIndexSearchResult::storage_error);
    ASSERT_TRUE(index.CreateIndex());
    EXPECT_EQ(
        index.Search("none", "chat-1", &messages),
        im::es::MessageIndexSearchResult::loaded);
    EXPECT_TRUE(messages.empty());
    EXPECT_EQ(
        index.Search("", "chat-1", &messages),
        im::es::MessageIndexSearchResult::storage_error);
    EXPECT_EQ(
        index.Search("none", "", &messages),
        im::es::MessageIndexSearchResult::storage_error);
    EXPECT_FALSE(index.AppendData("", "message", 1, "chat", "content"));
} // EmptyMissingAndInvalidSearchAreClassified：区分真实空结果、缺失索引和非法输入故障

} // namespace
