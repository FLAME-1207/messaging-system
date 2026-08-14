#include "im/es/message_index.h"

#include "im/es/detail/message_index_json.h"
#include "im/logging/logger.h"

#include <cpr/cpr.h>
#include <elasticlient/client.h>
#include <json/json.h>

#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace im::es {
namespace {

constexpr const char* kDocumentType = "_doc";

bool IsSuccessfulStatus(long status_code) {
    return status_code >= 200 && status_code < 300;
} // IsSuccessfulStatus：判断 Elasticsearch HTTP 状态码是否位于成功区间

Json::Value KeywordField() {
    Json::Value field;
    field["type"] = "keyword";
    return field;
} // KeywordField：构造可精确过滤的 keyword 字段映射

Json::Value TextField(const std::string& analyzer) {
    Json::Value field;
    field["type"] = "text";
    field["analyzer"] = analyzer;
    return field;
} // TextField：构造使用指定分词器的文字字段映射

std::string SerializeJson(const Json::Value& value) {
    Json::StreamWriterBuilder builder;
    builder["emitUTF8"] = true;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
} // SerializeJson：把 JsonCpp 对象序列化为紧凑 UTF-8 请求正文

bool ParseJson(
    const std::string& text,
    Json::Value* value,
    std::string* error_message) {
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
} // ParseJson：解析 Elasticsearch 响应并向调用方返回错误说明

bool ParseMessages(
    const std::string& response_text,
    std::vector<IndexedMessage>* messages) {
    if (messages == nullptr) {
        return false;
    }
    messages->clear();
    Json::Value response;
    std::string error_message;
    if (!ParseJson(response_text, &response, &error_message)) {
        IM_LOG_ERROR("解析 Elasticsearch 消息搜索响应失败: {}", error_message);
        return false;
    }
    const Json::Value& hits = response["hits"]["hits"];
    if (!hits.isArray()) {
        IM_LOG_ERROR("Elasticsearch 消息搜索响应缺少 hits.hits 数组");
        return false;
    }
    messages->reserve(hits.size());
    for (const auto& hit : hits) {
        const Json::Value& source = hit["_source"];
        if (!source.isObject() || !source["user_id"].isString() ||
            !source["message_id"].isString() ||
            !source["create_time"].isIntegral() ||
            !source["chat_session_id"].isString() ||
            !source["content"].isString()) {
            IM_LOG_ERROR("Elasticsearch 消息命中项字段不完整或类型错误");
            messages->clear();
            return false;
        }
        IndexedMessage message;
        message._user_id = source["user_id"].asString();
        message._message_id = source["message_id"].asString();
        message._create_time = source["create_time"].asInt64();
        message._chat_session_id = source["chat_session_id"].asString();
        message._content = source["content"].asString();
        if (message._user_id.empty() || message._message_id.empty() ||
            message._create_time < 0 || message._chat_session_id.empty() ||
            message._content.empty()) {
            IM_LOG_ERROR("Elasticsearch 消息命中项包含非法空值");
            messages->clear();
            return false;
        }
        messages->push_back(std::move(message));
    }
    return true;
} // ParseMessages：严格解析全部消息命中项并拒绝缺字段或非法值

} // namespace

namespace detail {

std::string BuildMessageIndexBody() {
    Json::Value analyzer;
    analyzer["type"] = "custom";
    analyzer["tokenizer"] = "ik_max_word";

    Json::Value properties;
    properties["user_id"] = KeywordField();
    properties["message_id"] = KeywordField();
    properties["create_time"]["type"] = "long";
    properties["chat_session_id"] = KeywordField();
    properties["content"] = TextField("ik_max_word");

    Json::Value root;
    root["settings"]["analysis"]["analyzer"]["ik"] = std::move(analyzer);
    root["mappings"]["dynamic"] = false;
    root["mappings"]["properties"] = std::move(properties);
    return SerializeJson(root);
} // BuildMessageIndexBody：构造 ES 7.17 课程消息索引 mapping 与 IK 分词配置

std::string BuildMessageDocumentBody(
    const std::string& user_id,
    const std::string& message_id,
    std::int64_t create_time,
    const std::string& chat_session_id,
    const std::string& content) {
    Json::Value document;
    document["user_id"] = user_id;
    document["message_id"] = message_id;
    document["create_time"] = Json::Int64(create_time);
    document["chat_session_id"] = chat_session_id;
    document["content"] = content;
    return SerializeJson(document);
} // BuildMessageDocumentBody：构造文字消息的五字段 Elasticsearch 文档

std::string BuildMessageSearchBody(
    const std::string& key,
    const std::string& chat_session_id) {
    Json::Value must(Json::arrayValue);
    Json::Value session_filter;
    session_filter["term"]["chat_session_id"] = chat_session_id;
    must.append(std::move(session_filter));
    Json::Value content_match;
    content_match["match"]["content"] = key;
    must.append(std::move(content_match));

    Json::Value root;
    root["query"]["bool"]["must"] = std::move(must);
    return SerializeJson(root);
} // BuildMessageSearchBody：构造会话精确过滤与正文分词匹配组合查询

} // namespace detail

