#include "im/friend/friend_table.h"

#include "im/logging/logger.h"

#include <odb/transaction.hxx>

#include <exception>
#include <utility>

namespace im::friend_data {
namespace {

template <typename Object, typename Query>
bool QueryFirst(
    const std::shared_ptr<::odb::core::database>& db,
    const Query& query,
    Object* object) {
    ::odb::result<Object> result(db->query<Object>(query));
    auto iterator = result.begin();
    if (iterator == result.end()) {
        return false;
    }
    if (object != nullptr) {
        *object = *iterator;
    }
    return true;
} // QueryFirst：读取满足 ODB 条件的第一条对象并报告是否存在

} // namespace

FriendTable::FriendTable(std::shared_ptr<::odb::core::database> db)
    : _db(std::move(db)) {
} // FriendTable：保存好友数据使用的 ODB 数据库对象

FriendTableResult FriendTable::LoadFriendIds(
    const std::string& user_id,
    std::vector<std::string>* friend_ids) {
    if (_db == nullptr || user_id.empty() || friend_ids == nullptr) {
        return FriendTableResult::storage_error;
    }
    friend_ids->clear();
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Relation>;
        ::odb::result<Relation> result(
            _db->query<Relation>(query::user_id == user_id));
        for (const auto& relation : result) {
            friend_ids->push_back(relation.peer_id());
        }
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("查询好友关系失败 {}:{}", user_id, exception.what());
        friend_ids->clear();
        return FriendTableResult::storage_error;
    }
} // LoadFriendIds：读取当前用户的全部有向好友 ID 并区分存储故障

FriendTableResult FriendTable::RelationExists(
    const std::string& user_id,
    const std::string& peer_id,
    bool* exists) {
    if (_db == nullptr || user_id.empty() || peer_id.empty() || exists == nullptr) {
        return FriendTableResult::storage_error;
    }
    *exists = false;
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Relation>;
        *exists = QueryFirst<Relation>(
            _db,
            query::user_id == user_id && query::peer_id == peer_id,
            nullptr);
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "查询好友关系存在性失败 {}:{}:{}",
            user_id,
            peer_id,
            exception.what());
        return FriendTableResult::storage_error;
    }
} // RelationExists：检查指定方向好友关系是否存在并保留空结果语义

FriendTableResult FriendTable::InsertApplication(
    const FriendApplication& application) {
    if (_db == nullptr || application.event_id().empty() ||
        application.applicant_id().empty() || application.respondent_id().empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<FriendApplication>;
        if (QueryFirst<FriendApplication>(
                _db, query::event_id == application.event_id(), nullptr)) {
            return FriendTableResult::conflict;
        }
        FriendApplication persistent_application(application);
        _db->persist(persistent_application);
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "新增好友申请失败 {}:{}",
            application.event_id(),
            exception.what());
        return FriendTableResult::storage_error;
    }
} // InsertApplication：在独立事务中新增带唯一事件 ID 的好友申请

FriendTableResult FriendTable::FindApplicationByPair(
    const std::string& applicant_id,
    const std::string& respondent_id,
    FriendApplication* application) {
    if (_db == nullptr || applicant_id.empty() || respondent_id.empty() ||
        application == nullptr) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<FriendApplication>;
        const bool found = QueryFirst<FriendApplication>(
            _db,
            query::applicant_id == applicant_id &&
                query::respondent_id == respondent_id,
            application);
        transaction.commit();
        return found ? FriendTableResult::success : FriendTableResult::not_found;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "按用户对查询好友申请失败 {}:{}:{}",
            applicant_id,
            respondent_id,
            exception.what());
        return FriendTableResult::storage_error;
    }
} // FindApplicationByPair：按课程同方向用户对读取第一条待处理申请

FriendTableResult FriendTable::LoadApplicationByEvent(
    const std::string& event_id,
    FriendApplication* application) {
    if (_db == nullptr || event_id.empty() || application == nullptr) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<FriendApplication>;
        const bool found = QueryFirst<FriendApplication>(
            _db, query::event_id == event_id, application);
        transaction.commit();
        return found ? FriendTableResult::success : FriendTableResult::not_found;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("按事件查询好友申请失败 {}:{}", event_id, exception.what());
        return FriendTableResult::storage_error;
    }
} // LoadApplicationByEvent：按唯一事件 ID 读取待处理好友申请

