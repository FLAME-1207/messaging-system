#include "im/qt/audio_format_converter.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace im::qt {
namespace {

double ReadSample(const char* data, QAudioFormat::SampleFormat format) {
    switch (format) {
    case QAudioFormat::UInt8:
        return (static_cast<double>(static_cast<unsigned char>(*data)) - 128.0)
            / 128.0;
    case QAudioFormat::Int16: {
        qint16 value = 0;
        std::memcpy(&value, data, sizeof(value));
        return static_cast<double>(value) / 32768.0;
    }
    case QAudioFormat::Int32: {
        qint32 value = 0;
        std::memcpy(&value, data, sizeof(value));
        return static_cast<double>(value) / 2147483648.0;
    }
    case QAudioFormat::Float: {
        float value = 0.0F;
        std::memcpy(&value, data, sizeof(value));
        return std::clamp(static_cast<double>(value), -1.0, 1.0);
    }
    default:
        return 0.0;
    }
} // ReadSample：把 Qt PCM 样本解码为归一化浮点幅值

void WriteSample(char* data,
                 QAudioFormat::SampleFormat format,
                 double sample) {
    const double value = std::clamp(sample, -1.0, 1.0);
    switch (format) {
    case QAudioFormat::UInt8: {
        const auto encoded = static_cast<unsigned char>(std::clamp(
            std::lround(value * 127.0 + 128.0), 0L, 255L));
        std::memcpy(data, &encoded, sizeof(encoded));
        break;
    }
    case QAudioFormat::Int16: {
        const auto encoded = static_cast<qint16>(std::clamp(
            std::lround(value * 32767.0), -32768L, 32767L));
        std::memcpy(data, &encoded, sizeof(encoded));
        break;
    }
    case QAudioFormat::Int32: {
        const double scaled = value < 0.0
            ? value * 2147483648.0 : value * 2147483647.0;
        const auto encoded = static_cast<qint32>(std::clamp(
            std::llround(scaled),
            static_cast<long long>(std::numeric_limits<qint32>::min()),
            static_cast<long long>(std::numeric_limits<qint32>::max())));
        std::memcpy(data, &encoded, sizeof(encoded));
        break;
    }
    case QAudioFormat::Float: {
        const float encoded = static_cast<float>(value);
        std::memcpy(data, &encoded, sizeof(encoded));
        break;
    }
    default:
        break;
    }
} // WriteSample：把归一化幅值编码为 Qt 输出设备要求的 PCM 样本

double ReadMonoFrame(const QByteArray& source,
                     const QAudioFormat& format,
                     qint64 frameIndex) {
    const int bytes_per_sample = format.bytesPerSample();
    const int bytes_per_frame = format.bytesPerFrame();
    const char* frame = source.constData() + frameIndex * bytes_per_frame;
    double sum = 0.0;
    for (int channel = 0; channel < format.channelCount(); ++channel) {
        sum += ReadSample(frame + channel * bytes_per_sample,
                          format.sampleFormat());
    }
    return sum / static_cast<double>(format.channelCount());
} // ReadMonoFrame：解码一帧并将多声道等权混合为单声道

} // namespace

bool isConvertiblePcmFormat(const QAudioFormat& format) {
    const auto sample_format = format.sampleFormat();
    const bool supported_sample = sample_format == QAudioFormat::UInt8
        || sample_format == QAudioFormat::Int16
        || sample_format == QAudioFormat::Int32
        || sample_format == QAudioFormat::Float;
    return format.isValid() && format.sampleRate() > 0
        && format.channelCount() > 0 && format.bytesPerSample() > 0
        && format.bytesPerFrame() > 0 && supported_sample;
} // isConvertiblePcmFormat：判断 Qt 设备 PCM 格式能否被本地归一化器安全读写

QByteArray convertPcmFormat(const QByteArray& source,
                            const QAudioFormat& sourceFormat,
                            const QAudioFormat& targetFormat,
                            QString* errorMessage) {
    QString error;
    if (!isConvertiblePcmFormat(sourceFormat)
        || !isConvertiblePcmFormat(targetFormat)) {
        error = QStringLiteral("音频设备格式无法转换");
    } else if (source.size() % sourceFormat.bytesPerFrame() != 0) {
        error = QStringLiteral("音频正文不是完整的 PCM 帧");
    }
    if (!error.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        return {};
    }
    if (source.isEmpty()) {
        if (errorMessage != nullptr) {
            errorMessage->clear();
        }
        return {};
    }

    const qint64 source_frames = source.size()
        / sourceFormat.bytesPerFrame();
    const qint64 target_frames = source_frames * targetFormat.sampleRate()
        / sourceFormat.sampleRate();
    const qint64 target_bytes = target_frames * targetFormat.bytesPerFrame();
    if (target_frames <= 0
        || target_bytes > std::numeric_limits<int>::max()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("转换后音频大小超出限制");
        }
        return {};
    }

    QByteArray target(static_cast<int>(target_bytes), Qt::Uninitialized);
    const int target_sample_bytes = targetFormat.bytesPerSample();
    const int target_frame_bytes = targetFormat.bytesPerFrame();
    for (qint64 target_index = 0; target_index < target_frames;
         ++target_index) {
        const double source_position = static_cast<double>(target_index)
            * sourceFormat.sampleRate() / targetFormat.sampleRate();
        const qint64 left_index = std::min(
            static_cast<qint64>(source_position), source_frames - 1);
        const qint64 right_index = std::min(left_index + 1,
                                            source_frames - 1);
        const double fraction = source_position
            - static_cast<double>(left_index);
        const double left_sample = ReadMonoFrame(source, sourceFormat,
                                                 left_index);
        const double right_sample = ReadMonoFrame(source, sourceFormat,
                                                  right_index);
        const double sample = left_sample
            + (right_sample - left_sample) * fraction;
        char* frame = target.data() + target_index * target_frame_bytes;
        for (int channel = 0; channel < targetFormat.channelCount();
             ++channel) {
            WriteSample(frame + channel * target_sample_bytes,
                        targetFormat.sampleFormat(), sample);
        }
    }
    if (errorMessage != nullptr) {
        errorMessage->clear();
    }
    return target;
} // convertPcmFormat：混音、线性重采样并转换样本类型以适配设备与协议 PCM

} // namespace im::qt
