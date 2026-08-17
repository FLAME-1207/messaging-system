#include "im/friend/friend_service_impl.h"

#include "im/logging/logger.h"

#include <brpc/closure_guard.h>

#include <algorithm>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace im::friend_service {
namespace {

template <typename Response>
void SetFailure(
    const std::string& request_id,
    const std::string& error_message,
    Response* response) {
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message);
} // SetFailure：清空可能存在的部分结果并组织好友 RPC 失败响应

template <typename Response>
void SetSuccess(const std::string& request_id, Response* response) {
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(true);
} // SetSuccess：清空旧内容并组织好友 RPC 成功响应头

std::vector<std::string> NormalizeIds(std::vector<std::string> ids) {
    ids.erase(
        std::remove(ids.begin(), ids.end(), std::string()), ids.end());
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
} // NormalizeIds：移除空值和重复值并按用户 ID 提供稳定顺序

bool ReadStrictUsers(
    const std::shared_ptr<FriendUserReader>& reader,
    const std::string& request_id,
    const std::vector<std::string>& user_ids,
    std::unordered_map<std::string, bite_im::UserInfo>* users) {
    if (users == nullptr || !reader->ReadMany(request_id, user_ids, users)) {
        return false;
    }
    for (const auto& user_id : user_ids) {
        const auto iterator = users->find(user_id);
        if (iterator == users->end() || iterator->second.user_id() != user_id) {
            users->clear();
            return false;
        }
    }
    return users->size() == user_ids.size();
} // ReadStrictUsers：严格批查全部用户并拒绝缺项、错配或额外结果

bool HasTrustedIdentity(const std::string& request_id, const std::string& user_id) {
    return !request_id.empty() && !user_id.empty();
} // HasTrustedIdentity：检查好友 RPC 是否携带请求 ID 与网关注入用户 ID

} // namespace

FriendServiceImpl::FriendServiceImpl(
    std::shared_ptr<FriendRepository> repository,
    std::shared_ptr<FriendUserReader> user_reader,
    std::shared_ptr<FriendUserSearch> user_search,
    std::shared_ptr<RecentMessageReader> recent_message_reader,
    IdGenerator event_id_generator,
    IdGenerator session_id_generator)
    : _repository(std::move(repository)),
      _user_reader(std::move(user_reader)),
      _user_search(std::move(user_search)),
      _recent_message_reader(std::move(recent_message_reader)),
      _event_id_generator(std::move(event_id_generator)),
      _session_id_generator(std::move(session_id_generator)) {
    if (_repository == nullptr || _user_reader == nullptr ||
        _user_search == nullptr || _recent_message_reader == nullptr ||
        !_event_id_generator || !_session_id_generator) {
        throw std::invalid_argument("friend service dependency must not be null");
    }
} // FriendServiceImpl：保存好友仓储、用户搜索、跨服务读取器与可注入 ID 生成器

void FriendServiceImpl::GetFriendList(
    google::protobuf::RpcController* controller,
    const bite_im::GetFriendListReq* request,
    bite_im::GetFriendListRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id())) {
        SetFailure(request_id, "好友列表请求参数不合法", response);
        return;
    }
    std::vector<std::string> friend_ids;
    if (_repository->LoadFriendIds(request->user_id(), &friend_ids) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友关系数据库暂不可用", response);
        return;
    }
    friend_ids = NormalizeIds(std::move(friend_ids));
    std::unordered_map<std::string, bite_im::UserInfo> users;
    if (!ReadStrictUsers(_user_reader, request_id, friend_ids, &users)) {
        SetFailure(request_id, "好友资料补全失败", response);
        return;
    }
    SetSuccess(request_id, response);
    for (const auto& friend_id : friend_ids) {
        response->add_friend_list()->CopyFrom(users.at(friend_id));
    }
} // GetFriendList：稳定读取当前用户好友并严格补全全部公开资料