FriendTableResult FriendTable::LoadPendingApplications(
    const std::string& respondent_id,
    std::vector<FriendApplication>* applications) {
    if (_db == nullptr || respondent_id.empty() || applications == nullptr) {
        return FriendTableResult::storage_error;
    }
    applications->clear();
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<FriendApplication>;
        ::odb::result<FriendApplication> result(
            _db->query<FriendApplication>(
                query::respondent_id == respondent_id));
        for (const auto& application : result) {
            applications->push_back(application);
        }
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "查询待处理好友申请失败 {}:{}",
            respondent_id,
            exception.what());
        applications->clear();
        return FriendTableResult::storage_error;
    }
} // LoadPendingApplications：读取当前用户收到的全部待处理好友申请

FriendTableResult FriendTable::RemoveApplication(const std::string& event_id) {
    if (_db == nullptr || event_id.empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<FriendApplication>;
        const auto erased = _db->erase_query<FriendApplication>(
            query::event_id == event_id);
        transaction.commit();
        return erased == 0 ? FriendTableResult::not_found
                           : FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("删除好友申请失败 {}:{}", event_id, exception.what());
        return FriendTableResult::storage_error;
    }
} // RemoveApplication：按事件 ID 在独立事务中删除一条好友申请

FriendTableResult FriendTable::InsertRelationPair(
    const std::string& user_id,
    const std::string& peer_id) {
    if (_db == nullptr || user_id.empty() || peer_id.empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Relation>;
        if (QueryFirst<Relation>(
                _db,
                query::user_id == user_id && query::peer_id == peer_id,
                nullptr) ||
            QueryFirst<Relation>(
                _db,
                query::user_id == peer_id && query::peer_id == user_id,
                nullptr)) {
            return FriendTableResult::conflict;
        }
        Relation forward(user_id, peer_id);
        Relation reverse(peer_id, user_id);
        _db->persist(forward);
        _db->persist(reverse);
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "新增双向好友关系失败 {}:{}:{}",
            user_id,
            peer_id,
            exception.what());
        return FriendTableResult::storage_error;
    }
} // InsertRelationPair：在单个事务中写入课程双向好友关系

FriendTableResult FriendTable::RemoveRelationPair(
    const std::string& user_id,
    const std::string& peer_id) {
    if (_db == nullptr || user_id.empty() || peer_id.empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<Relation>;
        const auto forward = _db->erase_query<Relation>(
            query::user_id == user_id && query::peer_id == peer_id);
        const auto reverse = _db->erase_query<Relation>(
            query::user_id == peer_id && query::peer_id == user_id);
        transaction.commit();
        return forward + reverse == 0 ? FriendTableResult::not_found
                                      : FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "删除双向好友关系失败 {}:{}:{}",
            user_id,
            peer_id,
            exception.what());
        return FriendTableResult::storage_error;
    }
} // RemoveRelationPair：在单个事务中删除课程双向好友关系

FriendTableResult FriendTable::InsertSession(const ChatSession& session) {
    if (_db == nullptr || session.session_id().empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<ChatSession>;
        if (QueryFirst<ChatSession>(
                _db, query::session_id == session.session_id(), nullptr)) {
            return FriendTableResult::conflict;
        }
        ChatSession persistent_session(session);
        _db->persist(persistent_session);
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "新增聊天会话失败 {}:{}",
            session.session_id(),
            exception.what());
        return FriendTableResult::storage_error;
    }
} // InsertSession：在独立事务中新增单聊或群聊会话元数据

FriendTableResult FriendTable::InsertMembers(
    const std::string& session_id,
    const std::vector<std::string>& member_ids) {
    if (_db == nullptr || session_id.empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        for (const auto& member_id : member_ids) {
            if (member_id.empty()) {
                return FriendTableResult::storage_error;
            }
            im::chat::ChatSessionMember member(session_id, member_id);
            _db->persist(member);
        }
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("新增会话成员失败 {}:{}", session_id, exception.what());
        return FriendTableResult::storage_error;
    }
} // InsertMembers：在独立事务中按客户端原始列表批量写入会话成员

