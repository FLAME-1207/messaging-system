#include "im/es/detail/user_index_json.h"
#include "im/es/es_client_factory.h"
#include "im/es/user_index.h"
#include "im/logging/logger.h"

#include <cpr/cpr.h>
#include <elasticlient/client.h>
#include <gtest/gtest.h>
#include <json/json.h>

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

Json::Value ParseJsonForTest(const std::string& text) {
    Json::Value value;
    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    std::string error_message;
    EXPECT_TRUE(reader->parse(
        text.data(), text.data() + text.size(), &value, &error_message))
        << error_message;
    return value;
} // ParseJsonForTest：解析待断言的 Elasticsearch JSON 正文并输出失败原因

const im::user::User* FindUserById(
    const std::vector<im::user::User>& users,
    const std::string& user_id) {
    for (const auto& user : users) {
        if (user.user_id() == user_id) {
            return &user;
        }
    }
    return nullptr;
} // FindUserById：在搜索结果中按用户 ID 定位用户实体

std::string BuildTestIndexName() {
    const auto nonce = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "im_user_test_" + std::to_string(::getpid()) + "_" + std::to_string(nonce);
} // BuildTestIndexName：用进程号与纳秒时间生成跨进程低冲突的合法测试索引名

TEST(EsUserIndexJsonTest, BuildsValidUserMappingJson) {
    EXPECT_THROW(im::es::ESClientFactory::Create({}), std::invalid_argument);
    EXPECT_THROW(im::es::ESClientFactory::Create({""}), std::invalid_argument);
    const auto client = im::es::ESClientFactory::Create({"http://127.0.0.1:9200"});
    ASSERT_TRUE(client != nullptr);

    im::es::UserIndex missing_client(nullptr);
    EXPECT_FALSE(missing_client.CreateIndex());
    EXPECT_FALSE(missing_client.AppendData("uid", "", "", "", ""));
    EXPECT_TRUE(missing_client.Search("uid", {}).empty());

    im::es::UserIndex missing_index(client, "");
    EXPECT_FALSE(missing_index.CreateIndex());
    EXPECT_FALSE(missing_index.AppendData("uid", "", "", "", ""));
    EXPECT_TRUE(missing_index.Search("uid", {}).empty());

    im::es::UserIndex valid_index(client);
    EXPECT_FALSE(valid_index.AppendData("", "", "", "", ""));

    const Json::Value root = ParseJsonForTest(im::es::detail::BuildUserIndexBody());
    const Json::Value& analyzer = root["settings"]["analysis"]["analyzer"]["ik"];
    EXPECT_EQ(analyzer["type"].asString(), "custom");
    EXPECT_EQ(analyzer["tokenizer"].asString(), "ik_max_word");

    const Json::Value& properties = root["mappings"]["properties"];
    ASSERT_TRUE(properties.isObject());
    EXPECT_EQ(properties.size(), 5U);
    EXPECT_TRUE(root["mappings"]["dynamic"].asBool());

    EXPECT_EQ(properties["user_id"]["type"].asString(), "keyword");
    EXPECT_EQ(properties["phone"]["type"].asString(), "keyword");
    EXPECT_EQ(properties["avatar_id"]["type"].asString(), "keyword");
    EXPECT_FALSE(properties["user_id"].isMember("analyzer"));
    EXPECT_FALSE(properties["phone"].isMember("analyzer"));
    EXPECT_FALSE(properties["avatar_id"].isMember("analyzer"));

    EXPECT_EQ(properties["nickname"]["type"].asString(), "text");
    EXPECT_EQ(properties["nickname"]["analyzer"].asString(), "ik_max_word");
    EXPECT_EQ(properties["description"]["type"].asString(), "text");
    EXPECT_EQ(properties["description"]["analyzer"].asString(), "standard");
    EXPECT_FALSE(properties["description"]["index"].asBool());
    EXPECT_FALSE(properties["avatar_id"]["index"].asBool());

    for (const auto& field_name : properties.getMemberNames()) {
        EXPECT_FALSE(properties[field_name].isMember("enabled"));
    }
} // BuildsValidUserMappingJson：验证客户端输入边界及用户 mapping 的 ES 7.17 合法参数

