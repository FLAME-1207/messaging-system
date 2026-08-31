#include "im/qt/protobuf_http_client.h"

#include "user.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setNextResult(im::qt::HttpResult result) {
        _nextResult = std::move(result);
    } // setNextResult：设置下一次 POST 要同步返回的可控传输结果

    void post(im::qt::HttpRequest request, im::qt::HttpCallback callback) override {
        _lastRequest = std::move(request);
        ++_postCount;
        callback(std::move(_nextResult));
    } // post：记录请求并把预设结果交给协议层以隔离真实网络

    [[nodiscard]] const im::qt::HttpRequest& lastRequest() const {
        return _lastRequest;
    } // lastRequest：返回最近一次被协议层发出的 HTTP 请求

    [[nodiscard]] int postCount() const {
        return _postCount;
    } // postCount：返回 fake transport 收到的请求次数

private:
    im::qt::HttpResult _nextResult;
    im::qt::HttpRequest _lastRequest;
    int _postCount = 0;
};

QByteArray serializeLoginResponse(const QString& requestId,
                                  bool success,
                                  const QString& errorMessage = {}) {
    bite_im::UserLoginRsp response;
    response.setRequestId(requestId);
    response.setSuccess(success);
    response.setErrmsg(errorMessage);
    if (success) {
        response.setLoginSessionId(QStringLiteral("session-id"));
    }
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // serializeLoginResponse：构造测试所需的用户名登录 Protobuf 响应正文

im::qt::ProtobufHttpClient makeClient(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{800},
        []() { return QStringLiteral("fixed-request-id"); });
} // makeClient：创建使用固定请求 ID 和 fake transport 的协议客户端

class ProtobufHttpClientTest final : public QObject {
    Q_OBJECT

private slots:
    void successfulResponsePassesAllChecks();
    void businessFailureKeepsServerMessage();
    void malformedProtobufIsRejected();
    void mismatchedRequestIdIsRejected();
    void transportErrorIsForwardedWithRequestId();
};

void ProtobufHttpClientTest::successfulResponsePassesAllChecks() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, serializeLoginResponse(
                                      QStringLiteral("fixed-request-id"), true),
                             200});
    im::qt::ProtobufHttpClient client = makeClient(&transport);
    bite_im::UserLoginReq request;
    request.setNickname(QStringLiteral("student"));
    request.setPassword(QStringLiteral("secret-not-logged"));

    im::qt::ApiResult<bite_im::UserLoginRsp> received;
    client.post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), request,
        [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.response.loginSessionId(), QStringLiteral("session-id"));
    QCOMPARE(transport.postCount(), 1);
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/user/username_login"));
    QCOMPARE(transport.lastRequest().timeout, std::chrono::milliseconds{800});

    bite_im::UserLoginReq decodedRequest;
    QProtobufSerializer serializer;
    QVERIFY(decodedRequest.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(decodedRequest.requestId(), QStringLiteral("fixed-request-id"));
    QCOMPARE(decodedRequest.nickname(), QStringLiteral("student"));
} // successfulResponsePassesAllChecks：验证请求 ID 注入、序列化、路由和成功响应完整链路

void ProtobufHttpClientTest::businessFailureKeepsServerMessage() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, serializeLoginResponse(
                                      QStringLiteral("fixed-request-id"), false,
                                      QStringLiteral("用户名或密码错误")),
                             200});
    im::qt::ProtobufHttpClient client = makeClient(&transport);
    im::qt::ApiResult<bite_im::UserLoginRsp> received;

    client.post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), {},
        [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::Business);
    QCOMPARE(received.error.message, QStringLiteral("用户名或密码错误"));
    QCOMPARE(received.error.httpStatus, 200);
} // businessFailureKeepsServerMessage：验证 HTTP 200 下的 success false 被保留为业务错误

void ProtobufHttpClientTest::malformedProtobufIsRejected() {
    FakeHttpTransport transport;
    transport.setNextResult({{}, QByteArray::fromHex("0aff"), 200});
    im::qt::ProtobufHttpClient client = makeClient(&transport);
    im::qt::ApiResult<bite_im::UserLoginRsp> received;

    client.post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), {},
        [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::MalformedProtobuf);
    QCOMPARE(received.error.requestId, QStringLiteral("fixed-request-id"));
} // malformedProtobufIsRejected：验证截断响应不会被默认字段伪装成业务失败

void ProtobufHttpClientTest::mismatchedRequestIdIsRejected() {
    FakeHttpTransport transport;
    transport.setNextResult(
        {{}, serializeLoginResponse(QStringLiteral("another-request"), true), 200});
    im::qt::ProtobufHttpClient client = makeClient(&transport);
    im::qt::ApiResult<bite_im::UserLoginRsp> received;

    client.post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), {},
        [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::RequestIdMismatch);
    QCOMPARE(received.error.requestId, QStringLiteral("fixed-request-id"));
} // mismatchedRequestIdIsRejected：验证其他请求的响应不能被当前调用误接收

void ProtobufHttpClientTest::transportErrorIsForwardedWithRequestId() {
    FakeHttpTransport transport;
    im::qt::ClientError error;
    error.code = im::qt::ClientErrorCode::Timeout;
    error.message = QStringLiteral("deadline");
    transport.setNextResult({error, {}, 0});
    im::qt::ProtobufHttpClient client = makeClient(&transport);
    im::qt::ApiResult<bite_im::UserLoginRsp> received;

    client.post<bite_im::UserLoginReq, bite_im::UserLoginRsp>(
        QStringLiteral("/service/user/username_login"), {},
        [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::Timeout);
    QCOMPARE(received.error.message, QStringLiteral("deadline"));
    QCOMPARE(received.error.requestId, QStringLiteral("fixed-request-id"));
} // transportErrorIsForwardedWithRequestId：验证底层错误类型不被协议层折叠并补充请求关联信息

} // namespace

QTEST_APPLESS_MAIN(ProtobufHttpClientTest)

#include "protobuf_http_client_test.moc"
