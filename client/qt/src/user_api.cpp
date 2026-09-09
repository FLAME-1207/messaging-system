#include "im/qt/user_api.h"

#include "im/qt/protobuf_http_client.h"

#include "user.qpb.h"

#include <utility>

namespace {

im::qt::AuthResult InvalidClientResult() {
    im::qt::AuthResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("用户 API 未正确初始化");
    return result;
} // InvalidClientResult：构造协议客户端缺失时的统一认证错误

im::qt::PhoneCodeResult InvalidPhoneCodeClientResult() {
    im::qt::PhoneCodeResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("用户 API 未正确初始化");
    return result;
} // InvalidPhoneCodeClientResult：构造协议客户端缺失时的验证码签发错误

im::qt::ProfileResult InvalidProfileClientResult() {
    im::qt::ProfileResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("用户 API 未正确初始化");
    return result;
} // InvalidProfileClientResult：构造协议客户端缺失时的统一资料错误

im::qt::ProfileMutationResult InvalidProfileMutationClientResult() {
    im::qt::ProfileMutationResult result;
    result.error.code = im::qt::ClientErrorCode::InvalidRequest;
    result.error.message = QStringLiteral("用户 API 未正确初始化");
    return result;
} // InvalidProfileMutationClientResult：构造协议客户端缺失时的统一资料修改错误

} // namespace

namespace im::qt {

UserApi::UserApi(const ProtobufHttpClient* client)
    : _client(client) {
} // UserApi：保存用于发送用户 Protobuf 请求的客户端

void UserApi::login(QString nickname,
                    QString password,
                    AuthCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult());
        return;
    }

    bite_im::UserLoginReq request;
    request.setNickname(std::move(nickname));
    request.setPassword(std::move(password));
    _client->post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            AuthResult authResult;
            authResult.error = std::move(result.error);
            if (authResult.isOk()) {
                authResult.sessionId = result.response.loginSessionId();
            }
            callback(std::move(authResult));
        });
} // login：发送用户名登录请求并提取成功响应中的 Session

void UserApi::registerUser(QString nickname,
                           QString password,
                           AuthCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult());
        return;
    }

    bite_im::UserRegisterReq request;
    request.setNickname(std::move(nickname));
    request.setPassword(std::move(password));
    _client->post<bite_im::UserRegisterReq, bite_im::UserRegisterRsp>(
        QStringLiteral("/service/user/username_register"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            AuthResult authResult;
            authResult.error = std::move(result.error);
            callback(std::move(authResult));
        });
} // registerUser：发送用户名注册请求并把统一结果返回给业务层

void UserApi::requestPhoneCode(QString phone,
                               PhoneCodeCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidPhoneCodeClientResult());
        return;
    }

    bite_im::PhoneVerifyCodeReq request;
    request.setPhoneNumber(std::move(phone));
    _client->post<bite_im::PhoneVerifyCodeReq, bite_im::PhoneVerifyCodeRsp>(
        QStringLiteral("/service/user/get_phone_verify_code"),
        std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            PhoneCodeResult codeResult;
            codeResult.error = std::move(result.error);
            if (codeResult.isOk()) {
                codeResult.verifyCodeId = result.response.verifyCodeId();
            }
            callback(std::move(codeResult));
        });
} // requestPhoneCode：请求手机号验证码并只映射非敏感的凭证 ID

void UserApi::phoneLogin(QString phone,
                         QString verifyCodeId,
                         QString verifyCode,
                         AuthCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult());
        return;
    }

    bite_im::PhoneLoginReq request;
    request.setPhoneNumber(std::move(phone));
    request.setVerifyCodeId(std::move(verifyCodeId));
    request.setVerifyCode(std::move(verifyCode));
    _client->post<bite_im::PhoneLoginReq, bite_im::PhoneLoginRsp>(
        QStringLiteral("/service/user/phone_login"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            AuthResult authResult;
            authResult.error = std::move(result.error);
            if (authResult.isOk()) {
                authResult.sessionId = result.response.loginSessionId();
            }
            callback(std::move(authResult));
        });
} // phoneLogin：提交手机号通用凭证并提取成功响应中的统一 Session

void UserApi::phoneRegister(QString phone,
                            QString verifyCodeId,
                            QString verifyCode,
                            AuthCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidClientResult());
        return;
    }

    bite_im::PhoneRegisterReq request;
    request.setPhoneNumber(std::move(phone));
    request.setVerifyCodeId(std::move(verifyCodeId));
    request.setVerifyCode(std::move(verifyCode));
    _client->post<bite_im::PhoneRegisterReq, bite_im::PhoneRegisterRsp>(
        QStringLiteral("/service/user/phone_register"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            AuthResult authResult;
            authResult.error = std::move(result.error);
            callback(std::move(authResult));
        });
} // phoneRegister：提交手机号通用凭证并返回不含 Session 的注册结果