TEST(EsUserIndexJsonTest, BuildsCorrectedUserSearchJson) {
    const Json::Value root = ParseJsonForTest(
        im::es::detail::BuildUserSearchBody("13800138000", {"uid-1", "uid-2"}));
    const Json::Value& boolean_query = root["query"]["bool"];
    const Json::Value& should = boolean_query["should"];

    ASSERT_TRUE(should.isArray());
    ASSERT_EQ(should.size(), 3U);
    EXPECT_EQ(should[0]["term"]["phone"].asString(), "13800138000");
    EXPECT_EQ(should[1]["term"]["user_id"].asString(), "13800138000");
    EXPECT_EQ(should[2]["match"]["nickname"].asString(), "13800138000");
    EXPECT_EQ(boolean_query["minimum_should_match"].asInt(), 1);

    const Json::Value& excluded = boolean_query["must_not"][0]["terms"]["user_id"];
    ASSERT_TRUE(excluded.isArray());
    ASSERT_EQ(excluded.size(), 2U);
    EXPECT_EQ(excluded[0].asString(), "uid-1");
    EXPECT_EQ(excluded[1].asString(), "uid-2");

    const std::string serialized = im::es::detail::BuildUserSearchBody("key", {});
    EXPECT_EQ(serialized.find("phone.keyword"), std::string::npos);
    EXPECT_EQ(serialized.find("user_id.keyword"), std::string::npos);
    EXPECT_FALSE(ParseJsonForTest(serialized)["query"]["bool"].isMember("must_not"));
} // BuildsCorrectedUserSearchJson：验证 keyword 直接字段、昵称分词与排除列表查询结构

class EsUserIndexIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* host = std::getenv("IM_ES_HOST");
        if (host == nullptr || std::string(host).empty()) {
            GTEST_SKIP() << "未设置 IM_ES_HOST，跳过 Elasticsearch 集成测试";
            return;
        }

        _index_name = BuildTestIndexName();
        try {
            _client = im::es::ESClientFactory::Create({host});
            const long status_code = DeleteTestIndex();
            ASSERT_TRUE(status_code == 200 || status_code == 404)
                << "测试索引预清理失败，状态码: " << status_code;
        } catch (const std::exception& exception) {
            FAIL() << "连接 Elasticsearch 失败: " << exception.what();
        }
    } // SetUp：读取 ES 地址、创建客户端并精确清理本进程测试索引

    void TearDown() override {
        if (_client == nullptr || _index_name.empty()) {
            return;
        }
        try {
            const long status_code = DeleteTestIndex();
            EXPECT_TRUE(status_code == 200 || status_code == 404)
                << "测试索引清理失败，状态码: " << status_code;
        } catch (const std::exception& exception) {
            ADD_FAILURE() << "清理 Elasticsearch 测试索引异常: " << exception.what();
        }
    } // TearDown：无论测试结果如何都精确删除本进程测试索引

    long DeleteTestIndex() {
        const cpr::Response response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::DELETE,
            _index_name,
            "");
        return response.status_code;
    } // DeleteTestIndex：删除当前测试索引并返回 Elasticsearch 状态码

    bool RefreshTestIndex() {
        const cpr::Response response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::POST,
            _index_name + "/_refresh",
            "");
        return response.status_code >= 200 && response.status_code < 300;
    } // RefreshTestIndex：同步刷新测试索引以消除近实时搜索等待窗口

    Json::Value FetchMapping() {
        const cpr::Response response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::GET,
            _index_name + "/_mapping",
            "");
        if (response.status_code < 200 || response.status_code >= 300) {
            ADD_FAILURE() << "读取测试索引 mapping 失败，状态码: " << response.status_code;
            return {};
        }
        return ParseJsonForTest(response.text);
    } // FetchMapping：读取真实测试索引 mapping 供集成断言

    std::shared_ptr<::elasticlient::Client> _client;
    std::string _index_name;
};

