#include "im/qt/qt_http_transport.h"

#include <QEventLoop>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>

#include <optional>
#include <utility>

namespace {

class LocalHttpServer final : public QObject {
public:
    explicit LocalHttpServer(QByteArray response, bool shouldRespond = true)
        : _response(std::move(response)),
          _shouldRespond(shouldRespond) {
        connect(&_server, &QTcpServer::newConnection, this,
                [this]() {
                    QTcpSocket* socket = _server.nextPendingConnection();
                    connect(socket, &QTcpSocket::readyRead, this,
                            [this, socket]() {
                                _request += socket->readAll();
                                if (!hasCompleteRequest()) {
                                    return;
                                }
                                if (_shouldRespond) {
                                    socket->write(_response);
                                    socket->disconnectFromHost();
                                }
                            });
                });
    } // LocalHttpServer：创建能够记录请求并按需返回固定响应的本地假 HTTP 服务

    bool listen() {
        return _server.listen(QHostAddress::LocalHost, 0);
    } // listen：在本机随机空闲端口启动假 HTTP 服务

    [[nodiscard]] QUrl url() const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/test")
                        .arg(_server.serverPort()));
    } // url：返回当前假 HTTP 服务的请求地址

    [[nodiscard]] const QByteArray& request() const {
        return _request;
    } // request：返回测试期间收到的完整 HTTP 请求字节

private:
    [[nodiscard]] bool hasCompleteRequest() const {
        const qsizetype headerEnd = _request.indexOf("\r\n\r\n");
        if (headerEnd < 0) {
            return false;
        }

        const QByteArray lowerHeaders = _request.left(headerEnd).toLower();
        const qsizetype lengthStart = lowerHeaders.indexOf("content-length:");
        if (lengthStart < 0) {
            return true;
        }
        const qsizetype valueStart = lengthStart + QByteArray("content-length:").size();
        const qsizetype lineEnd = lowerHeaders.indexOf("\r\n", valueStart);
        const QByteArray lengthText = lowerHeaders.mid(
            valueStart, lineEnd < 0 ? -1 : lineEnd - valueStart).trimmed();
        bool ok = false;
        const int contentLength = lengthText.toInt(&ok);
        return ok && _request.size() >= headerEnd + 4 + contentLength;
    } // hasCompleteRequest：依据请求头和 Content-Length 判断正文是否已接收完整

    QTcpServer _server;
    QByteArray _response;
    bool _shouldRespond;
    QByteArray _request;
};

QByteArray makeHttpResponse(int status, QByteArray body) {
    const QByteArray reason = status == 200 ? QByteArray("OK") : QByteArray("Unavailable");
    return QByteArray("HTTP/1.1 ") + QByteArray::number(status) + ' ' + reason
        + "\r\nContent-Type: application/x-protobuf\r\nContent-Length: "
        + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
} // makeHttpResponse：构造包含状态码和固定长度正文的最小 HTTP 响应

im::qt::HttpResult waitForResult(im::qt::QtHttpTransport& transport,
                                 im::qt::HttpRequest request,
                                 int* callbackCount = nullptr) {
    QEventLoop loop;
    std::optional<im::qt::HttpResult> received;
    transport.post(std::move(request),
                   [&loop, &received, callbackCount](im::qt::HttpResult result) {
                       if (callbackCount != nullptr) {
                           ++(*callbackCount);
                       }
                       received = std::move(result);
                       loop.quit();
                   });
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    return received.value_or(im::qt::HttpResult{
        {im::qt::ClientErrorCode::Timeout, QStringLiteral("测试等待超时"), 0, {}},
        {}, 0});
} // waitForResult：运行事件循环并等待一次异步 HTTP 测试结果

class HttpTransportTest final : public QObject {
    Q_OBJECT

private slots:
    void postSendsProtobufContentTypeAndBody();
    void nonSuccessStatusIsHttpError();
    void totalTimeoutCompletesOnlyOnce();
    void refusedConnectionIsNetworkError();
    void cancelAllAbortsEveryActiveRequestOnce();
};

