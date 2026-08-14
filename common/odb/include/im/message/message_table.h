#pragma once

#include "im/message/message.hxx"
#include "message-odb.hxx"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <odb/database.hxx>

namespace im::message_data {

enum class MessageInsertResult {
    inserted,
    duplicate,
    storage_error,
};

enum class MessageQueryResult {
    loaded,
    storage_error,
};

// MessageTable：持久化消息并提供稳定排序的最近和区间查询
class MessageTable {
public:
    using ptr = std::shared_ptr<MessageTable>;

    explicit MessageTable(std::shared_ptr<::odb::core::database> db);

    MessageInsertResult Insert(const Message& message);

    MessageQueryResult Recent(
        const std::string& chat_session_id,
        std::size_t count,
        std::vector<Message>* messages);

    MessageQueryResult Range(
        const std::string& chat_session_id,
        std::int64_t start_time,
        std::int64_t over_time,
        std::vector<Message>* messages);

private:
    MessageQueryResult FindByMessageId(
        const std::string& message_id,
        std::shared_ptr<Message>* message);

    std::shared_ptr<::odb::core::database> _db;
};

} // namespace im::message_data
