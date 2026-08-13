#pragma once

#include <memory>
#include <string>
#include <vector>

#include <odb/database.hxx>

#include "im/user/user.hxx"
#include "user-odb.hxx"

namespace im::chat {

enum class MemberLookupResult {
    loaded,
    storage_error,
};

// ChatSessionMemberTable：读写聊天会话成员关系并隔离 ODB 异常
class ChatSessionMemberTable {
public:
    using ptr = std::shared_ptr<ChatSessionMemberTable>;

    explicit ChatSessionMemberTable(std::shared_ptr<::odb::core::database> db);

    // Insert：事务内新增一条会话成员关系
    bool Insert(ChatSessionMember member);

    // TrySelectMembers：按会话 ID 查询成员并区分空结果与数据库故障
    MemberLookupResult TrySelectMembers(
        const std::string& chat_session_id,
        std::vector<std::string>* user_ids);

private:
    std::shared_ptr<::odb::core::database> _db;
};

} // namespace im::chat
