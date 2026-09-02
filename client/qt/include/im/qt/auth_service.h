#pragma once

#include "im/qt/client_error.h"

#include <QString>

#include <functional>

namespace im::qt {

struct AuthResult {
    ClientError error;
    QString sessionId;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断认证 API 调用是否成功
};

using AuthCallback = std::function<void(AuthResult)>;

class AuthService {
public:
    virtual ~AuthService() = default; // ~AuthService：允许通过认证抽象安全销毁具体 API

    virtual void login(QString nickname,
                       QString password,
                       AuthCallback callback) = 0;
    virtual void registerUser(QString nickname,
                              QString password,
                              AuthCallback callback) = 0;
};

} // namespace im::qt
