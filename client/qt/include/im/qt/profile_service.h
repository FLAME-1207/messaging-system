#pragma once

#include "im/qt/auth_service.h"
#include "im/qt/client_error.h"

#include <QByteArray>
#include <QString>

#include <functional>

namespace im::qt {

struct UserProfile {
    QString userId;
    QString nickname;
    QString description;
    QString phone;
    QByteArray avatar;
};

struct ProfileResult {
    ClientError error;
    UserProfile profile;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断个人资料 API 调用是否成功
};

using ProfileCallback = std::function<void(ProfileResult)>;

struct ProfileMutationResult {
    ClientError error;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断个人资料修改 API 调用是否成功
};

using ProfileMutationCallback = std::function<void(ProfileMutationResult)>;

class ProfileService {
public:
    virtual ~ProfileService() = default; // ~ProfileService：允许通过资料服务抽象安全销毁具体 API

    virtual void fetchCurrentProfile(QString sessionId,
                                     ProfileCallback callback) = 0;
    virtual void requestProfilePhoneCode(QString phone,
                                         PhoneCodeCallback callback) = 0;
    virtual void setNickname(QString sessionId,
                             QString nickname,
                             ProfileMutationCallback callback) = 0;
    virtual void setDescription(QString sessionId,
                                QString description,
                                ProfileMutationCallback callback) = 0;
    virtual void setAvatar(QString sessionId,
                           QByteArray avatar,
                           ProfileMutationCallback callback) = 0;
    virtual void setPhone(QString sessionId,
                          QString phone,
                          QString verifyCodeId,
                          QString verifyCode,
                          ProfileMutationCallback callback) = 0;
};

} // namespace im::qt
