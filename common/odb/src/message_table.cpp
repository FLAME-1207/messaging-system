#include "im/message/message_table.h"

#include "im/logging/logger.h"

#include <odb/transaction.hxx>

#include <algorithm>
#include <exception>
#include <utility>

namespace im::message_data {

MessageTable::MessageTable(std::shared_ptr<::odb::core::database> db)
    : _db(std::move(db)) {
} // MessageTable：保存注入的 ODB 数据库对象

MessageInsertResult MessageTable::Insert(const Message& message) {
    if (_db == nullptr || message.message_id().empty() ||
        message.chat_session_id().empty() || message.user_id().empty() ||
        message.create_time() < 0) {
        return MessageInsertResult::storage_error;
    }
    try {
        Message persistent_message(message);
        ::odb::transaction transaction(_db->begin());
        _db->persist(persistent_message);
        transaction.commit();
        return MessageInsertResult::inserted;
    } catch (const std::exception& exception) {
        std::shared_ptr<Message> existing;
        if (FindByMessageId(message.message_id(), &existing) ==
                MessageQueryResult::loaded &&
            existing != nullptr) {
            IM_LOG_WARN("消息 ID {} 已存在", message.message_id());
            return MessageInsertResult::duplicate;
        }
        IM_LOG_ERROR(
            "新增消息 {} 失败: {}",
            message.message_id(),
            exception.what());
        return MessageInsertResult::storage_error;
    }
} // Insert：事务内插入消息并把唯一冲突与一般数据库故障分开返回

MessageQueryResult MessageTable::Recent(
    const std::string& chat_session_id,
    std::size_t count,
    std::vector<Message>* messages) {
    if (messages == nullptr) {
        return MessageQueryResult::storage_error;
    }
    messages->clear();
    if (_db == nullptr || chat_session_id.empty() || count == 0) {
        return MessageQueryResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Message>;
        const query condition(
            (query::chat_session_id == chat_session_id) +
            "ORDER BY" + query::create_time + "DESC," +
            query::message_id + "DESC LIMIT" +
            query::_val(static_cast<unsigned long long>(count)));
        ::odb::result<Message> result(_db->query<Message>(condition));
        for (const Message& message : result) {
            messages->push_back(message);
        }
        transaction.commit();
        std::reverse(messages->begin(), messages->end());
        return MessageQueryResult::loaded;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "查询会话 {} 最近消息失败: {}",
            chat_session_id,
            exception.what());
        messages->clear();
        return MessageQueryResult::storage_error;
    }
} // Recent：参数化会话并按时间和消息 ID 倒序限量查询后反转为稳定正序

MessageQueryResult MessageTable::Range(
    const std::string& chat_session_id,
    std::int64_t start_time,
    std::int64_t over_time,
    std::vector<Message>* messages) {
    if (messages == nullptr) {
        return MessageQueryResult::storage_error;
    }
    messages->clear();
    if (_db == nullptr || chat_session_id.empty() || start_time < 0 ||
        over_time < start_time) {
        return MessageQueryResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Message>;
        const query condition(
            (query::chat_session_id == chat_session_id &&
             query::create_time >= start_time &&
             query::create_time <= over_time) +
            "ORDER BY" + query::create_time + "ASC," +
            query::message_id + "ASC");
        ::odb::result<Message> result(_db->query<Message>(condition));
        for (const Message& message : result) {
            messages->push_back(message);
        }
        transaction.commit();
        return MessageQueryResult::loaded;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "查询会话 {} 区间消息失败: {}",
            chat_session_id,
            exception.what());
        messages->clear();
        return MessageQueryResult::storage_error;
    }
} // Range：参数化会话与闭区间并按时间和消息 ID 稳定正序返回

MessageQueryResult MessageTable::FindByMessageId(
    const std::string& message_id,
    std::shared_ptr<Message>* message) {
    if (message == nullptr) {
        return MessageQueryResult::storage_error;
    }
    message->reset();
    if (_db == nullptr || message_id.empty()) {
        return MessageQueryResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Message>;
        message->reset(_db->query_one<Message>(query::message_id == message_id));
        transaction.commit();
        return MessageQueryResult::loaded;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("按消息 ID {} 查询失败: {}", message_id, exception.what());
        message->reset();
        return MessageQueryResult::storage_error;
    }
} // FindByMessageId：按唯一消息 ID 查询记录并把异常分型为数据库故障

} // namespace im::message_data
