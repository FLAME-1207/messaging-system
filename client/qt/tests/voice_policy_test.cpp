#include "im/qt/audio_format_converter.h"
#include "im/qt/voice_policy.h"

#include <QAudioFormat>
#include <QTest>

#include <cmath>
#include <cstring>

namespace {

class VoicePolicyTest final : public QObject {
    Q_OBJECT

private slots:
    void acceptsExactDurationBounds();
    void rejectsShortLongAndMisalignedContent();
    void formatsDurationFromFixedByteRate();
    void convertsNativeStereoInt16ToProtocolPcm();
    void convertsProtocolPcmToNativeStereoFloat();
    void rejectsUnknownAndMisalignedDevicePcm();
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

void VoicePolicyTest::convertsNativeStereoInt16ToProtocolPcm() {
    QAudioFormat source_format;
    source_format.setSampleRate(48000);
    source_format.setChannelCount(2);
    source_format.setSampleFormat(QAudioFormat::Int16);
    QAudioFormat target_format;
    target_format.setSampleRate(im::qt::kVoiceSampleRate);
    target_format.setChannelCount(im::qt::kVoiceChannelCount);
    target_format.setSampleFormat(QAudioFormat::Int16);

    QByteArray source(480 * source_format.bytesPerFrame(), Qt::Uninitialized);
    const qint16 left = 16384;
    const qint16 right = 0;
    for (int frame = 0; frame < 480; ++frame) {
        char* destination = source.data()
            + frame * source_format.bytesPerFrame();
        std::memcpy(destination, &left, sizeof(left));
        std::memcpy(destination + sizeof(left), &right, sizeof(right));
    }
    QString error;
    const QByteArray target = im::qt::convertPcmFormat(
        source, source_format, target_format, &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(target.size(), 160 * target_format.bytesPerFrame());
    qint16 first_sample = 0;
    std::memcpy(&first_sample, target.constData(), sizeof(first_sample));
    QVERIFY(std::abs(static_cast<int>(first_sample) - 8192) <= 1);
} // convertsNativeStereoInt16ToProtocolPcm：验证 48 kHz 双声道麦克风数据被混音重采样为固定语音 PCM

void VoicePolicyTest::convertsProtocolPcmToNativeStereoFloat() {
    QAudioFormat source_format;
    source_format.setSampleRate(im::qt::kVoiceSampleRate);
    source_format.setChannelCount(im::qt::kVoiceChannelCount);
    source_format.setSampleFormat(QAudioFormat::Int16);
    QAudioFormat target_format;
    target_format.setSampleRate(48000);
    target_format.setChannelCount(2);
    target_format.setSampleFormat(QAudioFormat::Float);

    QByteArray source(160 * source_format.bytesPerFrame(), Qt::Uninitialized);
    const qint16 sample = 16384;
    for (int frame = 0; frame < 160; ++frame) {
        std::memcpy(source.data() + frame * source_format.bytesPerFrame(),
                    &sample, sizeof(sample));
    }
    QString error;
    const QByteArray target = im::qt::convertPcmFormat(
        source, source_format, target_format, &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(target.size(), 480 * target_format.bytesPerFrame());
    float left = 0.0F;
    float right = 0.0F;
    std::memcpy(&left, target.constData(), sizeof(left));
    std::memcpy(&right, target.constData() + sizeof(left), sizeof(right));
    QVERIFY(std::abs(left - 0.5F) < 0.001F);
    QVERIFY(std::abs(right - 0.5F) < 0.001F);
} // convertsProtocolPcmToNativeStereoFloat：验证固定语音 PCM 能转为扬声器常见的 48 kHz 双声道浮点格式

void VoicePolicyTest::rejectsUnknownAndMisalignedDevicePcm() {
    QAudioFormat unknown_format;
    QAudioFormat valid_format;
    valid_format.setSampleRate(48000);
    valid_format.setChannelCount(2);
    valid_format.setSampleFormat(QAudioFormat::Int16);
    QVERIFY(!im::qt::isConvertiblePcmFormat(unknown_format));
    QString error;
    QVERIFY(im::qt::convertPcmFormat(QByteArray(3, '\0'), valid_format,
                                     valid_format, &error).isEmpty());
    QCOMPARE(error, QStringLiteral("音频正文不是完整的 PCM 帧"));
} // rejectsUnknownAndMisalignedDevicePcm：验证未知设备格式与不完整帧会安全失败

} // namespace

QTEST_APPLESS_MAIN(VoicePolicyTest)

#include "voice_policy_test.moc"
