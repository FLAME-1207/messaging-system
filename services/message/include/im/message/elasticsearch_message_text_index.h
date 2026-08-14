#pragma once

#include "im/es/message_index.h"
#include "im/message/message_text_index.h"

#include <memory>

namespace im::message {

// ElasticsearchMessageTextIndex：把公共 ES 消息索引适配为业务文字索引接口
class ElasticsearchMessageTextIndex final : public MessageTextIndex {
public:
    explicit ElasticsearchMessageTextIndex(
        std::shared_ptr<im::es::MessageIndex> index);

    bool Initialize();

    bool Append(const MessageRecord& message) override;

    SearchMessageResult Search(
        const std::string& key,
        const std::string& chat_session_id,
        std::vector<MessageRecord>* messages) override;

private:
    std::shared_ptr<im::es::MessageIndex> _index;
};

} // namespace im::message
