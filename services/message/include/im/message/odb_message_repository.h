#pragma once

#include "im/message/message_repository.h"
#include "im/message/message_table.h"

#include <memory>

namespace im::message {

// OdbMessageRepository：把 ODB 消息表适配为消息服务仓储接口
class OdbMessageRepository final : public MessageRepository {
public:
    explicit OdbMessageRepository(
        std::shared_ptr<im::message_data::MessageTable> table);

    StoreMessageResult Store(const MessageRecord& message) override;

    LoadMessageResult LoadRecent(
        const std::string& chat_session_id,
        std::size_t count,
        std::vector<MessageRecord>* messages) override;

    LoadMessageResult LoadHistory(
        const std::string& chat_session_id,
        std::int64_t start_time,
        std::int64_t over_time,
        std::vector<MessageRecord>* messages) override;

private:
    std::shared_ptr<im::message_data::MessageTable> _table;
};

} // namespace im::message
