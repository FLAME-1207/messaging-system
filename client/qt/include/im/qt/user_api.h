#pragma once

#include "im/qt/auth_service.h"
#include "im/qt/profile_service.h"

namespace im::qt {

class ProtobufHttpClient;

class UserApi final : public AuthService, public ProfileService {
public:
    explicit UserApi(const ProtobufHttpClient* client);

    void login(QString nickname,
               QString password,
               AuthCallback callback) override;
    void registerUser(QString nickname,
                      QString password,
                      AuthCallback callback) override;
    void requestPhoneCode(QString phone,
                          PhoneCodeCallback callback) override;
    void phoneLogin(QString phone,
                    QString verifyCodeId,
                    QString verifyCode,
                    AuthCallback callback) override;
    void phoneRegister(QString phone,
                       QString verifyCodeId,
                       QString verifyCode,
                       AuthCallback callback) override;
    void fetchCurrentProfile(QString sessionId,
                             ProfileCallback callback) override;
    void requestProfilePhoneCode(QString phone,
                                 PhoneCodeCallback callback) override;
    void setNickname(QString sessionId,
                     QString nickname,
                     ProfileMutationCallback callback) override;
    void setDescription(QString sessionId,
                        QString description,
                        ProfileMutationCallback callback) override;
    void setAvatar(QString sessionId,
                   QByteArray avatar,
                   ProfileMutationCallback callback) override;
    void setPhone(QString sessionId,
                  QString phone,
                  QString verifyCodeId,
                  QString verifyCode,
                  ProfileMutationCallback callback) override;

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
