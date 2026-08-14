#include "im/message/odb_message_repository.h"

#include <stdexcept>
#include <utility>

namespace im::message {
namespace {

im::message_data::Message ToEntity(const MessageRecord& record) {
    im::message_data::Message entity(
        record._message_id,
        record._chat_session_id,
        record._user_id,
        static_cast<std::uint8_t>(record._message_type),
        record._create_time);
    if (!record._content.empty()) {
        entity.content(record._content);
    }
    if (!record._file_id.empty()) {
        entity.file_id(record._file_id);
        entity.file_size(record._file_size);
    }
    if (!record._file_name.empty()) {
        entity.file_name(record._file_name);
    }
    return entity;
} // ToEntity：把业务消息记录转换为 ODB 持久化实体并保留可空字段

MessageRecord FromEntity(const im::message_data::Message& entity) {
    MessageRecord record;
    record._message_id = entity.message_id();
    record._chat_session_id = entity.chat_session_id();
    record._user_id = entity.user_id();
    record._message_type = static_cast<bite_im::MessageType>(entity.message_type());
    record._create_time = entity.create_time();
    record._content = entity.content();
    record._file_id = entity.file_id();
    record._file_name = entity.file_name();
    record._file_size = entity.file_size();
    return record;
} // FromEntity：把 ODB 消息实体转换为独立业务记录

void ConvertMessages(
    const std::vector<im::message_data::Message>& entities,
    std::vector<MessageRecord>* records) {
    records->clear();
    records->reserve(entities.size());
    for (const auto& entity : entities) {
        records->push_back(FromEntity(entity));
    }
} // ConvertMessages：保持查询顺序批量转换 ODB 消息实体

} // namespace

OdbMessageRepository::OdbMessageRepository(
    std::shared_ptr<im::message_data::MessageTable> table)
    : _table(std::move(table)) {
    if (_table == nullptr) {
        throw std::invalid_argument("message table must not be null");
    }
} // OdbMessageRepository：绑定非空 ODB 消息表

StoreMessageResult OdbMessageRepository::Store(const MessageRecord& message) {
    const auto result = _table->Insert(ToEntity(message));
    if (result == im::message_data::MessageInsertResult::inserted) {
        return StoreMessageResult::stored;
    }
    if (result == im::message_data::MessageInsertResult::duplicate) {
        return StoreMessageResult::duplicate;
    }
    return StoreMessageResult::storage_error;
} // Store：映射 ODB 插入、重复和故障结果

LoadMessageResult OdbMessageRepository::LoadRecent(
    const std::string& chat_session_id,
    std::size_t count,
    std::vector<MessageRecord>* messages) {
    if (messages == nullptr) {
        return LoadMessageResult::storage_error;
    }
    std::vector<im::message_data::Message> entities;
    if (_table->Recent(chat_session_id, count, &entities) !=
        im::message_data::MessageQueryResult::loaded) {
        messages->clear();
        return LoadMessageResult::storage_error;
    }
    ConvertMessages(entities, messages);
    return LoadMessageResult::loaded;
} // LoadRecent：加载稳定正序的最近消息并转换为业务记录

LoadMessageResult OdbMessageRepository::LoadHistory(
    const std::string& chat_session_id,
    std::int64_t start_time,
    std::int64_t over_time,
    std::vector<MessageRecord>* messages) {
    if (messages == nullptr) {
        return LoadMessageResult::storage_error;
    }
    std::vector<im::message_data::Message> entities;
    if (_table->Range(
            chat_session_id, start_time, over_time, &entities) !=
        im::message_data::MessageQueryResult::loaded) {
        messages->clear();
        return LoadMessageResult::storage_error;
    }
    ConvertMessages(entities, messages);
    return LoadMessageResult::loaded;
} // LoadHistory：加载闭区间稳定正序消息并转换为业务记录

} // namespace im::message
