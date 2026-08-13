#pragma once

#include "im/chat/chat_session_member_table.h"
#include "im/transmit/chat_session_member_repository.h"

#include <memory>

namespace im::transmit {

// OdbChatSessionMemberRepository：把 ODB 会话成员表适配为转发服务只读仓储
class OdbChatSessionMemberRepository final
    : public ChatSessionMemberRepository {
public:
    explicit OdbChatSessionMemberRepository(
        std::shared_ptr<im::chat::ChatSessionMemberTable> table);

    LoadMembersResult LoadMembers(
        const std::string& chat_session_id,
        std::vector<std::string>* user_ids) override;

private:
    std::shared_ptr<im::chat::ChatSessionMemberTable> _table;
};

} // namespace im::transmit