void UserApi::fetchCurrentProfile(QString sessionId,
                                  ProfileCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidProfileClientResult());
        return;
    }

    bite_im::GetUserInfoReq request;
    request.setSessionId(std::move(sessionId));
    _client->post<bite_im::GetUserInfoReq, bite_im::GetUserInfoRsp>(
        QStringLiteral("/service/user/get_user_info"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            ProfileResult profileResult;
            profileResult.error = std::move(result.error);
            if (profileResult.isOk() && !result.response.hasUserInfo()) {
                profileResult.error.code = ClientErrorCode::MalformedProtobuf;
                profileResult.error.message =
                    QStringLiteral("个人资料响应缺少 user_info");
            } else if (profileResult.isOk()) {
                const auto& userInfo = result.response.userInfo();
                profileResult.profile.userId = userInfo.userId();
                profileResult.profile.nickname = userInfo.nickname();
                profileResult.profile.description = userInfo.description();
                profileResult.profile.phone = userInfo.phone();
                profileResult.profile.avatar = userInfo.avatar();
            }
            callback(std::move(profileResult));
        });
} // fetchCurrentProfile：只携带 Session 查询本人资料并映射文字与头像字段

void UserApi::requestProfilePhoneCode(QString phone,
                                      PhoneCodeCallback callback) {
    requestPhoneCode(std::move(phone), std::move(callback));
} // requestProfilePhoneCode：复用公开验证码路由为资料页签发手机号换绑凭证

void UserApi::setNickname(QString sessionId,
                          QString nickname,
                          ProfileMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidProfileMutationClientResult());
        return;
    }

    bite_im::SetUserNicknameReq request;
    request.setSessionId(std::move(sessionId));
    request.setNickname(std::move(nickname));
    _client->post<bite_im::SetUserNicknameReq, bite_im::SetUserNicknameRsp>(
        QStringLiteral("/service/user/set_nickname"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            ProfileMutationResult mutationResult;
            mutationResult.error = std::move(result.error);
            callback(std::move(mutationResult));
        });
} // setNickname：只携带 Session 和新昵称调用受保护的昵称修改路由

void UserApi::setDescription(QString sessionId,
                             QString description,
                             ProfileMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidProfileMutationClientResult());
        return;
    }

    bite_im::SetUserDescriptionReq request;
    request.setSessionId(std::move(sessionId));
    request.setDescription(std::move(description));
    _client->post<bite_im::SetUserDescriptionReq,
                  bite_im::SetUserDescriptionRsp>(
        QStringLiteral("/service/user/set_description"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            ProfileMutationResult mutationResult;
            mutationResult.error = std::move(result.error);
            callback(std::move(mutationResult));
        });
} // setDescription：只携带 Session 和可为空的新签名调用受保护修改路由

void UserApi::setAvatar(QString sessionId,
                        QByteArray avatar,
                        ProfileMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidProfileMutationClientResult());
        return;
    }

    bite_im::SetUserAvatarReq request;
    request.setSessionId(std::move(sessionId));
    request.setAvatar(std::move(avatar));
    _client->post<bite_im::SetUserAvatarReq, bite_im::SetUserAvatarRsp>(
        QStringLiteral("/service/user/set_avatar"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            ProfileMutationResult mutationResult;
            mutationResult.error = std::move(result.error);
            callback(std::move(mutationResult));
        });
} // setAvatar：只携带 Session 和原始头像字节调用受保护的头像修改路由

void UserApi::setPhone(QString sessionId,
                       QString phone,
                       QString verifyCodeId,
                       QString verifyCode,
                       ProfileMutationCallback callback) {
    if (!callback) {
        return;
    }
    if (_client == nullptr) {
        callback(InvalidProfileMutationClientResult());
        return;
    }

    bite_im::SetUserPhoneNumberReq request;
    request.setSessionId(std::move(sessionId));
    request.setPhoneNumber(std::move(phone));
    request.setPhoneVerifyCodeId(std::move(verifyCodeId));
    request.setPhoneVerifyCode(std::move(verifyCode));
    _client->post<bite_im::SetUserPhoneNumberReq,
                  bite_im::SetUserPhoneNumberRsp>(
        QStringLiteral("/service/user/set_phone"), std::move(request),
        [callback = std::move(callback)](auto result) mutable {
            ProfileMutationResult mutationResult;
            mutationResult.error = std::move(result.error);
            callback(std::move(mutationResult));
        });
} // setPhone：提交 Session、新手机号和绑定凭证调用受保护的换绑路由

} // namespace im::qt
