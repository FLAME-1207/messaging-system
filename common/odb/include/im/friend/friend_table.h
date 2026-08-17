#pragma once

#include "friend-odb.hxx"
#include "im/friend/friend.hxx"
#include "im/user/user.hxx"
#include "user-odb.hxx"

#include <memory>
#include <string>
#include <vector>

#include <odb/database.hxx>

namespace im::friend_data {

enum class FriendTableResult {
    success,
    not_found,
    conflict,
    storage_error,
};

struct SessionSummary {
    std::string _session_id;
    std::string _session_name;
    ChatSessionType _session_type = ChatSessionType::single;
    std::string _peer_id;
};

// FriendTable：封装课程好友关系、申请、会话和成员的 ODB 操作
class FriendTable {
public:
    explicit FriendTable(std::shared_ptr<::odb::core::database> db);

    FriendTableResult LoadFriendIds(
        const std::string& user_id,
        std::vector<std::string>* friend_ids);
    FriendTableResult RelationExists(
        const std::string& user_id,
        const std::string& peer_id,
        bool* exists);
    FriendTableResult InsertApplication(const FriendApplication& application);
    FriendTableResult FindApplicationByPair(
        const std::string& applicant_id,
        const std::string& respondent_id,
        FriendApplication* application);
    FriendTableResult LoadApplicationByEvent(
        const std::string& event_id,
        FriendApplication* application);
    FriendTableResult LoadPendingApplications(
        const std::string& respondent_id,
        std::vector<FriendApplication>* applications);
    FriendTableResult RemoveApplication(const std::string& event_id);
    FriendTableResult InsertRelationPair(
        const std::string& user_id,
        const std::string& peer_id);
    FriendTableResult RemoveRelationPair(
        const std::string& user_id,
        const std::string& peer_id);
    FriendTableResult InsertSession(const ChatSession& session);
    FriendTableResult InsertMembers(
        const std::string& session_id,
        const std::vector<std::string>& member_ids);
    FriendTableResult RemoveSingleSession(
        const std::string& user_id,
        const std::string& peer_id);
    FriendTableResult LoadSessions(
        const std::string& user_id,
        std::vector<SessionSummary>* sessions);
    FriendTableResult LoadMembers(
        const std::string& session_id,
        std::vector<std::string>* member_ids);

private:
    std::shared_ptr<::odb::core::database> _db;
};

} // namespace im::friend_data
