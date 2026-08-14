#include "im/message/elasticsearch_message_text_index.h"

#include <stdexcept>
#include <utility>

namespace im::message {

ElasticsearchMessageTextIndex::ElasticsearchMessageTextIndex(
    std::shared_ptr<im::es::MessageIndex> index)
    : _index(std::move(index)) {
    if (_index == nullptr) {
        throw std::invalid_argument("message index must not be null");
    }
} // ElasticsearchMessageTextIndex：绑定非空公共 Elasticsearch 消息索引

bool ElasticsearchMessageTextIndex::Initialize() {
    return _index->CreateIndex();
} // Initialize：创建或复用课程文字消息索引

bool ElasticsearchMessageTextIndex::Append(const MessageRecord& message) {
    if (message._message_type != bite_im::STRING) {
        return false;
    }
    return _index->AppendData(
        message._user_id,
        message._message_id,
        message._create_time,
        message._chat_session_id,
        message._content);
} // Append：把文字业务记录写入 Elasticsearch 五字段文档

SearchMessageResult ElasticsearchMessageTextIndex::Search(
    const std::string& key,
    const std::string& chat_session_id,
    std::vector<MessageRecord>* messages) {
    if (messages == nullptr) {
        return SearchMessageResult::storage_error;
    }
    std::vector<im::es::IndexedMessage> indexed_messages;
    if (_index->Search(key, chat_session_id, &indexed_messages) !=
        im::es::MessageIndexSearchResult::loaded) {
        messages->clear();
        return SearchMessageResult::storage_error;
    }
    messages->clear();
    messages->reserve(indexed_messages.size());
    for (const auto& indexed : indexed_messages) {
        MessageRecord message;
        message._message_id = indexed._message_id;
        message._chat_session_id = indexed._chat_session_id;
        message._user_id = indexed._user_id;
        message._message_type = bite_im::STRING;
        message._create_time = indexed._create_time;
        message._content = indexed._content;
        messages->push_back(std::move(message));
    }
    return SearchMessageResult::loaded;
} // Search：搜索 ES 文字文档并保持命中顺序转换为业务记录

} // namespace im::message
