#pragma once

#include "im/qt/client_error.h"
#include "im/qt/friend_service.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

namespace im::qt {

enum class ChatSessionKind {
    Single,
    Group,
};

struct ChatSessionSummary {
    QString sessionId;
    QString name;
    ChatSessionKind kind = ChatSessionKind::Group;
    QString singlePeerId;
    QByteArray avatar;
    QString previewText;
    QString latestMessageId;
    qint64 latestTimestamp = 0;
    int unreadCount = 0;
};

struct SessionListResult {
    ClientError error;
    QList<ChatSessionSummary> sessions;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断会话列表请求是否成功
};

struct SessionCreateResult {
    ClientError error;
    ChatSessionSummary session;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断群聊创建请求是否成功
};

struct SessionMemberResult {
    ClientError error;
    QList<FriendUser> members;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断会话成员请求是否成功
};

using SessionListCallback = std::function<void(SessionListResult)>;
using SessionCreateCallback = std::function<void(SessionCreateResult)>;
using SessionMemberCallback = std::function<void(SessionMemberResult)>;

class SessionService {
public:
    virtual ~SessionService() = default; // ~SessionService：允许通过会话服务抽象安全销毁具体 API

    virtual void fetchSessions(QString sessionId,
                               SessionListCallback callback) = 0;
    virtual void createGroup(QString sessionId,
                             QString groupName,
                             QList<QString> memberIds,
                             SessionCreateCallback callback) = 0;
    virtual void fetchMembers(QString sessionId,
                              QString chatSessionId,
                              SessionMemberCallback callback) = 0;
};

} // namespace im::qt