void FriendServiceImpl::FriendRemove(
    google::protobuf::RpcController* controller,
    const bite_im::FriendRemoveReq* request,
    bite_im::FriendRemoveRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->peer_id().empty()) {
        SetFailure(request_id, "删除好友请求参数不合法", response);
        return;
    }
    if (_repository->RemoveRelationPair(
            request->user_id(), request->peer_id()) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友关系删除失败", response);
        return;
    }
    if (_repository->RemoveSingleSession(
            request->user_id(), request->peer_id()) !=
        RepositoryResult::success) {
        SetFailure(request_id, "单聊会话删除失败", response);
        return;
    }
    SetSuccess(request_id, response);
} // FriendRemove：按 1B 顺序先删双向关系再独立删除单聊会话与成员

void FriendServiceImpl::FriendAdd(
    google::protobuf::RpcController* controller,
    const bite_im::FriendAddReq* request,
    bite_im::FriendAddRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->respondent_id().empty()) {
        SetFailure(request_id, "好友申请请求参数不合法", response);
        return;
    }
    bool relation_exists = false;
    if (_repository->RelationExists(
            request->user_id(), request->respondent_id(), &relation_exists) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友关系数据库暂不可用", response);
        return;
    }
    if (relation_exists) {
        SetFailure(request_id, "双方已经是好友", response);
        return;
    }
    ApplicationRecord existing;
    const auto existing_result = _repository->FindApplicationByPair(
        request->user_id(), request->respondent_id(), &existing);
    if (existing_result == RepositoryResult::success) {
        SetFailure(request_id, "同方向好友申请已存在", response);
        return;
    }
    if (existing_result != RepositoryResult::not_found) {
        SetFailure(request_id, "好友申请数据库暂不可用", response);
        return;
    }
    const std::string event_id = _event_id_generator();
    if (event_id.empty() ||
        _repository->CreateApplication(
            {event_id, request->user_id(), request->respondent_id()}) !=
            RepositoryResult::success) {
        SetFailure(request_id, "好友申请创建失败", response);
        return;
    }
    SetSuccess(request_id, response);
    response->set_notify_event_id(event_id);
} // FriendAdd：按 1B 检查同方向重复后创建并返回可闭环的申请事件 ID

void FriendServiceImpl::FriendAddProcess(
    google::protobuf::RpcController* controller,
    const bite_im::FriendAddProcessReq* request,
    bite_im::FriendAddProcessRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->notify_event_id().empty() || request->apply_user_id().empty()) {
        SetFailure(request_id, "好友申请处理参数不合法", response);
        return;
    }
    ApplicationRecord application;
    if (_repository->LoadApplicationByEvent(
            request->notify_event_id(), &application) !=
            RepositoryResult::success ||
        application._event_id != request->notify_event_id() ||
        application._applicant_id != request->apply_user_id() ||
        application._respondent_id != request->user_id()) {
        SetFailure(request_id, "好友申请事件不存在或无权处理", response);
        return;
    }
    if (_repository->RemoveApplication(application._event_id) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友申请删除失败", response);
        return;
    }
    if (!request->agree()) {
        SetSuccess(request_id, response);
        return;
    }
    if (_repository->CreateRelationPair(
            application._applicant_id, application._respondent_id) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友关系创建失败", response);
        return;
    }
    const std::string session_id = _session_id_generator();
    if (session_id.empty() ||
        _repository->CreateSession(
            {session_id, std::string(), SessionType::single, std::string()}) !=
            RepositoryResult::success) {
        SetFailure(request_id, "单聊会话创建失败", response);
        return;
    }
    if (_repository->AddMembers(
            session_id,
            {application._applicant_id, application._respondent_id}) !=
        RepositoryResult::success) {
        SetFailure(request_id, "单聊成员创建失败", response);
        return;
    }
    SetSuccess(request_id, response);
    response->set_new_session_id(session_id);
} // FriendAddProcess：按事件授权处理申请并以 1B 多步骤创建关系、单聊和成员