FriendTableResult FriendTable::RemoveSingleSession(
    const std::string& user_id,
    const std::string& peer_id) {
    if (_db == nullptr || user_id.empty() || peer_id.empty()) {
        return FriendTableResult::storage_error;
    }
    try {
        ::odb::transaction transaction(_db->begin());
        using member_query = ::odb::query<im::chat::ChatSessionMember>;
        using session_query = ::odb::query<ChatSession>;
        std::vector<std::string> candidate_session_ids;
        {
            ::odb::result<im::chat::ChatSessionMember> memberships(
                _db->query<im::chat::ChatSessionMember>(
                    member_query::user_id == user_id));
            for (const auto& membership : memberships) {
                candidate_session_ids.push_back(membership.chat_session_id());
            }
        }
        std::string session_id;
        for (const auto& candidate_session_id : candidate_session_ids) {
            ChatSession session;
            if (!QueryFirst<ChatSession>(
                    _db,
                    session_query::session_id == candidate_session_id &&
                        session_query::session_type ==
                            static_cast<int>(ChatSessionType::single),
                    &session)) {
                continue;
            }
            if (QueryFirst<im::chat::ChatSessionMember>(
                    _db,
                    member_query::chat_session_id == session.session_id() &&
                        member_query::user_id == peer_id,
                    nullptr)) {
                session_id = session.session_id();
                break;
            }
        }
        if (session_id.empty()) {
            return FriendTableResult::not_found;
        }
        _db->erase_query<im::chat::ChatSessionMember>(
            member_query::chat_session_id == session_id);
        _db->erase_query<ChatSession>(session_query::session_id == session_id);
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "删除单聊会话失败 {}:{}:{}",
            user_id,
            peer_id,
            exception.what());
        return FriendTableResult::storage_error;
    }
} // RemoveSingleSession：在独立事务中删除指定好友对的单聊会话与全部成员

FriendTableResult FriendTable::LoadSessions(
    const std::string& user_id,
    std::vector<SessionSummary>* sessions) {
    if (_db == nullptr || user_id.empty() || sessions == nullptr) {
        return FriendTableResult::storage_error;
    }
    sessions->clear();
    try {
        ::odb::transaction transaction(_db->begin());
        using member_query = ::odb::query<im::chat::ChatSessionMember>;
        using session_query = ::odb::query<ChatSession>;
        std::vector<std::string> session_ids;
        {
            ::odb::result<im::chat::ChatSessionMember> memberships(
                _db->query<im::chat::ChatSessionMember>(
                    member_query::user_id == user_id));
            for (const auto& membership : memberships) {
                session_ids.push_back(membership.chat_session_id());
            }
        }
        for (const auto& session_id : session_ids) {
            ChatSession session;
            if (!QueryFirst<ChatSession>(
                    _db,
                    session_query::session_id == session_id,
                    &session)) {
                continue;
            }
            SessionSummary summary;
            summary._session_id = session.session_id();
            summary._session_name = session.session_name();
            summary._session_type = session.session_type();
            if (summary._session_type == ChatSessionType::single) {
                ::odb::result<im::chat::ChatSessionMember> members(
                    _db->query<im::chat::ChatSessionMember>(
                        member_query::chat_session_id == summary._session_id));
                for (const auto& member : members) {
                    if (member.user_id() != user_id) {
                        summary._peer_id = member.user_id();
                        break;
                    }
                }
            }
            sessions->push_back(std::move(summary));
        }
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("查询聊天会话失败 {}:{}", user_id, exception.what());
        sessions->clear();
        return FriendTableResult::storage_error;
    }
} // LoadSessions：读取用户参与的单聊与群聊并补出单聊对端 ID

FriendTableResult FriendTable::LoadMembers(
    const std::string& session_id,
    std::vector<std::string>* member_ids) {
    if (_db == nullptr || session_id.empty() || member_ids == nullptr) {
        return FriendTableResult::storage_error;
    }
    member_ids->clear();
    try {
        ::odb::transaction transaction(_db->begin());
        using query = ::odb::query<im::chat::ChatSessionMember>;
        ::odb::result<im::chat::ChatSessionMember> result(
            _db->query<im::chat::ChatSessionMember>(
                query::chat_session_id == session_id));
        for (const auto& member : result) {
            member_ids->push_back(member.user_id());
        }
        transaction.commit();
        return FriendTableResult::success;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("查询会话成员失败 {}:{}", session_id, exception.what());
        member_ids->clear();
        return FriendTableResult::storage_error;
    }
} // LoadMembers：按会话 ID 读取全部成员并区分成功空结果与存储故障

} // namespace im::friend_data
