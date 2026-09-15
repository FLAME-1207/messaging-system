#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

namespace im::qt {

inline constexpr int kVoiceSampleRate = 16000;
inline constexpr int kVoiceChannelCount = 1;
inline constexpr int kVoiceBytesPerSample = 2;
inline constexpr int kVoiceBytesPerSecond =
    kVoiceSampleRate * kVoiceChannelCount * kVoiceBytesPerSample;
inline constexpr qint64 kMinimumVoiceBytes = kVoiceBytesPerSecond / 2;
inline constexpr qint64 kMaximumVoiceBytes = 60LL * kVoiceBytesPerSecond;
inline constexpr int kMaximumVoiceDurationMs = 60 * 1000;

inline bool validateVoiceContent(const QByteArray& content,
                                 QString* errorMessage = nullptr) {
    QString error;
    if (content.size() < kMinimumVoiceBytes) {
        error = QStringLiteral("录音不足 0.5 秒");
    } else if (content.size() > kMaximumVoiceBytes) {
        error = QStringLiteral("录音超过 60 秒");
    } else if (content.size() % kVoiceBytesPerSample != 0) {
        error = QStringLiteral("语音正文不是完整的 Int16 PCM 帧");
    }
    if (errorMessage != nullptr) {
        *errorMessage = error;
    }
    return error.isEmpty();
} // validateVoiceContent：校验固定 PCM 正文满足帧对齐和 0.5～60 秒边界

inline double voiceDurationSeconds(const QByteArray& content) {
    return static_cast<double>(content.size())
        / static_cast<double>(kVoiceBytesPerSecond);
} // voiceDurationSeconds：按固定字节率把裸 PCM 长度换算为秒数

inline QString formatVoiceDuration(const QByteArray& content) {
    const double seconds = voiceDurationSeconds(content);
    return seconds < 10.0
        ? QStringLiteral("%1 秒").arg(seconds, 0, 'f', 1)
        : QStringLiteral("%1 秒").arg(qRound(seconds));
} // formatVoiceDuration：以短语音一位小数和长语音整数秒生成可读时长

} // namespace im::qt
