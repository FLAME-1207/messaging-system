#include "im/transmit/odb_chat_session_member_repository.h"

#include <stdexcept>
#include <utility>

namespace im::transmit {

OdbChatSessionMemberRepository::OdbChatSessionMemberRepository(
    std::shared_ptr<im::chat::ChatSessionMemberTable> table)
    : _table(std::move(table)) {
    if (_table == nullptr) {
        throw std::invalid_argument("chat session member table must not be null");
    }
} // OdbChatSessionMemberRepository：绑定非空 ODB 会话成员表

LoadMembersResult OdbChatSessionMemberRepository::LoadMembers(
    const std::string& chat_session_id,
    std::vector<std::string>* user_ids) {
    return _table->TrySelectMembers(chat_session_id, user_ids) ==
            im::chat::MemberLookupResult::loaded
        ? LoadMembersResult::loaded
        : LoadMembersResult::storage_error;
} // LoadMembers：查询会话成员并把 ODB 结果映射为转发服务仓储结果

} // namespace im::transmit
