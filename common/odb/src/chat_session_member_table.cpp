#include "im/chat/chat_session_member_table.h"

#include "im/logging/logger.h"

#include <odb/transaction.hxx>

#include <exception>
#include <utility>

namespace im::chat {

ChatSessionMemberTable::ChatSessionMemberTable(
    std::shared_ptr<::odb::core::database> db)
    : _db(std::move(db)) {
} // ChatSessionMemberTable：保存注入的 ODB 数据库对象

bool ChatSessionMemberTable::Insert(ChatSessionMember member) {
    if (_db == nullptr || member.chat_session_id().empty() ||
        member.user_id().empty()) {
        return false;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        _db->persist(member);
        transaction.commit();
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "新增会话成员失败 {}:{}",
            member.chat_session_id(),
            exception.what());
        return false;
    }
} // Insert：在独立事务中持久化一条课程兼容的会话成员关系

MemberLookupResult ChatSessionMemberTable::TrySelectMembers(
    const std::string& chat_session_id,
    std::vector<std::string>* user_ids) {
    if (user_ids == nullptr) {
        return MemberLookupResult::storage_error;
    }
    user_ids->clear();
    if (_db == nullptr || chat_session_id.empty()) {
        return MemberLookupResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<ChatSessionMember>;
        ::odb::result<ChatSessionMember> result(
            _db->query<ChatSessionMember>(
                query::chat_session_id == chat_session_id));
        for (const ChatSessionMember& member : result) {
            user_ids->push_back(member.user_id());
        }
        transaction.commit();
        return MemberLookupResult::loaded;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "查询会话成员失败 {}:{}",
            chat_session_id,
            exception.what());
        user_ids->clear();
        return MemberLookupResult::storage_error;
    }
} // TrySelectMembers：按会话 ID 返回成员列表并把查询异常分型为存储故障

} // namespace im::chat
