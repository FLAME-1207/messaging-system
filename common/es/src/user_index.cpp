#include "im/es/user_index.h"

#include "im/es/detail/user_index_json.h"
#include "im/logging/logger.h"

#include <cpr/cpr.h>
#include <elasticlient/client.h>
#include <json/json.h>

#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace im::es {
namespace {

constexpr const char* kDocumentType = "_doc";

bool IsSuccessfulStatus(long status_code) {
    return status_code >= 200 && status_code < 300;
} // IsSuccessfulStatus：判断 Elasticsearch HTTP 状态码是否表示请求成功

Json::Value KeywordField(bool indexed = true) {
    Json::Value field;
    field["type"] = "keyword";
    if (!indexed) {
        field["index"] = false;
    }
    return field;
} // KeywordField：构造合法的 keyword 字段映射并按需关闭倒排索引

Json::Value TextField(const std::string& analyzer, bool indexed = true) {
    Json::Value field;
    field["type"] = "text";
    field["analyzer"] = analyzer;
    if (!indexed) {
        field["index"] = false;
    }
    return field;
} // TextField：构造带指定分词器的 text 字段映射并按需关闭倒排索引

std::string SerializeJson(const Json::Value& value) {
    Json::StreamWriterBuilder builder;
    builder["emitUTF8"] = true;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
} // SerializeJson：把 JsonCpp 对象序列化为紧凑且保留 UTF-8 文本的请求正文

bool ParseJson(const std::string& text, Json::Value* value, std::string* error_message) {
    if (value == nullptr) {
        if (error_message != nullptr) {
            *error_message = "JSON output value must not be null";
        }
        return false;
    }

    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    std::string local_error;
    const bool parsed = reader->parse(
        text.data(), text.data() + text.size(), value, &local_error);
    if (!parsed && error_message != nullptr) {
        *error_message = std::move(local_error);
    }
    return parsed;
} // ParseJson：解析 Elasticsearch 响应正文并向调用方返回错误说明

std::string StringFieldOrEmpty(const Json::Value& source, const char* field_name) {
    const Json::Value& field = source[field_name];
    return field.isString() ? field.asString() : std::string();
} // StringFieldOrEmpty：读取用户文档字符串字段并把缺失或类型错误统一为空串

std::string BuildUserDocumentBody(
    const std::string& user_id,
    const std::string& phone,
    const std::string& nickname,
    const std::string& description,
    const std::string& avatar_id) {
    Json::Value document;
    document["user_id"] = user_id;
    document["phone"] = phone;
    document["nickname"] = nickname;
    document["description"] = description;
    document["avatar_id"] = avatar_id;
    return SerializeJson(document);
} // BuildUserDocumentBody：构造与课程用户索引五个字段一致的文档正文

bool ParseUsers(
    const std::string& response_text,
    std::vector<im::user::User>* users) {
    if (users == nullptr) {
        return false;
    }
    users->clear();
    Json::Value response;
    std::string error_message;
    if (!ParseJson(response_text, &response, &error_message)) {
        IM_LOG_ERROR("解析 Elasticsearch 用户搜索响应失败: {}", error_message);
        return false;
    }

    const Json::Value& hits = response["hits"]["hits"];
    if (!hits.isArray()) {
        IM_LOG_ERROR("Elasticsearch 用户搜索响应缺少 hits.hits 数组");
        return false;
    }

    users->reserve(hits.size());
    for (const auto& hit : hits) {
        const Json::Value& source = hit["_source"];
        const std::string user_id = StringFieldOrEmpty(source, "user_id");
        if (!source.isObject() || user_id.empty()) {
            IM_LOG_ERROR("Elasticsearch 用户命中项缺少合法 _source.user_id");
            users->clear();
            return false;
        }

        im::user::User user;
        user.user_id(user_id);
        user.phone(StringFieldOrEmpty(source, "phone"));
        user.nickname(StringFieldOrEmpty(source, "nickname"));
        user.description(StringFieldOrEmpty(source, "description"));
        user.avatar_id(StringFieldOrEmpty(source, "avatar_id"));
        users->push_back(std::move(user));
    }
    return true;
} // ParseUsers：把 Elasticsearch hits.hits 转换为用户实体并区分解析故障

} // namespace

namespace detail {

std::string BuildUserIndexBody() {
    Json::Value root;
    Json::Value analyzer;
    analyzer["type"] = "custom";
    analyzer["tokenizer"] = "ik_max_word";
    root["settings"]["analysis"]["analyzer"]["ik"] = analyzer;

    Json::Value properties;
    properties["user_id"] = KeywordField();
    properties["nickname"] = TextField("ik_max_word");
    properties["phone"] = KeywordField();
    properties["description"] = TextField("standard", false);
    properties["avatar_id"] = KeywordField(false);

    root["mappings"]["dynamic"] = true;
    root["mappings"]["properties"] = std::move(properties);
    return SerializeJson(root);
} // BuildUserIndexBody：构造 ES 7.17 可接受的用户索引 settings 与 mapping 正文

std::string BuildUserSearchBody(
    const std::string& key,
    const std::vector<std::string>& excluded_user_ids) {
    Json::Value should(Json::arrayValue);

    Json::Value phone_term;
    phone_term["term"]["phone"] = key;
    should.append(std::move(phone_term));

    Json::Value user_id_term;
    user_id_term["term"]["user_id"] = key;
    should.append(std::move(user_id_term));

    Json::Value nickname_match;
    nickname_match["match"]["nickname"] = key;
    should.append(std::move(nickname_match));

    Json::Value query;
    query["bool"]["should"] = std::move(should);
    query["bool"]["minimum_should_match"] = 1;

    if (!excluded_user_ids.empty()) {
        Json::Value values(Json::arrayValue);
        for (const auto& user_id : excluded_user_ids) {
            values.append(user_id);
        }
        Json::Value excluded_terms;
        excluded_terms["terms"]["user_id"] = std::move(values);
        query["bool"]["must_not"].append(std::move(excluded_terms));
    }

    Json::Value root;
    root["query"] = std::move(query);
    return SerializeJson(root);
} // BuildUserSearchBody：构造精确匹配 keyword、分词匹配昵称并排除用户 ID 的 bool 查询

} // namespace detail