MessageIndex::MessageIndex(
    std::shared_ptr<::elasticlient::Client> client,
    std::string index_name)
    : _client(std::move(client)),
      _index_name(std::move(index_name)) {
} // MessageIndex：保存 Elasticsearch 客户端与可注入的消息索引名称

bool MessageIndex::CreateIndex() {
    if (_client == nullptr || _index_name.empty()) {
        return false;
    }
    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response existing = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::GET,
            _index_name,
            "");
        if (IsSuccessfulStatus(existing.status_code)) {
            return true;
        }
        if (existing.status_code != 404) {
            IM_LOG_ERROR(
                "检查 Elasticsearch 消息索引 {} 失败，状态码: {}",
                _index_name,
                existing.status_code);
            return false;
        }
        const cpr::Response created = _client->performRequest(
            ::elasticlient::Client::HTTPMethod::PUT,
            _index_name,
            detail::BuildMessageIndexBody());
        if (created.status_code == 400) {
            const cpr::Response raced = _client->performRequest(
                ::elasticlient::Client::HTTPMethod::GET,
                _index_name,
                "");
            if (IsSuccessfulStatus(raced.status_code)) {
                return true;
            }
        }
        if (!IsSuccessfulStatus(created.status_code)) {
            IM_LOG_ERROR(
                "创建 Elasticsearch 消息索引 {} 失败，状态码: {}，响应: {}",
                _index_name,
                created.status_code,
                created.text);
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "创建 Elasticsearch 消息索引 {} 异常: {}",
            _index_name,
            exception.what());
        return false;
    }
} // CreateIndex：复用已有消息索引并安全处理并发创建或通过 PUT 新建索引

bool MessageIndex::AppendData(
    const std::string& user_id,
    const std::string& message_id,
    std::int64_t create_time,
    const std::string& chat_session_id,
    const std::string& content) {
    if (_client == nullptr || _index_name.empty() || user_id.empty() ||
        message_id.empty() || create_time < 0 || chat_session_id.empty() ||
        content.empty()) {
        return false;
    }
    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response response = _client->index(
            _index_name,
            kDocumentType,
            message_id,
            detail::BuildMessageDocumentBody(
                user_id,
                message_id,
                create_time,
                chat_session_id,
                content));
        if (!IsSuccessfulStatus(response.status_code)) {
            IM_LOG_ERROR(
                "写入 Elasticsearch 消息文档 {} 失败，状态码: {}，响应: {}",
                message_id,
                response.status_code,
                response.text);
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "写入 Elasticsearch 消息文档 {} 异常: {}",
            message_id,
            exception.what());
        return false;
    }
} // AppendData：以消息 ID 为文档 ID 写入或覆盖文字消息搜索侧写

MessageIndexSearchResult MessageIndex::Search(
    const std::string& key,
    const std::string& chat_session_id,
    std::vector<IndexedMessage>* messages) {
    if (messages == nullptr) {
        return MessageIndexSearchResult::storage_error;
    }
    messages->clear();
    if (_client == nullptr || _index_name.empty() || key.empty() ||
        chat_session_id.empty()) {
        return MessageIndexSearchResult::storage_error;
    }
    try {
        const std::lock_guard<std::mutex> lock(_client_mutex);
        const cpr::Response response = _client->search(
            _index_name,
            kDocumentType,
            detail::BuildMessageSearchBody(key, chat_session_id));
        if (!IsSuccessfulStatus(response.status_code)) {
            IM_LOG_ERROR(
                "搜索 Elasticsearch 消息索引 {} 失败，状态码: {}，响应: {}",
                _index_name,
                response.status_code,
                response.text);
            return MessageIndexSearchResult::storage_error;
        }
        if (!ParseMessages(response.text, messages)) {
            return MessageIndexSearchResult::storage_error;
        }
        return MessageIndexSearchResult::loaded;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "搜索 Elasticsearch 消息索引 {} 异常: {}",
            _index_name,
            exception.what());
        messages->clear();
        return MessageIndexSearchResult::storage_error;
    }
} // Search：按会话和关键字搜索文字消息并区分成功空结果与后端故障

} // namespace im::es
