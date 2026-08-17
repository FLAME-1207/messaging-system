#include "im/friend/odb_friend_repository.h"

#include "im/friend/friend_table.h"

#include <stdexcept>
#include <utility>

namespace im::friend_service {
namespace {

RepositoryResult MapResult(im::friend_data::FriendTableResult result) {
    switch (result) {
        case im::friend_data::FriendTableResult::success:
            return RepositoryResult::success;
        case im::friend_data::FriendTableResult::not_found:
            return RepositoryResult::not_found;
        case im::friend_data::FriendTableResult::conflict:
            return RepositoryResult::conflict;
        default:
            return RepositoryResult::storage_error;
    }
} // MapResult：把 ODB 表结果映射为好友服务统一仓储结果

ApplicationRecord ToRecord(
    const im::friend_data::FriendApplication& application) {
    return {
        application.event_id(),
        application.applicant_id(),
        application.respondent_id()};
} // ToRecord：把 ODB 好友申请实体转换为服务层记录

} // namespace

OdbFriendRepository::OdbFriendRepository(
    std::shared_ptr<im::friend_data::FriendTable> table)
    : _table(std::move(table)) {
    if (_table == nullptr) {
        throw std::invalid_argument("friend table must not be null");
    }
} // OdbFriendRepository：保存必需的好友 ODB 表依赖

RepositoryResult OdbFriendRepository::LoadFriendIds(
    const std::string& user_id,
    std::vector<std::string>* friend_ids) {
    return MapResult(_table->LoadFriendIds(user_id, friend_ids));
} // LoadFriendIds：通过 ODB 读取当前用户好友 ID

RepositoryResult OdbFriendRepository::RelationExists(
    const std::string& user_id,
    const std::string& peer_id,
    bool* exists) {
    return MapResult(_table->RelationExists(user_id, peer_id, exists));
} // RelationExists：通过 ODB 检查指定方向好友关系

RepositoryResult OdbFriendRepository::CreateApplication(
    const ApplicationRecord& application) {
    return MapResult(_table->InsertApplication(
        im::friend_data::FriendApplication(
            application._event_id,
            application._applicant_id,
            application._respondent_id)));
} // CreateApplication：把服务申请记录转换后写入 ODB

RepositoryResult OdbFriendRepository::FindApplicationByPair(
    const std::string& applicant_id,
    const std::string& respondent_id,
    ApplicationRecord* application) {
    if (application == nullptr) {
        return RepositoryResult::storage_error;
    }
    im::friend_data::FriendApplication entity;
    const auto result = _table->FindApplicationByPair(
        applicant_id, respondent_id, &entity);
    if (result == im::friend_data::FriendTableResult::success) {
        *application = ToRecord(entity);
    }
    return MapResult(result);
} // FindApplicationByPair：按同方向用户对读取并转换好友申请

RepositoryResult OdbFriendRepository::LoadApplicationByEvent(
    const std::string& event_id,
    ApplicationRecord* application) {
    if (application == nullptr) {
        return RepositoryResult::storage_error;
    }
    im::friend_data::FriendApplication entity;
    const auto result = _table->LoadApplicationByEvent(event_id, &entity);
    if (result == im::friend_data::FriendTableResult::success) {
        *application = ToRecord(entity);
    }
    return MapResult(result);
} // LoadApplicationByEvent：按事件读取并转换好友申请

RepositoryResult OdbFriendRepository::LoadPendingApplications(
    const std::string& respondent_id,
    std::vector<ApplicationRecord>* applications) {
    if (applications == nullptr) {
        return RepositoryResult::storage_error;
    }
    std::vector<im::friend_data::FriendApplication> entities;
    const auto result = _table->LoadPendingApplications(respondent_id, &entities);
    applications->clear();
    if (result == im::friend_data::FriendTableResult::success) {
        applications->reserve(entities.size());
        for (const auto& entity : entities) {
            applications->push_back(ToRecord(entity));
        }
    }
    return MapResult(result);
} // LoadPendingApplications：读取并转换当前用户的待处理申请

RepositoryResult OdbFriendRepository::RemoveApplication(
    const std::string& event_id) {
    return MapResult(_table->RemoveApplication(event_id));
} // RemoveApplication：按事件通过 ODB 删除好友申请

RepositoryResult OdbFriendRepository::CreateRelationPair(
    const std::string& user_id,
    const std::string& peer_id) {
    return MapResult(_table->InsertRelationPair(user_id, peer_id));
} // CreateRelationPair：通过 ODB 写入双向好友关系

RepositoryResult OdbFriendRepository::RemoveRelationPair(
    const std::string& user_id,
    const std::string& peer_id) {
    return MapResult(_table->RemoveRelationPair(user_id, peer_id));
} // RemoveRelationPair：通过 ODB 删除双向好友关系

RepositoryResult OdbFriendRepository::CreateSession(
    const SessionRecord& session) {
    const auto type = session._session_type == SessionType::single
        ? im::friend_data::ChatSessionType::single
        : im::friend_data::ChatSessionType::group;
    return MapResult(_table->InsertSession(im::friend_data::ChatSession(
        session._session_id, session._session_name, type)));
} // CreateSession：把服务会话记录转换后写入 ODB

RepositoryResult OdbFriendRepository::AddMembers(
    const std::string& session_id,
    const std::vector<std::string>& member_ids) {
    return MapResult(_table->InsertMembers(session_id, member_ids));
} // AddMembers：按课程 2B 原始成员列表写入 ODB

RepositoryResult OdbFriendRepository::RemoveSingleSession(
    const std::string& user_id,
    const std::string& peer_id) {
    return MapResult(_table->RemoveSingleSession(user_id, peer_id));
} // RemoveSingleSession：通过 ODB 删除好友对单聊会话和成员

RepositoryResult OdbFriendRepository::LoadSessions(
    const std::string& user_id,
    std::vector<SessionRecord>* sessions) {
    if (sessions == nullptr) {
        return RepositoryResult::storage_error;
    }
    std::vector<im::friend_data::SessionSummary> summaries;
    const auto result = _table->LoadSessions(user_id, &summaries);
    sessions->clear();
    if (result == im::friend_data::FriendTableResult::success) {
        sessions->reserve(summaries.size());
        for (const auto& summary : summaries) {
            sessions->push_back({
                summary._session_id,
                summary._session_name,
                summary._session_type ==
                        im::friend_data::ChatSessionType::single
                    ? SessionType::single
                    : SessionType::group,
                summary._peer_id});
        }
    }
    return MapResult(result);
} // LoadSessions：读取并转换当前用户参与的单聊和群聊会话

RepositoryResult OdbFriendRepository::LoadMembers(
    const std::string& session_id,
    std::vector<std::string>* member_ids) {
    return MapResult(_table->LoadMembers(session_id, member_ids));
} // LoadMembers：通过 ODB 读取指定会话成员 ID

} // namespace im::friend_service