UserIndex::UserIndex(
    std::shared_ptr<::elasticlient::Client> client,
    std::string index_name)
    : _client(std::move(client)),
      _index_name(std::move(index_name)) {} // UserIndex：保存 Elasticsearch 客户端与可注入的用户索引名称

bool UserIndex::CreateIndex() {
    if (_client == nullptr || _index_name.empty()) {
        IM_LOG_ERROR("创建 Elasticsearch 用户索引失败：客户端为空或索引名为空");
        return false;
    }

    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response existing_response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::GET,
            _index_name,
            "");
        if (IsSuccessfulStatus(existing_response.status_code)) {
            return true;
        }
        if (existing_response.status_code != 404) {
            IM_LOG_ERROR(
                "检查 Elasticsearch 用户索引 {} 失败，状态码: {}，响应: {}",
                _index_name,
                existing_response.status_code,
                existing_response.text);
            return false;
        }

        const cpr::Response response = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::PUT,
            _index_name,
            detail::BuildUserIndexBody());
        if (response.status_code == 400) {
            const cpr::Response raced_response = _client->performRequest(
                ::elasticlient::Client::HTTPMethod::GET,
                _index_name,
                "");
            if (IsSuccessfulStatus(raced_response.status_code)) {
                return true;
            }
        }
        if (!IsSuccessfulStatus(response.status_code)) {
            IM_LOG_ERROR(
                "创建 Elasticsearch 用户索引 {} 失败，状态码: {}，响应: {}",
                _index_name,
                response.status_code,
                response.text);
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "创建 Elasticsearch 用户索引 {} 异常: {}",
            _index_name,
            exception.what());
        return false;
    }
} // CreateIndex：复用已有用户索引并安全处理并发创建，或通过 PUT 创建新索引

bool UserIndex::AppendData(
    const std::string& user_id,
    const std::string& phone,
    const std::string& nickname,
    const std::string& description,
    const std::string& avatar_id) {
    if (_client == nullptr || _index_name.empty() || user_id.empty()) {
        IM_LOG_ERROR("写入 Elasticsearch 用户文档失败：客户端、索引名或用户 ID 无效");
        return false;
    }

    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response response = _client->index(
            _index_name,
            kDocumentType,
            user_id,
            BuildUserDocumentBody(user_id, phone, nickname, description, avatar_id));
        if (!IsSuccessfulStatus(response.status_code)) {
            IM_LOG_ERROR(
                "写入 Elasticsearch 用户文档 {} 失败，状态码: {}，响应: {}",
                user_id,
                response.status_code,
                response.text);
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "写入 Elasticsearch 用户文档 {} 异常: {}",
            user_id,
            exception.what());
        return false;
    }
} // AppendData：以用户 ID 为文档 ID 写入或覆盖用户搜索侧写

std::vector<im::user::User> UserIndex::Search(
    const std::string& key,
    const std::vector<std::string>& excluded_user_ids) {
    std::vector<im::user::User> users;
    static_cast<void>(TrySearch(key, excluded_user_ids, &users));
    return users;
} // Search：保持旧接口并把搜索故障兼容折叠为空结果

UserIndexSearchResult UserIndex::TrySearch(
    const std::string& key,
    const std::vector<std::string>& excluded_user_ids,
    std::vector<im::user::User>* users) {
    if (users == nullptr) {
        return UserIndexSearchResult::storage_error;
    }
    users->clear();
    if (_client == nullptr || _index_name.empty() || key.empty()) {
        return UserIndexSearchResult::storage_error;
    }

    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response response = _client->search(
            _index_name,
            kDocumentType,
            detail::BuildUserSearchBody(key, excluded_user_ids));
        if (response.status_code == 404) {
            IM_LOG_ERROR("Elasticsearch 用户索引 {} 不存在", _index_name);
            return UserIndexSearchResult::storage_error;
        }
        if (!IsSuccessfulStatus(response.status_code)) {
            IM_LOG_ERROR(
                "搜索 Elasticsearch 用户索引 {} 失败，状态码: {}，响应: {}",
                _index_name,
                response.status_code,
                response.text);
            return UserIndexSearchResult::storage_error;
        }
        return ParseUsers(response.text, users)
            ? UserIndexSearchResult::loaded
            : UserIndexSearchResult::storage_error;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "搜索 Elasticsearch 用户索引 {} 异常: {}",
            _index_name,
            exception.what());
        users->clear();
        return UserIndexSearchResult::storage_error;
    }
} // TrySearch：按手机号、用户 ID 或昵称分型搜索并区分空结果与索引故障

} // namespace im::es
