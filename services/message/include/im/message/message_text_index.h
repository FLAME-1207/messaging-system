#pragma once

#include "im/message/message_record.h"

#include <string>
#include <vector>

namespace im::message {

enum class SearchMessageResult {
    loaded,
    storage_error,
};

// MessageTextIndex：抽象文字消息写入与按会话关键字搜索
class MessageTextIndex {
public:
    virtual ~MessageTextIndex() = default; // ~MessageTextIndex：释放可替换文字消息索引

    virtual bool Append(const MessageRecord& message) = 0;

    virtual SearchMessageResult Search(
        const std::string& key,
        const std::string& chat_session_id,
        std::vector<MessageRecord>* messages) = 0;
};

} // namespace im::message
