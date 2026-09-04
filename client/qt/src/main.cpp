#include "im/qt/app_config.h"
#include "im/qt/app_window.h"
#include "im/qt/auth_controller.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/qt_http_transport.h"
#include "im/qt/qt_websocket_transport.h"
#include "im/qt/realtime_controller.h"
#include "im/qt/user_api.h"

#include <QApplication>
#include <QFile>
#include <QTextStream>

#include <cstdlib>

namespace {

void ApplyClientStyle(QApplication& application) {
    QFile style_file(QStringLiteral(":/styles/app.qss"));
    if (style_file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        application.setStyleSheet(QString::fromUtf8(style_file.readAll()));
    }
} // ApplyClientStyle：从 Qt 资源系统读取并应用客户端基础样式

} // namespace

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("im_qt_client"));
    QApplication::setApplicationVersion(QStringLiteral("0.4"));

    QString error_message;
    const auto config = im::qt::AppConfig::fromArguments(
        QApplication::arguments(),
        &error_message);
    if (!config.has_value()) {
        QTextStream(stderr) << QStringLiteral("客户端配置错误：")
                            << error_message << Qt::endl;
        return EXIT_FAILURE;
    }

    ApplyClientStyle(application);
    im::qt::QtHttpTransport transport;
    im::qt::ProtobufHttpClient httpClient(config->httpBaseUrl(), &transport);
    im::qt::UserApi userApi(&httpClient);
    im::qt::AuthController authController(&userApi);
    im::qt::QtWebSocketTransport websocketTransport;
    im::qt::RealtimeController realtimeController(&websocketTransport);
    im::qt::AppWindow window(*config, &authController, &realtimeController);
    window.show();
    return application.exec();
} // main：组装 HTTP 认证与 WebSocket 鉴权对象、显示主窗口并进入事件循环
