#include "im/qt/friend_api.h"

#include "im/qt/protobuf_http_client.h"

#include "friend.qpb.h"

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
} // InvalidMutationClientResult：构造协议客户端缺失时的好友申请错误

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

} // namespace im::qt