void FriendServiceImpl::FriendSearch(
    google::protobuf::RpcController* controller,
    const bite_im::FriendSearchReq* request,
    bite_im::FriendSearchRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->search_key().empty()) {
        SetFailure(request_id, "好友搜索参数不合法", response);
        return;
    }
    std::vector<std::string> excluded_ids;
    if (_repository->LoadFriendIds(request->user_id(), &excluded_ids) !=
        RepositoryResult::success) {
        SetFailure(request_id, "好友关系数据库暂不可用", response);
        return;
    }
    excluded_ids.push_back(request->user_id());
    excluded_ids = NormalizeIds(std::move(excluded_ids));
    std::vector<std::string> result_ids;
    if (_user_search->Search(
            request->search_key(), excluded_ids, &result_ids) !=
        UserSearchResult::loaded) {
        SetFailure(request_id, "用户搜索服务暂不可用", response);
        return;
    }
    result_ids = NormalizeIds(std::move(result_ids));
    std::unordered_map<std::string, bite_im::UserInfo> users;
    if (!ReadStrictUsers(_user_reader, request_id, result_ids, &users)) {
        SetFailure(request_id, "搜索用户资料补全失败", response);
        return;
    }
    SetSuccess(request_id, response);
    for (const auto& user_id : result_ids) {
        response->add_user_info()->CopyFrom(users.at(user_id));
    }
} // FriendSearch：排除自己和好友后分型搜索并稳定补全候选用户资料

void FriendServiceImpl::GetChatSessionList(
    google::protobuf::RpcController* controller,
    const bite_im::GetChatSessionListReq* request,
    bite_im::GetChatSessionListRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id())) {
        SetFailure(request_id, "会话列表请求参数不合法", response);
        return;
    }
    std::vector<SessionRecord> sessions;
    if (_repository->LoadSessions(request->user_id(), &sessions) !=
        RepositoryResult::success) {
        SetFailure(request_id, "会话数据库暂不可用", response);
        return;
    }
    std::sort(
        sessions.begin(), sessions.end(),
        [](const SessionRecord& left, const SessionRecord& right) {
            return left._session_id < right._session_id;
        }); // session_order：按会话 ID 冻结列表稳定顺序
    sessions.erase(
        std::unique(
            sessions.begin(), sessions.end(),
            [](const SessionRecord& left, const SessionRecord& right) {
                return left._session_id == right._session_id;
            }),
        sessions.end());
    std::vector<std::string> peer_ids;
    for (const auto& session : sessions) {
        if (session._session_id.empty() ||
            (session._session_type == SessionType::single &&
             session._peer_id.empty())) {
            SetFailure(request_id, "会话数据不完整", response);
            return;
        }
        if (session._session_type == SessionType::single) {
            peer_ids.push_back(session._peer_id);
        }
    }
    peer_ids = NormalizeIds(std::move(peer_ids));
    std::unordered_map<std::string, bite_im::UserInfo> peers;
    if (!ReadStrictUsers(_user_reader, request_id, peer_ids, &peers)) {
        SetFailure(request_id, "单聊对端资料补全失败", response);
        return;
    }
    SetSuccess(request_id, response);
    for (const auto& session : sessions) {
        auto* info = response->add_chat_session_info_list();
        info->set_chat_session_id(session._session_id);
        if (session._session_type == SessionType::single) {
            const auto& peer = peers.at(session._peer_id);
            info->set_single_chat_friend_id(session._peer_id);
            info->set_chat_session_name(peer.nickname());
            info->set_avatar(peer.avatar());
        } else {
            info->set_chat_session_name(session._session_name);
        }
        bite_im::MessageInfo message;
        const auto recent_result = _recent_message_reader->ReadOne(
            request_id, session._session_id, &message);
        if (recent_result == RecentMessageResult::found) {
            info->mutable_prev_message()->CopyFrom(message);
        } else if (recent_result == RecentMessageResult::unavailable) {
            IM_LOG_WARN(
                "会话 {} 最近消息不可用，按课程语义省略预览",
                session._session_id);
        }
    }
} // GetChatSessionList：稳定组合单群聊资料并对最近消息空结果或故障尽力降级

