#include "im/qt/app_config.h"
#include "im/qt/app_window.h"
#include "im/qt/attachment_controller.h"
#include "im/qt/auth_controller.h"
#include "im/qt/friend_api.h"
#include "im/qt/friend_controller.h"
#include "im/qt/friend_notification_router.h"
#include "im/qt/file_api.h"
#include "im/qt/message_api.h"
#include "im/qt/message_controller.h"
#include "im/qt/message_history_controller.h"
#include "im/qt/message_notification_router.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/profile_controller.h"
#include "im/qt/privacy_logger.h"
#include "im/qt/qt_http_transport.h"
#include "im/qt/qt_audio_device_service.h"
#include "im/qt/qt_websocket_transport.h"
#include "im/qt/realtime_controller.h"
#include "im/qt/session_api.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_notification_router.h"
#include "im/qt/speech_api.h"
#include "im/qt/user_api.h"
#include "im/qt/voice_controller.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdlib>

namespace {

void ApplyClientStyle(QApplication& application) {
    QFile style_file(QStringLiteral(":/styles/app.qss"));
    if (style_file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        application.setStyleSheet(QString::fromUtf8(style_file.readAll()));
    }
} // ApplyClientStyle：从 Qt 资源系统读取并应用客户端基础样式

int RunSelfCheck() {
    const QString data_directory = QStandardPaths::writableLocation(
        QStandardPaths::AppLocalDataLocation);
    if (data_directory.isEmpty() || !QDir().mkpath(data_directory)) {
        QTextStream(stderr) << QStringLiteral("[self-check failed] 本地数据目录不可用")
                            << Qt::endl;
        return EXIT_FAILURE;
    }
    QTextStream(stdout)
        << QStringLiteral("[self-check passed] version=")
        << QCoreApplication::applicationVersion()
        << QStringLiteral(" qt=") << QString::fromLatin1(qVersion())
        << Qt::endl;
    return EXIT_SUCCESS;
} // RunSelfCheck：离线验证 Qt 运行时和非敏感本地数据目录后立即退出

} // namespace

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("FLAME-1207"));
    QApplication::setOrganizationDomain(QStringLiteral("gitee.com/FLAME-1207"));
    QApplication::setApplicationName(QStringLiteral("im_qt_client"));
    QApplication::setApplicationVersion(QStringLiteral("0.15"));

    if (QApplication::arguments().contains(QStringLiteral("--self-check"))) {
        return RunSelfCheck();
    }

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
    im::qt::PrivacyLogger privacyLogger;
    (void)privacyLogger.write(im::qt::ClientLogEvent::Started);
    im::qt::QtHttpTransport transport;
    im::qt::ProtobufHttpClient httpClient(config->httpBaseUrl(), &transport);
    im::qt::UserApi userApi(&httpClient);
    im::qt::FriendApi friendApi(&httpClient);
    im::qt::SessionApi sessionApi(&httpClient);
    im::qt::MessageApi messageApi(&httpClient);
    im::qt::FileApi fileApi(&httpClient);
    im::qt::SpeechApi speechApi(&httpClient);
    im::qt::AuthController authController(&userApi);
    im::qt::ProfileController profileController(&userApi);
    im::qt::FriendController friendController(&friendApi);
    im::qt::FriendNotificationRouter friendNotificationRouter(
        &friendController);
    im::qt::SessionController sessionController(&sessionApi);
    im::qt::SessionNotificationRouter sessionNotificationRouter(
        &sessionController);
    im::qt::MessageController messageController(
        &messageApi, &sessionController);
    im::qt::MessageHistoryController messageHistoryController(&messageApi);
    im::qt::AttachmentController attachmentController(&fileApi);
    im::qt::QtAudioDeviceService audioDeviceService;
    im::qt::VoiceController voiceController(&audioDeviceService, &speechApi);
    im::qt::MessageNotificationRouter messageNotificationRouter(
        &messageController);
    im::qt::QtWebSocketTransport websocketTransport;
    im::qt::RealtimeController realtimeController(&websocketTransport);
    im::qt::AppWindow window(
        *config, &authController, &realtimeController, &profileController,
        &friendController, &friendNotificationRouter, &sessionController,
        &sessionNotificationRouter, &messageController,
        &messageNotificationRouter, &messageHistoryController,
        &attachmentController, &voiceController, &transport, &privacyLogger);
    window.show();
    return application.exec();
} // main：组装认证、资料、会话、消息、附件、语音与实时通知对象并进入事件循环
