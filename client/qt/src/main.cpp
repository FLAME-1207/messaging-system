#include "im/qt/app_config.h"
#include "im/qt/app_window.h"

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
    QApplication::setApplicationVersion(QStringLiteral("0.1"));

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
    im::qt::AppWindow window(*config);
    window.show();
    return application.exec();
} // main：创建 QApplication、校验地址配置、显示主窗口并进入 Qt 事件循环
