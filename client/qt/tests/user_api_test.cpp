#include "im/qt/protobuf_http_client.h"
#include "im/qt/user_api.h"

#include "user.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setNextResult(im::qt::HttpResult result) {
        _next_result = std::move(result);
    } // setNextResult：设置用户 API 下一次请求要收到的可控响应

    void post(im::qt::HttpRequest request, im::qt::HttpCallback callback) override {
        _last_request = std::move(request);
        ++_post_count;
        callback(std::move(_next_result));
    } // post：记录用户 API 请求并同步交付预设响应

    [[nodiscard]] const im::qt::HttpRequest& lastRequest() const {
        return _last_request;
    } // lastRequest：返回最近一次用户 API 发出的 HTTP 请求

    [[nodiscard]] int postCount() const {
        return _post_count;
    } // postCount：返回 fake transport 收到的请求数量

private:
    im::qt::HttpResult _next_result;
    im::qt::HttpRequest _last_request;
    int _post_count = 0;
};

QByteArray LoginResponse(const QString& sessionId) {
    bite_im::UserLoginRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    response.setLoginSessionId(sessionId);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // LoginResponse：生成固定请求 ID 的成功登录响应

QByteArray RegisterResponse(bool success, const QString& message = {}) {
    bite_im::UserRegisterRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(success);
    response.setErrmsg(message);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // RegisterResponse：生成成功或失败的用户名注册响应

QByteArray PhoneCodeResponse(const QString& verifyCodeId) {
    bite_im::PhoneVerifyCodeRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    response.setVerifyCodeId(verifyCodeId);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // PhoneCodeResponse：生成包含验证码凭证 ID 的成功响应

QByteArray PhoneLoginResponse(const QString& sessionId) {
    bite_im::PhoneLoginRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    response.setLoginSessionId(sessionId);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // PhoneLoginResponse：生成包含统一 Session 的手机号登录成功响应

QByteArray PhoneRegisterResponse() {
    bite_im::PhoneRegisterRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // PhoneRegisterResponse：生成不包含 Session 的手机号注册成功响应

QByteArray ProfileResponse() {
    bite_im::UserInfo user_info;
    user_info.setUserId(QStringLiteral("user-42"));
    user_info.setNickname(QStringLiteral("alice_42"));
    user_info.setDescription(QStringLiteral("保持好奇"));
    user_info.setPhone(QStringLiteral("13800138000"));
    user_info.setAvatar(QByteArray("P\0G", 3));
    bite_im::GetUserInfoRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    response.setUserInfo(user_info);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // ProfileResponse：生成包含完整本人资料和二进制头像的成功响应

QByteArray ProfileResponseWithoutUserInfo() {
    bite_im::GetUserInfoRsp response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(true);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // ProfileResponseWithoutUserInfo：生成业务成功但缺少资料消息的畸形响应

template <typename Response>
QByteArray ProfileMutationResponse(bool success = true,
                                   const QString& message = {}) {
    Response response;
    response.setRequestId(QStringLiteral("auth-request"));
    response.setSuccess(success);
    response.setErrmsg(message);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // ProfileMutationResponse：生成四类资料修改共用的成功或业务失败响应

im::qt::ProtobufHttpClient MakeClient(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("auth-request"); });
} // MakeClient：创建使用固定请求 ID 和 fake transport 的协议客户端

class UserApiTest final : public QObject {
    Q_OBJECT

private slots:
    void loginMapsRouteFieldsAndSession();
    void registerMapsRouteAndKeepsLegacyFieldsEmpty();
    void registerForwardsBusinessFailure();
    void phoneCodeMapsRoutePhoneAndCredentialId();
    void phoneLoginMapsCredentialAndSession();
    void phoneRegisterMapsCredentialWithoutSession();
    void profileMapsProtectedRouteSessionAndFields();
    void profileRejectsSuccessfulResponseWithoutUserInfo();
    void profilePhoneCodeReusesPublicRoute();
    void profileMutationsMapProtectedRoutesWithoutUserId();
};

void UserApiTest::loginMapsRouteFieldsAndSession() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, LoginResponse(QStringLiteral("session-42")), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::AuthResult received;

    api.login(QStringLiteral("alice_01"), QStringLiteral("abc123"),
              [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.sessionId, QStringLiteral("session-42"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/username_login"));
    bite_im::UserLoginReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.nickname(), QStringLiteral("alice_01"));
    QCOMPARE(request.password(), QStringLiteral("abc123"));
    QVERIFY(request.verifyCodeId().isEmpty());
    QVERIFY(request.verifyCode().isEmpty());
} // loginMapsRouteFieldsAndSession：验证登录路由、请求字段和 Session 映射

void UserApiTest::registerMapsRouteAndKeepsLegacyFieldsEmpty() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, RegisterResponse(true), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::AuthResult received;

    api.registerUser(QStringLiteral("new-user"), QStringLiteral("pass123"),
                     [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QVERIFY(received.sessionId.isEmpty());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/username_register"));
    bite_im::UserRegisterReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.nickname(), QStringLiteral("new-user"));
    QCOMPARE(request.password(), QStringLiteral("pass123"));
    QVERIFY(request.verifyCodeId().isEmpty());
    QVERIFY(request.verifyCode().isEmpty());
} // registerMapsRouteAndKeepsLegacyFieldsEmpty：验证注册字段且遗留验证码保持为空

void UserApiTest::registerForwardsBusinessFailure() {
    FakeHttpTransport transport;
    transport.setNextResult(
        {{}, RegisterResponse(false, QStringLiteral("用户名已存在")), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::AuthResult received;

    api.registerUser(QStringLiteral("alice"), QStringLiteral("abc123"),
                     [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::Business);
    QCOMPARE(received.error.message, QStringLiteral("用户名已存在"));
    QCOMPARE(transport.postCount(), 1);
} // registerForwardsBusinessFailure：验证服务器注册错误原样交给认证控制器

void UserApiTest::phoneCodeMapsRoutePhoneAndCredentialId() {
    FakeHttpTransport transport;
    transport.setNextResult(
        {{}, PhoneCodeResponse(QStringLiteral("code-id-42")), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::PhoneCodeResult received;

    api.requestPhoneCode(QStringLiteral("13800138000"),
                         [&received](auto result) {
                             received = std::move(result);
                         });

    QVERIFY(received.isOk());
    QCOMPARE(received.verifyCodeId, QStringLiteral("code-id-42"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/get_phone_verify_code"));
    bite_im::PhoneVerifyCodeReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.phoneNumber(), QStringLiteral("13800138000"));
} // phoneCodeMapsRoutePhoneAndCredentialId：验证验证码路由、手机号和凭证 ID 映射

void UserApiTest::phoneLoginMapsCredentialAndSession() {
    FakeHttpTransport transport;
    transport.setNextResult(
        {{}, PhoneLoginResponse(QStringLiteral("phone-session")), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::AuthResult received;

    api.phoneLogin(QStringLiteral("13800138000"),
                   QStringLiteral("code-id-42"), QStringLiteral("4827"),
                   [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.sessionId, QStringLiteral("phone-session"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/phone_login"));
    bite_im::PhoneLoginReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.phoneNumber(), QStringLiteral("13800138000"));
    QCOMPARE(request.verifyCodeId(), QStringLiteral("code-id-42"));
    QCOMPARE(request.verifyCode(), QStringLiteral("4827"));
} // phoneLoginMapsCredentialAndSession：验证手机号登录凭证字段与统一 Session 映射

void UserApiTest::phoneRegisterMapsCredentialWithoutSession() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, PhoneRegisterResponse(), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::AuthResult received;

    api.phoneRegister(QStringLiteral("13900139000"),
                      QStringLiteral("register-id"), QStringLiteral("1936"),
                      [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QVERIFY(received.sessionId.isEmpty());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/phone_register"));
    bite_im::PhoneRegisterReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.phoneNumber(), QStringLiteral("13900139000"));
    QCOMPARE(request.verifyCodeId(), QStringLiteral("register-id"));
    QCOMPARE(request.verifyCode(), QStringLiteral("1936"));
} // phoneRegisterMapsCredentialWithoutSession：验证手机号注册字段且成功不产生 Session

void UserApiTest::profileMapsProtectedRouteSessionAndFields() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, ProfileResponse(), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::ProfileResult received;

    api.fetchCurrentProfile(QStringLiteral("session-42"),
                            [&received](auto result) {
                                received = std::move(result);
                            });

    QVERIFY(received.isOk());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/get_user_info"));
    bite_im::GetUserInfoReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.sessionId(), QStringLiteral("session-42"));
    QVERIFY(!request.hasUserId());
    QCOMPARE(received.profile.userId, QStringLiteral("user-42"));
    QCOMPARE(received.profile.nickname, QStringLiteral("alice_42"));
    QCOMPARE(received.profile.description, QStringLiteral("保持好奇"));
    QCOMPARE(received.profile.phone, QStringLiteral("13800138000"));
    QCOMPARE(received.profile.avatar, QByteArray("P\0G", 3));
} // profileMapsProtectedRouteSessionAndFields：验证本人资料只发 Session 并完整映射响应字段

void UserApiTest::profileRejectsSuccessfulResponseWithoutUserInfo() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, ProfileResponseWithoutUserInfo(), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::ProfileResult received;

    api.fetchCurrentProfile(QStringLiteral("session-42"),
                            [&received](auto result) {
                                received = std::move(result);
                            });

    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);
    QCOMPARE(received.error.message,
             QStringLiteral("个人资料响应缺少 user_info"));
} // profileRejectsSuccessfulResponseWithoutUserInfo：验证缺少嵌套资料的成功响应不会触发未定义访问

void UserApiTest::profilePhoneCodeReusesPublicRoute() {
    FakeHttpTransport transport;
    transport.setNextResult(
        {{}, PhoneCodeResponse(QStringLiteral("profile-code-id")), 200});
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::PhoneCodeResult received;

    api.requestProfilePhoneCode(
        QStringLiteral("13900139000"),
        [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.verifyCodeId, QStringLiteral("profile-code-id"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/get_phone_verify_code"));
} // profilePhoneCodeReusesPublicRoute：验证资料页验证码复用公开签发接口

void UserApiTest::profileMutationsMapProtectedRoutesWithoutUserId() {
    FakeHttpTransport transport;
    auto client = MakeClient(&transport);
    im::qt::UserApi api(&client);
    im::qt::ProfileMutationResult received;
    QProtobufSerializer serializer;

    transport.setNextResult({{}, ProfileMutationResponse<
        bite_im::SetUserNicknameRsp>(), 200});
    api.setNickname(QStringLiteral("session-42"), QStringLiteral("alice_new"),
                    [&received](auto result) { received = std::move(result); });
    QVERIFY(received.isOk());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/set_nickname"));
    bite_im::SetUserNicknameReq nickname;
    QVERIFY(nickname.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(nickname.sessionId(), QStringLiteral("session-42"));
    QCOMPARE(nickname.nickname(), QStringLiteral("alice_new"));
    QVERIFY(!nickname.hasUserId());

    transport.setNextResult({{}, ProfileMutationResponse<
        bite_im::SetUserDescriptionRsp>(), 200});
    api.setDescription(QStringLiteral("session-42"), QString{},
                       [&received](auto result) { received = std::move(result); });
    bite_im::SetUserDescriptionReq description;
    QVERIFY(description.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/set_description"));
    QCOMPARE(description.sessionId(), QStringLiteral("session-42"));
    QCOMPARE(description.description(), QString{});
    QVERIFY(!description.hasUserId());

    const QByteArray avatar("I\0M", 3);
    transport.setNextResult({{}, ProfileMutationResponse<
        bite_im::SetUserAvatarRsp>(), 200});
    api.setAvatar(QStringLiteral("session-42"), avatar,
                  [&received](auto result) { received = std::move(result); });
    bite_im::SetUserAvatarReq avatarRequest;
    QVERIFY(avatarRequest.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/set_avatar"));
    QCOMPARE(avatarRequest.sessionId(), QStringLiteral("session-42"));
    QCOMPARE(avatarRequest.avatar(), avatar);
    QVERIFY(!avatarRequest.hasUserId());

    transport.setNextResult({{}, ProfileMutationResponse<
        bite_im::SetUserPhoneNumberRsp>(false, QStringLiteral("手机号已被使用")),
        200});
    api.setPhone(QStringLiteral("session-42"), QStringLiteral("13900139000"),
                 QStringLiteral("phone-code-id"), QStringLiteral("4827"),
                 [&received](auto result) { received = std::move(result); });
    bite_im::SetUserPhoneNumberReq phone;
    QVERIFY(phone.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/set_phone"));
    QCOMPARE(phone.sessionId(), QStringLiteral("session-42"));
    QCOMPARE(phone.phoneNumber(), QStringLiteral("13900139000"));
    QCOMPARE(phone.phoneVerifyCodeId(), QStringLiteral("phone-code-id"));
    QCOMPARE(phone.phoneVerifyCode(), QStringLiteral("4827"));
    QVERIFY(!phone.hasUserId());
    QCOMPARE(received.error.code, im::qt::ClientErrorCode::Business);
    QCOMPARE(received.error.message, QStringLiteral("手机号已被使用"));
} // profileMutationsMapProtectedRoutesWithoutUserId：验证四条修改只发送 Session 与业务字段并转发失败

} // namespace

QTEST_APPLESS_MAIN(UserApiTest)

#include "user_api_test.moc"
