#include "im/qt/attachment_policy.h"
#include "im/qt/file_api.h"
#include "im/qt/protobuf_http_client.h"

#include "file.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setResult(im::qt::HttpResult result) {
        _result = std::move(result);
    } // setResult：设置文件 API 下一次收到的可控 HTTP 响应

    void post(im::qt::HttpRequest request,
              im::qt::HttpCallback callback) override {
        _request = std::move(request);
        ++_post_count;
        callback(std::move(_result));
    } // post：记录单文件请求并同步交付预设响应

    im::qt::HttpRequest _request;
    im::qt::HttpResult _result;
    int _post_count = 0;
};

QByteArray FileResponse(QString fileId, QByteArray content,
                        bool includeData = true) {
    bite_im::GetSingleFileRsp response;
    response.setRequestId(QStringLiteral("file-request"));
    response.setSuccess(true);
    if (includeData) {
        bite_im::FileDownloadData data;
        data.setFileId(std::move(fileId));
        data.setFileContent(std::move(content));
        response.setFileData(std::move(data));
    }
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // FileResponse：构造包含或缺少文件正文的固定关联响应

im::qt::ProtobufHttpClient Client(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("file-request"); });
} // Client：创建默认超时较短且请求 ID 固定的文件协议客户端

class FileApiTest final : public QObject {
    Q_OBJECT

private slots:
    void downloadsZeroByteFileWithAttachmentTimeout();
    void rejectsMissingBodyAndMismatchedId();
    void rejectsInvalidArgumentsWithoutNetwork();
};

void FileApiTest::downloadsZeroByteFileWithAttachmentTimeout() {
    FakeHttpTransport transport;
    transport.setResult({{}, FileResponse(QStringLiteral("file-1"), {}), 200});
    auto client = Client(&transport);
    im::qt::FileApi api(&client);
    im::qt::FileDownloadResult received;

    api.fetchSingle(QStringLiteral("sid"), QStringLiteral("file-1"),
                    [&received](auto result) {
                        received = std::move(result);
                    });

    QVERIFY(received.isOk());
    QCOMPARE(received.fileId, QStringLiteral("file-1"));
    QVERIFY(received.content.isEmpty());
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/file/get_single_file"));
    QCOMPARE(transport._request.timeout,
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 im::qt::kAttachmentRequestTimeout));
    bite_im::GetSingleFileReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.sessionId(), QStringLiteral("sid"));
    QCOMPARE(request.fileId(), QStringLiteral("file-1"));
    QVERIFY(!request.hasUserId());
} // downloadsZeroByteFileWithAttachmentTimeout：验证零字节正文、可信 Session 路由和 30 秒总期限

void FileApiTest::rejectsMissingBodyAndMismatchedId() {
    FakeHttpTransport transport;
    auto client = Client(&transport);
    im::qt::FileApi api(&client);
    im::qt::FileDownloadResult received;

    transport.setResult({{}, FileResponse({}, {}, false), 200});
    api.fetchSingle(QStringLiteral("sid"), QStringLiteral("file-1"),
                    [&received](auto result) {
                        received = std::move(result);
                    });
    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);

    transport.setResult(
        {{}, FileResponse(QStringLiteral("other"), QByteArrayLiteral("x")),
         200});
    api.fetchSingle(QStringLiteral("sid"), QStringLiteral("file-1"),
                    [&received](auto result) {
                        received = std::move(result);
                    });
    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);
} // rejectsMissingBodyAndMismatchedId：验证成功响应缺正文或回显错文件 ID 时安全失败

void FileApiTest::rejectsInvalidArgumentsWithoutNetwork() {
    FakeHttpTransport transport;
    auto client = Client(&transport);
    im::qt::FileApi api(&client);
    im::qt::FileDownloadResult received;

    api.fetchSingle({}, QStringLiteral("file-1"),
                    [&received](auto result) {
                        received = std::move(result);
                    });

    QCOMPARE(received.error.code, im::qt::ClientErrorCode::InvalidRequest);
    QCOMPARE(transport._post_count, 0);
} // rejectsInvalidArgumentsWithoutNetwork：验证空 Session 在本地失败且不会发出请求

} // namespace

QTEST_APPLESS_MAIN(FileApiTest)

#include "file_api_test.moc"
