#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace elasticlient {
class Client;
} // namespace elasticlient

namespace im::es {

struct IndexedMessage {
    std::string _user_id;
    std::string _message_id;
    std::int64_t _create_time{0};
    std::string _chat_session_id;
    std::string _content;
};

enum class MessageIndexSearchResult {
    loaded,
    storage_error,
};

// MessageIndex：维护课程文字消息索引并区分空搜索结果与 Elasticsearch 故障
class MessageIndex {
public:
    explicit MessageIndex(
        std::shared_ptr<::elasticlient::Client> client,
        std::string index_name = "message");

    bool CreateIndex();

    bool AppendData(
        const std::string& user_id,
        const std::string& message_id,
        std::int64_t create_time,
        const std::string& chat_session_id,
        const std::string& content);

    MessageIndexSearchResult Search(
        const std::string& key,
        const std::string& chat_session_id,
        std::vector<IndexedMessage>* messages);

private:
    std::shared_ptr<::elasticlient::Client> _client;
    std::string _index_name;
    std::mutex _client_mutex;
};

} // namespace im::es
