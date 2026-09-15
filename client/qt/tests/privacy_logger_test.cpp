#include "im/qt/privacy_logger.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class PrivacyLoggerTest final : public QObject {
    Q_OBJECT

private slots:
    void writesOnlyFixedEventsAndRotatesAtBound();
};

void PrivacyLoggerTest::writesOnlyFixedEventsAndRotatesAtBound() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    im::qt::PrivacyLogger logger(directory.path(), 128);

    for (int index = 0; index < 12; ++index) {
        QVERIFY(logger.write(im::qt::ClientLogEvent::FullSyncRequested,
                             index));
    }

    QFile current(logger.logFilePath());
    QFile backup(logger.logFilePath() + QStringLiteral(".1"));
    QVERIFY(current.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(backup.open(QIODevice::ReadOnly | QIODevice::Text));
    const QByteArray combined = current.readAll() + backup.readAll();
    QVERIFY(combined.contains("event=account.full_sync_requested"));
    QVERIFY(combined.contains("count="));
    QVERIFY(!combined.contains("session="));
    QVERIFY(!combined.contains("password="));
} // writesOnlyFixedEventsAndRotatesAtBound：验证固定事件日志轮转且结构中没有凭证字段

QTEST_GUILESS_MAIN(PrivacyLoggerTest)

#include "privacy_logger_test.moc"
