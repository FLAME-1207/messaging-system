#pragma once

#include "im/qt/client_error.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

namespace im::qt {

struct FriendUser {
    QString userId;
    QString nickname;
    QString description;
    QString phone;
    QByteArray avatar;
};

struct FriendListResult {
    ClientError error;
    QList<FriendUser> users;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断好友列表或搜索请求是否成功
};

struct FriendMutationResult {
    ClientError error;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断好友申请请求是否成功
};

using FriendListCallback = std::function<void(FriendListResult)>;
using FriendMutationCallback = std::function<void(FriendMutationResult)>;

class FriendService {
public:
    virtual ~FriendService() = default; // ~FriendService：允许通过好友服务抽象安全销毁具体 API

    virtual void fetchFriends(QString sessionId,
                              FriendListCallback callback) = 0;
    virtual void searchUsers(QString sessionId,
                             QString searchKey,
                             FriendListCallback callback) = 0;
    virtual void sendFriendApplication(
        QString sessionId,
        QString respondentId,
        FriendMutationCallback callback) = 0;
};

} // namespace im::qt
