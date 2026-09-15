#include "im/qt/privacy_logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>

#include <utility>

namespace im::qt {

PrivacyLogger::PrivacyLogger(QString directory, qint64 maxBytes)
    : _directory(std::move(directory)),
      _max_bytes(qMax<qint64>(maxBytes, 128)) {
    if (_directory.isEmpty()) {
        _directory = QDir(QStandardPaths::writableLocation(
            QStandardPaths::AppLocalDataLocation)).filePath(
                QStringLiteral("logs"));
    }
    _log_file_path = QDir(_directory).filePath(QStringLiteral("client.log"));
} // PrivacyLogger：建立仅接受固定事件枚举的一兆字节有界日志目标

bool PrivacyLogger::write(ClientLogEvent event, int count) {
    const QMutexLocker locker(&_mutex);
    if (!QDir().mkpath(_directory) || !rotateIfNeeded()) {
        return false;
    }
    QFile file(_log_file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return false;
    }
    QTextStream stream(&file);
    stream << QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)
           << QStringLiteral(" event=") << eventName(event);
    if (count >= 0) {
        stream << QStringLiteral(" count=") << count;
    }
    stream << Qt::endl;
    return stream.status() == QTextStream::Ok;
} // write：只追加固定事件名和非负计数以避免凭证及用户内容进入日志

const QString& PrivacyLogger::logFilePath() const {
    return _log_file_path;
} // logFilePath：返回当前脱敏日志路径供部署诊断和测试使用

QString PrivacyLogger::eventName(ClientLogEvent event) {
    switch (event) {
    case ClientLogEvent::Started: return QStringLiteral("app.started");
    case ClientLogEvent::Authenticated: return QStringLiteral("account.authenticated");
    case ClientLogEvent::SignedOut: return QStringLiteral("account.signed_out");
    case ClientLogEvent::AuthenticationLost: return QStringLiteral("account.authentication_lost");
    case ClientLogEvent::FullSyncRequested: return QStringLiteral("account.full_sync_requested");
    case ClientLogEvent::Closing: return QStringLiteral("app.closing");
    case ClientLogEvent::SelfCheckPassed: return QStringLiteral("app.self_check_passed");
    }
    return QStringLiteral("app.unknown");
} // eventName：把封闭事件枚举映射为不含动态用户数据的稳定日志名称

bool PrivacyLogger::rotateIfNeeded() {
    const QFileInfo current(_log_file_path);
    if (!current.exists() || current.size() < _max_bytes) {
        return true;
    }
    const QString backup = _log_file_path + QStringLiteral(".1");
    if (QFile::exists(backup) && !QFile::remove(backup)) {
        return false;
    }
    return QFile::rename(_log_file_path, backup);
} // rotateIfNeeded：日志达到上限时只保留一个固定备份并开始新文件

} // namespace im::qt
