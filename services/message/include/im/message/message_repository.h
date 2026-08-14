#pragma once

#include "im/message/message_record.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace im::message {

enum class StoreMessageResult {
    stored,
    duplicate,
    storage_error,
};

enum class LoadMessageResult {
    loaded,
    storage_error,
};

// MessageRepository：抽象消息插入、最近查询和时间区间查询
class MessageRepository {
public:
    virtual ~MessageRepository() = default; // ~MessageRepository：释放可替换消息仓储

    virtual StoreMessageResult Store(const MessageRecord& message) = 0;

    virtual LoadMessageResult LoadRecent(
        const std::string& chat_session_id,
        std::size_t count,
        std::vector<MessageRecord>* messages) = 0;

    virtual LoadMessageResult LoadHistory(
        const std::string& chat_session_id,
        std::int64_t start_time,
        std::int64_t over_time,
        std::vector<MessageRecord>* messages) = 0;
};

} // namespace im::message
