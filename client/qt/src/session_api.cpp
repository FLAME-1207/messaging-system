#include "im/qt/session_api.h"

#include "im/qt/protobuf_http_client.h"
#include "im/qt/session_proto_mapper.h"

#include "friend.qpb.h"

#include <QSet>

#include <utility>

namespace im::qt {
namespace {

template <typename Result>
Result InvalidClientResult() {
    Result result;
    result.error.code = ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("会话 API 未正确初始化");
    return result;
} // InvalidClientResult：构造协议客户端缺失时的会话错误

SessionListResult MapSessions(
    ClientError error,
    const QList<bite_im::ChatSessionInfo>& source) {
    SessionListResult result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    QSet<QString> session_ids;
    for (const auto& info : source) {
        ChatSessionSummary session;
        QString mapping_error;
        if (!mapSessionInfo(info, &session, &mapping_error)
            || session_ids.contains(session.sessionId)) {
            result.sessions.clear();
            result.error.code = ClientErrorCode::MalformedProtobuf;
            result.error.message = session_ids.contains(session.sessionId)
                ? QStringLiteral("会话响应包含重复会话 ID")
                : mapping_error;
            return result;
        }
        session_ids.insert(session.sessionId);
        result.sessions.push_back(std::move(session));
    }
    return result;
} // MapSessions：映射会话快照并拒绝重复或不完整会话

SessionMemberResult MapMembers(
    ClientError error,
    const QList<bite_im::UserInfo>& source) {
    SessionMemberResult result;
    result.error = std::move(error);
    if (!result.isOk()) {
        return result;
    }
    QSet<QString> user_ids;
    for (const auto& info : source) {
        FriendUser user;
        if (!mapSessionUser(info, &user)) {
            result.members.clear();
            result.error.code = ClientErrorCode::MalformedProtobuf;
            result.error.message = QStringLiteral("会话成员响应包含不完整资料");
            return result;
        }
        if (!user_ids.contains(user.userId)) {
            user_ids.insert(user.userId);
            result.members.push_back(std::move(user));
        }
    }
    return result;
} // MapMembers：校验会话成员资料并按用户 ID 去重

} // namespace

SessionApi::SessionApi(const ProtobufHttpClient* client)
    : _client(client) {
} // SessionApi：保存发送会话 Protobuf 请求的公共客户端

void SessionApi::fetchSessions(QString sessionId,
                               SessionListCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult<SessionListResult>());
        return;
    }
    bite_im::GetChatSessionListReq request;
    request.setSessionId(std::move(sessionId));
    _client->post<bite_im::GetChatSessionListReq,
                  bite_im::GetChatSessionListRsp>(
        QStringLiteral("/service/friend/get_chat_session_list"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            callback(MapSessions(std::move(result.error),
                                 result.response.chatSessionInfoList()));
        });
} // fetchSessions：携带 Session 获取并校验会话列表快照

void SessionApi::createGroup(QString sessionId,
                             QString groupName,
                             QList<QString> memberIds,
                             SessionCreateCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult<SessionCreateResult>());
        return;
    }
    bite_im::ChatSessionCreateReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionName(std::move(groupName));
    request.setMemberIdList(std::move(memberIds));
    _client->post<bite_im::ChatSessionCreateReq,
                  bite_im::ChatSessionCreateRsp>(
        QStringLiteral("/service/friend/create_chat_session"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            SessionCreateResult create_result;
            create_result.error = std::move(result.error);
            QString mapping_error;
            if (create_result.isOk()
                && (!result.response.hasChatSessionInfo()
                    || !mapSessionInfo(result.response.chatSessionInfo(),
                                       &create_result.session,
                                       &mapping_error))) {
                create_result.error.code = ClientErrorCode::MalformedProtobuf;
                create_result.error.message = mapping_error.isEmpty()
                    ? QStringLiteral("群聊创建响应缺少会话信息")
                    : mapping_error;
            }
            callback(std::move(create_result));
        });
} // createGroup：提交去重后的群名和成员并校验返回会话

void SessionApi::fetchMembers(QString sessionId,
                              QString chatSessionId,
                              SessionMemberCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult<SessionMemberResult>());
        return;
    }
    bite_im::GetChatSessionMemberReq request;
    request.setSessionId(std::move(sessionId));
    request.setChatSessionId(std::move(chatSessionId));
    _client->post<bite_im::GetChatSessionMemberReq,
                  bite_im::GetChatSessionMemberRsp>(
        QStringLiteral("/service/friend/get_chat_session_member"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            callback(MapMembers(std::move(result.error),
                                result.response.memberInfoList()));
        });
} // fetchMembers：携带 Session 和会话 ID 获取并去重成员资料

} // namespace im::qt
