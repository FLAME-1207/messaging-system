#include "im/qt/app_config.h"

#include <QTest>

class AppConfigTest final : public QObject {
    Q_OBJECT

private slots:
    void defaultsMatchGateway();
    void acceptsInjectedAddresses();
    void rejectsInvalidHttpAddress();
    void rejectsInvalidWebsocketPath();
    void rejectsUnknownOption();
};

void AppConfigTest::defaultsMatchGateway() {
    const auto config = im::qt::AppConfig::defaults();
    QCOMPARE(config.httpBaseUrl(), QUrl(QStringLiteral("http://127.0.0.1:9000")));
    QCOMPARE(
        config.websocketUrl(),
        QUrl(QStringLiteral("ws://127.0.0.1:9001/ws")));
} // defaultsMatchGateway：验证客户端默认地址与网关正式监听端口一致

void AppConfigTest::acceptsInjectedAddresses() {
    QString error_message;
    const auto config = im::qt::AppConfig::fromArguments(
        QStringList{
            QStringLiteral("im_qt_client"),
            QStringLiteral("--http-url"),
            QStringLiteral("https://chat.example.com"),
            QStringLiteral("--websocket-url"),
            QStringLiteral("wss://chat.example.com/ws"),
        },
        &error_message);

    QVERIFY2(config.has_value(), qPrintable(error_message));
    QCOMPARE(
        config->httpBaseUrl(),
        QUrl(QStringLiteral("https://chat.example.com")));
    QCOMPARE(
        config->websocketUrl(),
        QUrl(QStringLiteral("wss://chat.example.com/ws")));
} // acceptsInjectedAddresses：验证部署环境能够通过命令行替换两类网关地址

void AppConfigTest::rejectsInvalidHttpAddress() {
    QString error_message;
    const auto config = im::qt::AppConfig::fromUrls(
        QStringLiteral("ws://127.0.0.1:9000"),
        QStringLiteral("ws://127.0.0.1:9001/ws"),
        &error_message);

    QVERIFY(!config.has_value());
    QVERIFY(error_message.contains(QStringLiteral("http"), Qt::CaseInsensitive));
} // rejectsInvalidHttpAddress：验证 HTTP 配置拒绝错误的传输协议

void AppConfigTest::rejectsInvalidWebsocketPath() {
    QString error_message;
    const auto config = im::qt::AppConfig::fromUrls(
        QStringLiteral("http://127.0.0.1:9000"),
        QStringLiteral("ws://127.0.0.1:9001/notify"),
        &error_message);

    QVERIFY(!config.has_value());
    QVERIFY(error_message.contains(QStringLiteral("/ws")));
} // rejectsInvalidWebsocketPath：验证长连接配置必须使用服务器注册的固定路径

void AppConfigTest::rejectsUnknownOption() {
    QString error_message;
    const auto config = im::qt::AppConfig::fromArguments(
        QStringList{
            QStringLiteral("im_qt_client"),
            QStringLiteral("--unknown-option"),
        },
        &error_message);

    QVERIFY(!config.has_value());
    QVERIFY(!error_message.isEmpty());
} // rejectsUnknownOption：验证拼错的启动参数不会被静默忽略

QTEST_APPLESS_MAIN(AppConfigTest)

#include "app_config_test.moc"
