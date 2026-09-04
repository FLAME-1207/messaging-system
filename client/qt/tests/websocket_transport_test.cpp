#include "im/qt/qt_websocket_transport.h"

#include <QHostAddress>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>

namespace {

class WebSocketTransportTest final : public QObject {
    Q_OBJECT

private slots:
    void exchangesBinaryMessagesWithLocalServer();

signals:
    void connectedObserved();
    void binaryObserved(const QByteArray& message);
    void errorObserved(const QString& message);
    void disconnectedObserved();
};

void WebSocketTransportTest::exchangesBinaryMessagesWithLocalServer() {
    QWebSocketServer server(
        QStringLiteral("transport-test"),
        QWebSocketServer::NonSecureMode);
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));

    QWebSocket* accepted_socket = nullptr;
    connect(&server, &QWebSocketServer::newConnection, this, [&]() {
        accepted_socket = server.nextPendingConnection();
        connect(accepted_socket, &QWebSocket::binaryMessageReceived,
                accepted_socket, [accepted_socket](const QByteArray& message) {
                    accepted_socket->sendBinaryMessage(
                        QByteArrayLiteral("response:") + message);
                });
    });

    im::qt::QtWebSocketTransport transport;
    QSignalSpy connected(this, &WebSocketTransportTest::connectedObserved);
    QSignalSpy binary(this, &WebSocketTransportTest::binaryObserved);
    QSignalSpy errors(this, &WebSocketTransportTest::errorObserved);
    QSignalSpy disconnected(
        this, &WebSocketTransportTest::disconnectedObserved);
    im::qt::WebSocketCallbacks callbacks;
    callbacks.connected = [this, &transport]() {
        emit connectedObserved();
        QVERIFY(transport.sendBinaryMessage(QByteArrayLiteral("auth-frame")));
    };
    callbacks.binaryMessageReceived = [this](QByteArray message) {
        emit binaryObserved(message);
    };
    callbacks.errorOccurred = [this](QString message) {
        emit errorObserved(message);
    };
    callbacks.disconnected = [this]() {
        emit disconnectedObserved();
    };

    const QUrl url(QStringLiteral("ws://127.0.0.1:%1/ws")
                       .arg(server.serverPort()));
    transport.open(url, std::move(callbacks));
    QTRY_COMPARE_WITH_TIMEOUT(connected.count(), 1, 1000);
    QTRY_COMPARE_WITH_TIMEOUT(binary.count(), 1, 1000);
    QVERIFY(accepted_socket != nullptr);
    QCOMPARE(accepted_socket->requestUrl().path(), QStringLiteral("/ws"));
    QCOMPARE(binary.takeFirst().at(0).toByteArray(),
             QByteArrayLiteral("response:auth-frame"));
    QCOMPARE(errors.count(), 0);

    transport.close();
    QTRY_COMPARE_WITH_TIMEOUT(disconnected.count(), 1, 1000);
} // exchangesBinaryMessagesWithLocalServer：验证真实本地握手、路径和双向二进制消息往返

} // namespace

QTEST_MAIN(WebSocketTransportTest)

#include "websocket_transport_test.moc"
