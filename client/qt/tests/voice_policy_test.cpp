#include "im/qt/voice_policy.h"

#include <QTest>

namespace {

class VoicePolicyTest final : public QObject {
    Q_OBJECT

private slots:
    void acceptsExactDurationBounds();
    void rejectsShortLongAndMisalignedContent();
    void formatsDurationFromFixedByteRate();
};

void VoicePolicyTest::acceptsExactDurationBounds() {
    QVERIFY(im::qt::validateVoiceContent(
        QByteArray(im::qt::kMinimumVoiceBytes, '\0')));
    QVERIFY(im::qt::validateVoiceContent(
        QByteArray(im::qt::kMaximumVoiceBytes, '\0')));
} // acceptsExactDurationBounds：验证 0.5 秒与 60 秒闭区间端点均合法

void VoicePolicyTest::rejectsShortLongAndMisalignedContent() {
    QString error;
    QVERIFY(!im::qt::validateVoiceContent(
        QByteArray(im::qt::kMinimumVoiceBytes - 2, '\0'), &error));
    QCOMPARE(error, QStringLiteral("录音不足 0.5 秒"));
    QVERIFY(!im::qt::validateVoiceContent(
        QByteArray(im::qt::kMaximumVoiceBytes + 2, '\0'), &error));
    QCOMPARE(error, QStringLiteral("录音超过 60 秒"));
    QVERIFY(!im::qt::validateVoiceContent(
        QByteArray(im::qt::kMinimumVoiceBytes + 1, '\0'), &error));
    QVERIFY(error.contains(QStringLiteral("Int16")));
} // rejectsShortLongAndMisalignedContent：验证过短、超长和半帧正文安全失败

void VoicePolicyTest::formatsDurationFromFixedByteRate() {
    QCOMPARE(im::qt::formatVoiceDuration(
                 QByteArray(im::qt::kVoiceBytesPerSecond / 2, '\0')),
             QStringLiteral("0.5 秒"));
    QCOMPARE(im::qt::formatVoiceDuration(
                 QByteArray(im::qt::kVoiceBytesPerSecond * 12, '\0')),
             QStringLiteral("12 秒"));
} // formatsDurationFromFixedByteRate：验证裸 PCM 字节按 32000 B/s 生成时长

} // namespace

QTEST_APPLESS_MAIN(VoicePolicyTest)

#include "voice_policy_test.moc"
