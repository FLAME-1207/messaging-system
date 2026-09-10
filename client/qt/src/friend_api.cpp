#include "im/qt/friend_api.h"

#include "im/qt/protobuf_http_client.h"

#include "friend.qpb.h"

#include <QSet>

#include <utility>

namespace {

im::qt::FriendListResult InvalidListClientResult() {
    im::qt::FriendListResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("好友 API 未正确初始化");
    return result;
} // InvalidListClientResult：构造协议客户端缺失时的好友列表错误

im::qt::FriendMutationResult InvalidMutationClientResult() {
    im::qt::FriendMutationResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("好友 API 未正确初始化");
    return result;
} // InvalidMutationClientResult：构造协议客户端缺失时的好友写操作错误

im::qt::PendingFriendListResult InvalidPendingClientResult() {
    im::qt::PendingFriendListResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("好友 API 未正确初始化");
    return result;
} // InvalidPendingClientResult：构造协议客户端缺失时的待处理申请错误

bool AppendUser(const bite_im::UserInfo& source,
                QList<im::qt::FriendUser>* users) {
    if (users == nullptr || source.userId().isEmpty()
        || source.nickname().isEmpty()) {
        return false;
    }
    im::qt::FriendUser user;
    user.userId = source.userId();
    user.nickname = source.nickname();
    user.description = source.description();
    user.phone = source.phone();
    user.avatar = source.avatar();
    users->push_back(std::move(user));
    return true;
} // AppendUser：校验并把协议用户资料映射为好友域数据

bool MapUser(const bite_im::UserInfo& source,
             im::qt::FriendUser* user) {
    if (user == nullptr || source.userId().isEmpty()
        || source.nickname().isEmpty()) {
        return false;
    }
    user->userId = source.userId();
    user->nickname = source.nickname();
    user->description = source.description();
    user->phone = source.phone();
    user->avatar = source.avatar();
    return true;
} // MapUser：把完整协议用户资料映射到单个好友域对象

template <typename UserRange>
im::qt::FriendListResult MapUsers(
    im::qt::ClientError error,
    const UserRange& source) {
    im::qt::FriendListResult result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    for (const auto& user : source) {
        if (!AppendUser(user, &result.users)) {
            result.users.clear();
            result.error.code = im::qt::ClientErrorCode::MalformedProtobuf;
            result.error.message = QStringLiteral("好友响应包含不完整用户资料");
            break;
        }
    }
    return result;
} // MapUsers：映射用户列表并拒绝缺少稳定身份的成功响应

im::qt::PendingFriendListResult MapPendingApplications(
    im::qt::ClientError error,
    const QList<bite_im::FriendEvent>& source) {
    im::qt::PendingFriendListResult result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    QSet<QString> event_ids;
    for (const auto& event : source) {
        im::qt::PendingFriendApplication application;
        application.eventId = event.eventId();
        if (application.eventId.isEmpty() || !event.hasSender()
            || !MapUser(event.sender(), &application.sender)
            || event_ids.contains(application.eventId)) {
            result.applications.clear();
            result.error.code = im::qt::ClientErrorCode::MalformedProtobuf;
            result.error.message =
                QStringLiteral("待处理好友申请响应包含不完整事件");
            return result;
        }
        event_ids.insert(application.eventId);
        result.applications.push_back(std::move(application));
    }
    return result;
} // MapPendingApplications：按事件 ID 映射待处理申请并拒绝重复或不完整事件

} // namespace

namespace im::qt {

FriendApi::FriendApi(const ProtobufHttpClient* client)
    : _client(client) {
} // FriendApi：保存发送好友 Protobuf 请求的公共客户端

void FriendApi::fetchFriends(QString sessionId,
                             FriendListCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidListClientResult());
        return;
    }
    bite_im::GetFriendListReq request;
    request.setSessionId(std::move(sessionId));
    _client->post<bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
        QStringLiteral("/service/friend/get_friend_list"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            callback(MapUsers(std::move(result.error),
                              result.response.friendList()));
        });
} // fetchFriends：携带 Session 获取好友列表并映射公开资料

void FriendApi::searchUsers(QString sessionId,
                            QString searchKey,
                            FriendListCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidListClientResult());
        return;
    }
    bite_im::FriendSearchReq request;
    request.setSessionId(std::move(sessionId));
    request.setSearchKey(std::move(searchKey));
    _client->post<bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
        QStringLiteral("/service/friend/search_friend"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            callback(MapUsers(std::move(result.error),
                              result.response.userInfo()));
        });
} // searchUsers：携带 Session 和关键词搜索非好友候选用户

void FriendApi::sendFriendApplication(
    QString sessionId,
    QString respondentId,
    FriendMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidMutationClientResult());
        return;
    }
    bite_im::FriendAddReq request;
    request.setSessionId(std::move(sessionId));
    request.setRespondentId(std::move(respondentId));
    _client->post<bite_im::FriendAddReq, bite_im::FriendAddRsp>(
        QStringLiteral("/service/friend/add_friend_apply"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            FriendMutationResult mutationResult;
            mutationResult.error = std::move(result.error);
            if (mutationResult.isOk()
                && result.response.notifyEventId().isEmpty()) {
                mutationResult.error.code =
                    ClientErrorCode::MalformedProtobuf;
                mutationResult.error.message =
                    QStringLiteral("好友申请响应缺少事件 ID");
            }
            callback(std::move(mutationResult));
        });
} // sendFriendApplication：向候选用户发送申请并校验成功事件闭环

void FriendApi::fetchPendingApplications(
    QString sessionId,
    PendingFriendListCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidPendingClientResult());
        return;
    }
    bite_im::GetPendingFriendEventListReq request;
    request.setSessionId(std::move(sessionId));
    _client->post<bite_im::GetPendingFriendEventListReq,
                  bite_im::GetPendingFriendEventListRsp>(
        QStringLiteral("/service/friend/get_pending_friend_events"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            callback(MapPendingApplications(std::move(result.error),
                                             result.response.event()));
        });
} // fetchPendingApplications：携带 Session 获取并校验待处理好友申请

void FriendApi::processFriendApplication(
    QString sessionId,
    QString eventId,
    QString applicantId,
    bool agree,
    FriendMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidMutationClientResult());
        return;
    }
    bite_im::FriendAddProcessReq request;
    request.setSessionId(std::move(sessionId));
    request.setNotifyEventId(std::move(eventId));
    request.setApplyUserId(std::move(applicantId));
    request.setAgree(agree);
    _client->post<bite_im::FriendAddProcessReq,
                  bite_im::FriendAddProcessRsp>(
        QStringLiteral("/service/friend/add_friend_process"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            FriendMutationResult mutation_result;
            mutation_result.error = std::move(result.error);
            callback(std::move(mutation_result));
        });
} // processFriendApplication：用事件 ID 和申请人身份提交同意或拒绝结果

void FriendApi::removeFriend(QString sessionId,
                             QString peerId,
                             FriendMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidMutationClientResult());
        return;
    }
    bite_im::FriendRemoveReq request;
    request.setSessionId(std::move(sessionId));
    request.setPeerId(std::move(peerId));
    _client->post<bite_im::FriendRemoveReq, bite_im::FriendRemoveRsp>(
        QStringLiteral("/service/friend/remove_friend"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            FriendMutationResult mutation_result;
            mutation_result.error = std::move(result.error);
            callback(std::move(mutation_result));
        });
} // removeFriend：携带 Session 删除指定好友并映射业务结果

} // namespace im::qt