TEST_F(EsUserIndexIntegrationTest, CreateUpsertSearchAndExcludeRoundTrip) {
    im::es::UserIndex index(_client, _index_name);
    ASSERT_TRUE(index.CreateIndex());
    EXPECT_TRUE(index.CreateIndex());

    const Json::Value mapping = FetchMapping();
    ASSERT_TRUE(mapping.isObject());
    const Json::Value& properties = mapping[_index_name]["mappings"]["properties"];
    EXPECT_EQ(properties["nickname"]["analyzer"].asString(), "ik_max_word");
    EXPECT_EQ(properties["phone"]["type"].asString(), "keyword");

    std::atomic_bool first_written{false};
    std::atomic_bool second_written{false};
    std::thread first_writer([&]() {
        first_written = index.AppendData(
            "uid-1", "13800138000", "即时通讯", "第一版签名", "avatar-1");
    }); // first_writer：并发写入第一个测试用户
    std::thread second_writer([&]() {
        second_written = index.AppendData(
            "uid-2", "13900139000", "即时通讯", "第二位用户", "avatar-2");
    }); // second_writer：并发写入第二个测试用户
    first_writer.join();
    second_writer.join();
    ASSERT_TRUE(first_written.load());
    ASSERT_TRUE(second_written.load());
    ASSERT_TRUE(RefreshTestIndex());

    const auto nickname_matches = index.Search("即时通讯", {});
    EXPECT_NE(FindUserById(nickname_matches, "uid-1"), nullptr);
    EXPECT_NE(FindUserById(nickname_matches, "uid-2"), nullptr);

    const auto user_id_matches = index.Search("uid-1", {});
    ASSERT_EQ(user_id_matches.size(), 1U);
    EXPECT_EQ(user_id_matches[0].phone(), "13800138000");

    const auto excluded_matches = index.Search("即时通讯", {"uid-1"});
    EXPECT_EQ(FindUserById(excluded_matches, "uid-1"), nullptr);
    EXPECT_NE(FindUserById(excluded_matches, "uid-2"), nullptr);

    ASSERT_TRUE(index.AppendData(
        "uid-1", "13700137000", "更新后的昵称", "覆盖后的签名", "avatar-new"));
    ASSERT_TRUE(RefreshTestIndex());
    const auto updated_matches = index.Search("13700137000", {});
    ASSERT_EQ(updated_matches.size(), 1U);
    EXPECT_EQ(updated_matches[0].user_id(), "uid-1");
    EXPECT_EQ(updated_matches[0].nickname(), "更新后的昵称");
    EXPECT_EQ(updated_matches[0].description(), "覆盖后的签名");
    EXPECT_EQ(updated_matches[0].avatar_id(), "avatar-new");
    EXPECT_EQ(index.Search("13800138000", {}).size(), 0U);
} // CreateUpsertSearchAndExcludeRoundTrip：验证并发写入、中文搜索、排除和同 ID 覆盖闭环

TEST_F(EsUserIndexIntegrationTest, MissingIndexAndEmptyResultReturnEmpty) {
    im::es::UserIndex index(_client, _index_name);
    EXPECT_TRUE(index.Search("no-such-user", {}).empty());

    ASSERT_TRUE(index.CreateIndex());
    EXPECT_TRUE(index.Search("no-such-user", {}).empty());
    EXPECT_TRUE(index.Search("", {}).empty());
} // MissingIndexAndEmptyResultReturnEmpty：验证缺失索引、空索引和空关键字均返回空结果

TEST_F(EsUserIndexIntegrationTest, TypedSearchDistinguishesMissingIndexAndEmptyResult) {
    im::es::UserIndex index(_client, _index_name);
    std::vector<im::user::User> users;
    EXPECT_EQ(
        index.TrySearch("no-such-user", {}, &users),
        im::es::UserIndexSearchResult::storage_error);
    EXPECT_TRUE(users.empty());
    ASSERT_TRUE(index.CreateIndex());
    EXPECT_EQ(
        index.TrySearch("no-such-user", {}, &users),
        im::es::UserIndexSearchResult::loaded);
    EXPECT_TRUE(users.empty());
} // TypedSearchDistinguishesMissingIndexAndEmptyResult：验证好友搜索可区分索引缺失和真实空结果

TEST(EsUserIndexTypedSearchTest, InvalidDependenciesAreStorageErrors) {
    im::es::UserIndex missing_client(nullptr, "user-index");
    std::vector<im::user::User> users;
    EXPECT_EQ(
        missing_client.TrySearch("key", {}, &users),
        im::es::UserIndexSearchResult::storage_error);
    EXPECT_EQ(
        missing_client.TrySearch("key", {}, nullptr),
        im::es::UserIndexSearchResult::storage_error);
    im::es::UserIndex empty_name(nullptr, "");
    EXPECT_EQ(
        empty_name.TrySearch("key", {}, &users),
        im::es::UserIndexSearchResult::storage_error);
} // InvalidDependenciesAreStorageErrors：验证空客户端、空索引和空输出指针统一分型为存储故障

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    im::logging::LoggerConfig config;
    config.name = "es-user-index-test";
    config.level = im::logging::LogLevel::trace;
    config.console_enabled = true;
    config.file_enabled = false;
    std::string error_message;
    im::logging::Initialize(config, &error_message);

    const int result = RUN_ALL_TESTS();
    im::logging::Shutdown();
    return result;
} // main：初始化日志并运行用户 Elasticsearch 索引测试后返回测试退出码
