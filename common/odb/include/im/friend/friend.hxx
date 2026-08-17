#pragma once

#include <string>
#include <utility>

#include <odb/core.hxx>

namespace im::friend_data {

// Relation：课程兼容的有向好友关系实体
#pragma db object table("relation")
class Relation {
public:
    Relation() = default; // Relation：为 ODB 加载好友关系提供默认构造

    Relation(std::string user_id, std::string peer_id)
        : _user_id(std::move(user_id)),
          _peer_id(std::move(peer_id)) {
    } // Relation：使用当前用户与对端用户构造一条有向好友关系

    std::string user_id() const {
        return _user_id;
    } // user_id：返回有向关系的当前用户 ID

    std::string peer_id() const {
        return _peer_id;
    } // peer_id：返回有向关系的好友用户 ID

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

    #pragma db type("varchar(64)") index
    std::string _user_id;

    #pragma db type("varchar(64)")
    std::string _peer_id;
};

// FriendApplication：带唯一事件 ID 的好友申请实体
#pragma db object table("friend_apply")
class FriendApplication {
public:
    FriendApplication() = default; // FriendApplication：为 ODB 加载好友申请提供默认构造

    FriendApplication(
        std::string event_id,
        std::string applicant_id,
        std::string respondent_id)
        : _event_id(std::move(event_id)),
          _applicant_id(std::move(applicant_id)),
          _respondent_id(std::move(respondent_id)) {
    } // FriendApplication：使用事件、申请人和被申请人构造好友申请

    std::string event_id() const {
        return _event_id;
    } // event_id：返回好友申请的唯一事件 ID

    std::string applicant_id() const {
        return _applicant_id;
    } // applicant_id：返回发起好友申请的用户 ID

    std::string respondent_id() const {
        return _respondent_id;
    } // respondent_id：返回处理好友申请的用户 ID

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

    #pragma db type("varchar(64)") index unique
    std::string _event_id;

    #pragma db type("varchar(64)") index
    std::string _applicant_id;

    #pragma db type("varchar(64)") index
    std::string _respondent_id;
};

enum class ChatSessionType {
    single = 1,
    group = 2,
};

// ChatSession：单聊或群聊会话的权威元数据实体
#pragma db object table("chat_session")
class ChatSession {
public:
    ChatSession() = default; // ChatSession：为 ODB 加载聊天会话提供默认构造

    ChatSession(
        std::string session_id,
        std::string session_name,
        ChatSessionType session_type)
        : _session_id(std::move(session_id)),
          _session_name(std::move(session_name)),
          _session_type(static_cast<int>(session_type)) {
    } // ChatSession：使用会话 ID、名称与类型构造聊天会话

    std::string session_id() const {
        return _session_id;
    } // session_id：返回聊天会话业务 ID

    std::string session_name() const {
        return _session_name;
    } // session_name：返回聊天会话名称

    ChatSessionType session_type() const {
        return static_cast<ChatSessionType>(_session_type);
    } // session_type：返回聊天会话的单聊或群聊类型

private:
    friend class ::odb::access;

    #pragma db id auto
    unsigned long _id = 0;

    #pragma db type("varchar(64)") index unique
    std::string _session_id;

    #pragma db type("varchar(128)")
    std::string _session_name;

    int _session_type = static_cast<int>(ChatSessionType::single);
};

} // namespace im::friend_data
