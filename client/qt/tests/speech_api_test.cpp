#include "im/qt/attachment_policy.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/speech_api.h"
#include "im/qt/voice_policy.h"

#include "speech_recognition.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setResult(im::qt::HttpResult result) {
        _result = std::move(result);
    } // setResult：设置语音识别 API 下一次收到的可控响应

    void post(im::qt::HttpRequest request,
              im::qt::HttpCallback callback) override {
        _request = std::move(request);
        ++_post_count;
        callback(std::move(_result));
    } // post：记录识别请求并同步交付预设 HTTP 结果

    im::qt::HttpRequest _request;
    im::qt::HttpResult _result;
    int _post_count = 0;
};

QByteArray Response(bool success, bool includeResult,
                    QString requestId = QStringLiteral("speech-request")) {
    bite_im::SpeechRecognitionRsp response;
    response.setRequestId(std::move(requestId));
    response.setSuccess(success);
    if (success && includeResult) {
        response.setRecognitionResult(QStringLiteral("语音识别模拟结果"));
    } else if (!success) {
        response.setErrmsg(QStringLiteral("识别服务失败"));
    }
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // Response：构造成功、业务失败或缺结果的固定关联响应

im::qt::ProtobufHttpClient Client(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("speech-request"); });
} // Client：创建请求 ID 固定的语音识别协议客户端

class SpeechApiTest final : public QObject {
    Q_OBJECT

private slots:
    void postsTrustedSessionAndPcmWithAttachmentTimeout();
    void rejectsBusinessFailureAndMissingResult();
    void rejectsInvalidPcmWithoutNetwork();
};

void SpeechApiTest::postsTrustedSessionAndPcmWithAttachmentTimeout() {
    FakeHttpTransport transport;
    transport.setResult({{}, Response(true, true), 200});
    auto client = Client(&transport);
    im::qt::SpeechApi api(&client);
    im::qt::SpeechRecognitionResult received;
    const QByteArray pcm(im::qt::kMinimumVoiceBytes, '\0');

    api.recognize(QStringLiteral("sid"), pcm,
                  [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.text, QStringLiteral("语音识别模拟结果"));
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/speech/recognition"));
    QCOMPARE(transport._request.timeout,
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 im::qt::kAttachmentRequestTimeout));
    bite_im::SpeechRecognitionReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.sessionId(), QStringLiteral("sid"));
    QCOMPARE(request.speechContent(), pcm);
    QVERIFY(!request.hasUserId());
} // postsTrustedSessionAndPcmWithAttachmentTimeout：验证可信 Session、PCM 正文与 30 秒总期限

void SpeechApiTest::rejectsBusinessFailureAndMissingResult() {
    FakeHttpTransport transport;
    auto client = Client(&transport);
    im::qt::SpeechApi api(&client);
    im::qt::SpeechRecognitionResult received;
    const QByteArray pcm(im::qt::kMinimumVoiceBytes, '\0');

    transport.setResult({{}, Response(false, false), 200});
    api.recognize(QStringLiteral("sid"), pcm,
                  [&received](auto result) { received = std::move(result); });
    QCOMPARE(received.error.code, im::qt::ClientErrorCode::Business);
    QCOMPARE(received.error.message, QStringLiteral("识别服务失败"));

    transport.setResult({{}, Response(true, false), 200});
    api.recognize(QStringLiteral("sid"), pcm,
                  [&received](auto result) { received = std::move(result); });
    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);
} // rejectsBusinessFailureAndMissingResult：验证业务错误与成功缺结果都不会伪造转写

void SpeechApiTest::rejectsInvalidPcmWithoutNetwork() {
    FakeHttpTransport transport;
    auto client = Client(&transport);
    im::qt::SpeechApi api(&client);
    im::qt::SpeechRecognitionResult received;
    api.recognize(QStringLiteral("sid"), QByteArrayLiteral("short"),
                  [&received](auto result) { received = std::move(result); });
    QCOMPARE(received.error.code, im::qt::ClientErrorCode::InvalidRequest);
    QCOMPARE(transport._post_count, 0);
} // rejectsInvalidPcmWithoutNetwork：验证过短正文在本地失败且不触发 HTTP

} // namespace

QTEST_APPLESS_MAIN(SpeechApiTest)

#include "speech_api_test.moc"