void FriendServiceImpl::ChatSessionCreate(
    google::protobuf::RpcController* controller,
    const bite_im::ChatSessionCreateReq* request,
    bite_im::ChatSessionCreateRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->chat_session_name().empty()) {
        SetFailure(request_id, "群聊创建参数不合法", response);
        return;
    }
    const std::string session_id = _session_id_generator();
    if (session_id.empty() ||
        _repository->CreateSession(
            {session_id,
             request->chat_session_name(),
             SessionType::group,
             std::string()}) != RepositoryResult::success) {
        SetFailure(request_id, "群聊会话创建失败", response);
        return;
    }
    const std::vector<std::string> member_ids(
        request->member_id_list().begin(), request->member_id_list().end());
    if (_repository->AddMembers(session_id, member_ids) !=
        RepositoryResult::success) {
        SetFailure(request_id, "群聊成员创建失败", response);
        return;
    }
    SetSuccess(request_id, response);
    auto* info = response->mutable_chat_session_info();
    info->set_chat_session_id(session_id);
    info->set_chat_session_name(request->chat_session_name());
} // ChatSessionCreate：按 2B 原样使用客户端成员列表并以 1B 两步骤创建群聊

void FriendServiceImpl::GetChatSessionMember(
    google::protobuf::RpcController* controller,
    const bite_im::GetChatSessionMemberReq* request,
    bite_im::GetChatSessionMemberRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id()) ||
        request->chat_session_id().empty()) {
        SetFailure(request_id, "会话成员请求参数不合法", response);
        return;
    }
    std::vector<std::string> member_ids;
    if (_repository->LoadMembers(request->chat_session_id(), &member_ids) !=
        RepositoryResult::success) {
        SetFailure(request_id, "会话成员数据库暂不可用", response);
        return;
    }
    member_ids = NormalizeIds(std::move(member_ids));
    std::unordered_map<std::string, bite_im::UserInfo> users;
    if (!ReadStrictUsers(_user_reader, request_id, member_ids, &users)) {
        SetFailure(request_id, "会话成员资料补全失败", response);
        return;
    }
    SetSuccess(request_id, response);
    for (const auto& member_id : member_ids) {
        response->add_member_info_list()->CopyFrom(users.at(member_id));
    }
} // GetChatSessionMember：按 2B 不校验请求者成员资格并稳定返回完整成员资料

void FriendServiceImpl::GetPendingFriendEventList(
    google::protobuf::RpcController* controller,
    const bite_im::GetPendingFriendEventListReq* request,
    bite_im::GetPendingFriendEventListRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (!HasTrustedIdentity(request_id, request->user_id())) {
        SetFailure(request_id, "待处理申请请求参数不合法", response);
        return;
    }
    std::vector<ApplicationRecord> applications;
    if (_repository->LoadPendingApplications(
            request->user_id(), &applications) != RepositoryResult::success) {
        SetFailure(request_id, "好友申请数据库暂不可用", response);
        return;
    }
    std::sort(
        applications.begin(), applications.end(),
        [](const ApplicationRecord& left, const ApplicationRecord& right) {
            return left._event_id < right._event_id;
        }); // application_order：按事件 ID 冻结待处理申请稳定顺序
    std::vector<std::string> applicant_ids;
    for (const auto& application : applications) {
        if (application._event_id.empty() ||
            application._applicant_id.empty() ||
            application._respondent_id != request->user_id()) {
            SetFailure(request_id, "好友申请数据不完整", response);
            return;
        }
        applicant_ids.push_back(application._applicant_id);
    }
    applicant_ids = NormalizeIds(std::move(applicant_ids));
    std::unordered_map<std::string, bite_im::UserInfo> users;
    if (!ReadStrictUsers(_user_reader, request_id, applicant_ids, &users)) {
        SetFailure(request_id, "好友申请人资料补全失败", response);
        return;
    }
    SetSuccess(request_id, response);
    for (const auto& application : applications) {
        auto* event = response->add_event();
        event->set_event_id(application._event_id);
        event->mutable_sender()->CopyFrom(users.at(application._applicant_id));
    }
} // GetPendingFriendEventList：按事件稳定返回待处理申请并补齐事件 ID 与申请人资料

} // namespace im::friend_service