void HttpTransportTest::postSendsProtobufContentTypeAndBody() {
    LocalHttpServer server(makeHttpResponse(200, QByteArray("response")));
    QVERIFY(server.listen());

    im::qt::QtHttpTransport transport;
    im::qt::HttpRequest request{server.url(), QByteArray("protobuf-body"),
                                std::chrono::milliseconds{500}};
    const im::qt::HttpResult result = waitForResult(transport, std::move(request));

    QVERIFY(result.isOk());
    QCOMPARE(result.httpStatus, 200);
    QCOMPARE(result.body, QByteArray("response"));
    QVERIFY(server.request().startsWith("POST /test HTTP/1.1\r\n"));
    QVERIFY(server.request().toLower().contains(
        "content-type: application/x-protobuf"));
    QVERIFY(server.request().endsWith("protobuf-body"));
} // postSendsProtobufContentTypeAndBody：验证真实 Qt POST 的路径、媒体类型、正文和成功响应

void HttpTransportTest::nonSuccessStatusIsHttpError() {
    LocalHttpServer server(makeHttpResponse(503, QByteArray("proxy failure")));
    QVERIFY(server.listen());

    im::qt::QtHttpTransport transport;
    const im::qt::HttpResult result = waitForResult(
        transport, {server.url(), QByteArray("request"),
                    std::chrono::milliseconds{500}});

    QCOMPARE(result.error.code, im::qt::ClientErrorCode::HttpStatus);
    QCOMPARE(result.httpStatus, 503);
    QVERIFY(result.body.isEmpty());
} // nonSuccessStatusIsHttpError：验证非 2xx 响应不会进入 Protobuf 业务解析

void HttpTransportTest::totalTimeoutCompletesOnlyOnce() {
    LocalHttpServer server(QByteArray{}, false);
    QVERIFY(server.listen());

    im::qt::QtHttpTransport transport;
    int callbackCount = 0;
    const im::qt::HttpResult result = waitForResult(
        transport, {server.url(), QByteArray("request"),
                    std::chrono::milliseconds{40}}, &callbackCount);
    QTest::qWait(100);

    QCOMPARE(result.error.code, im::qt::ClientErrorCode::Timeout);
    QCOMPARE(callbackCount, 1);
} // totalTimeoutCompletesOnlyOnce：验证总期限 abort 后的 finished 信号不会造成第二次回调

void HttpTransportTest::refusedConnectionIsNetworkError() {
    QTcpServer rejectingServer;
    connect(&rejectingServer, &QTcpServer::newConnection, &rejectingServer,
            [&rejectingServer]() {
                QTcpSocket* socket = rejectingServer.nextPendingConnection();
                socket->abort();
                socket->deleteLater();
            });
    QVERIFY(rejectingServer.listen(QHostAddress::LocalHost, 0));

    im::qt::QtHttpTransport transport;
    const im::qt::HttpResult result = waitForResult(
        transport,
        {QUrl(QStringLiteral("http://127.0.0.1:%1/refused")
                  .arg(rejectingServer.serverPort())),
         QByteArray("request"), std::chrono::milliseconds{500}});

    QCOMPARE(result.error.code, im::qt::ClientErrorCode::Network);
    QCOMPARE(result.httpStatus, 0);
} // refusedConnectionIsNetworkError：以服务端主动拒绝连接验证纯网络错误不会被归类为超时或业务错误

void HttpTransportTest::cancelAllAbortsEveryActiveRequestOnce() {
    LocalHttpServer server(QByteArray{}, false);
    QVERIFY(server.listen());

    im::qt::QtHttpTransport transport;
    int callback_count = 0;
    im::qt::ClientErrorCode error = im::qt::ClientErrorCode::None;
    for (int index = 0; index < 2; ++index) {
        transport.post(
            {server.url(), QByteArray("request"),
             std::chrono::milliseconds{1000}},
            [&callback_count, &error](im::qt::HttpResult result) {
                ++callback_count;
                error = result.error.code;
            });
    }
    QTRY_COMPARE_WITH_TIMEOUT(transport.activeRequestCount(), 2, 500);

    transport.cancelAll();
    QTRY_COMPARE_WITH_TIMEOUT(callback_count, 2, 500);
    QCOMPARE(transport.activeRequestCount(), 0);
    QCOMPARE(error, im::qt::ClientErrorCode::Network);
    QTest::qWait(50);
    QCOMPARE(callback_count, 2);
} // cancelAllAbortsEveryActiveRequestOnce：验证批量取消物理终止全部请求且每项只回调一次

} // namespace

QTEST_GUILESS_MAIN(HttpTransportTest)

#include "http_transport_test.moc"
