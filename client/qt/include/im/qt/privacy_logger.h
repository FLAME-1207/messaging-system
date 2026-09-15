#pragma once

#include <QMutex>
#include <QString>

namespace im::qt {

enum class ClientLogEvent {
    Started,
    Authenticated,
    SignedOut,
    AuthenticationLost,
    FullSyncRequested,
    Closing,
    SelfCheckPassed,
};

class PrivacyLogger final {
public:
    explicit PrivacyLogger(QString directory = {}, qint64 maxBytes = 1024 * 1024);

    [[nodiscard]] bool write(ClientLogEvent event, int count = -1);
    [[nodiscard]] const QString& logFilePath() const;

private:
    [[nodiscard]] static QString eventName(ClientLogEvent event);
    bool rotateIfNeeded();

    QString _directory;
    QString _log_file_path;
    qint64 _max_bytes;
    QMutex _mutex;
};

} // namespace im::qt
