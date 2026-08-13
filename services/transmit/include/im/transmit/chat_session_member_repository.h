#pragma once

#include <string>
#include <vector>

namespace im::transmit {

enum class LoadMembersResult {
    loaded,
    storage_error,
};

// ChatSessionMemberRepository：提供消息转发所需的会话成员只读视图
class ChatSessionMemberRepository {
public:
    virtual ~ChatSessionMemberRepository() = default; // ~ChatSessionMemberRepository：释放可替换的会话成员仓储

    virtual LoadMembersResult LoadMembers(
        const std::string& chat_session_id,
        std::vector<std::string>* user_ids) = 0;
};

} // namespace im::transmit
