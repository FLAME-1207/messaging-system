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

} // namespace

QTEST_APPLESS_MAIN(UserApiTest)

#include "user_api_test.moc"
