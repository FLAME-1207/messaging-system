#pragma once

#include "im/friend/friend_repository.h"

#include <memory>

namespace im::friend_data {
class FriendTable;
} // namespace im::friend_data

namespace im::friend_service {

// OdbFriendRepository：把好友服务仓储接口适配到 ODB/MySQL 表封装
class OdbFriendRepository final : public FriendRepository {
public:
    explicit OdbFriendRepository(
        std::shared_ptr<im::friend_data::FriendTable> table);

    RepositoryResult LoadFriendIds(
        const std::string& user_id,
        std::vector<std::string>* friend_ids) override;
    RepositoryResult RelationExists(
        const std::string& user_id,
        const std::string& peer_id,
        bool* exists) override;
    RepositoryResult CreateApplication(
        const ApplicationRecord& application) override;
    RepositoryResult FindApplicationByPair(
        const std::string& applicant_id,
        const std::string& respondent_id,
        ApplicationRecord* application) override;
    RepositoryResult LoadApplicationByEvent(
        const std::string& event_id,
        ApplicationRecord* application) override;
    RepositoryResult LoadPendingApplications(
        const std::string& respondent_id,
        std::vector<ApplicationRecord>* applications) override;
    RepositoryResult RemoveApplication(const std::string& event_id) override;
    RepositoryResult CreateRelationPair(
        const std::string& user_id,
        const std::string& peer_id) override;
    RepositoryResult RemoveRelationPair(
        const std::string& user_id,
        const std::string& peer_id) override;
    RepositoryResult CreateSession(const SessionRecord& session) override;
    RepositoryResult AddMembers(
        const std::string& session_id,
        const std::vector<std::string>& member_ids) override;
    RepositoryResult RemoveSingleSession(
        const std::string& user_id,
        const std::string& peer_id) override;
    RepositoryResult LoadSessions(
        const std::string& user_id,
        std::vector<SessionRecord>* sessions) override;
    RepositoryResult LoadMembers(
        const std::string& session_id,
        std::vector<std::string>* member_ids) override;

private:
    std::shared_ptr<im::friend_data::FriendTable> _table;
};

} // namespace im::friend_service
