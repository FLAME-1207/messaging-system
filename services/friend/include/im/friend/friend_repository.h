#pragma once

#include <string>
#include <vector>

namespace im::friend_service {

enum class RepositoryResult {
    success,
    not_found,
    conflict,
    storage_error,
};

enum class SessionType {
    single,
    group,
};

struct ApplicationRecord {
    std::string _event_id;
    std::string _applicant_id;
    std::string _respondent_id;
};

struct SessionRecord {
    std::string _session_id;
    std::string _session_name;
    SessionType _session_type = SessionType::single;
    std::string _peer_id;
};

// FriendRepository：抽象好友关系、申请、会话和成员的课程 1B 数据操作
class FriendRepository {
public:
    virtual ~FriendRepository() = default; // ~FriendRepository：释放可替换好友数据仓储

    virtual RepositoryResult LoadFriendIds(
        const std::string& user_id,
        std::vector<std::string>* friend_ids) = 0;
    virtual RepositoryResult RelationExists(
        const std::string& user_id,
        const std::string& peer_id,
        bool* exists) = 0;
    virtual RepositoryResult CreateApplication(
        const ApplicationRecord& application) = 0;
    virtual RepositoryResult FindApplicationByPair(
        const std::string& applicant_id,
        const std::string& respondent_id,
        ApplicationRecord* application) = 0;
    virtual RepositoryResult LoadApplicationByEvent(
        const std::string& event_id,
        ApplicationRecord* application) = 0;
    virtual RepositoryResult LoadPendingApplications(
        const std::string& respondent_id,
        std::vector<ApplicationRecord>* applications) = 0;
    virtual RepositoryResult RemoveApplication(const std::string& event_id) = 0;
    virtual RepositoryResult CreateRelationPair(
        const std::string& user_id,
        const std::string& peer_id) = 0;
    virtual RepositoryResult RemoveRelationPair(
        const std::string& user_id,
        const std::string& peer_id) = 0;
    virtual RepositoryResult CreateSession(const SessionRecord& session) = 0;
    virtual RepositoryResult AddMembers(
        const std::string& session_id,
        const std::vector<std::string>& member_ids) = 0;
    virtual RepositoryResult RemoveSingleSession(
        const std::string& user_id,
        const std::string& peer_id) = 0;
    virtual RepositoryResult LoadSessions(
        const std::string& user_id,
        std::vector<SessionRecord>* sessions) = 0;
    virtual RepositoryResult LoadMembers(
        const std::string& session_id,
        std::vector<std::string>* member_ids) = 0;
};

} // namespace im::friend_service
