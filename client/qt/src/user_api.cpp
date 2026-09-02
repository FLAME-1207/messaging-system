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

} // namespace im::qt
