#include "im/qt/qt_audio_device_service.h"

#include "im/qt/audio_format_converter.h"
#include "im/qt/voice_policy.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QAudioSource>
#include <QBuffer>
#include <QMediaDevices>
#include <QTimer>

#include <utility>

namespace im::qt {

QtAudioDeviceService::QtAudioDeviceService(QObject* parent)
    : AudioDeviceService(parent),
      _record_limit_timer(new QTimer(this)) {
    _record_limit_timer->setSingleShot(true);
    connect(_record_limit_timer, &QTimer::timeout,
            this, &AudioDeviceService::recordingLimitReached);
} // QtAudioDeviceService：初始化固定 PCM 录制上限计时器

QtAudioDeviceService::~QtAudioDeviceService() {
    cancelRecording();
    stopPlayback();
} // ~QtAudioDeviceService：销毁前停止输入输出设备并释放缓冲区

bool QtAudioDeviceService::startRecording(QString* errorMessage) {
    resetRecording();
    const QAudioDevice device = QMediaDevices::defaultAudioInput();
    const QAudioFormat protocol_format = voiceFormat();
    QString error;
    if (device.isNull()) {
        error = QStringLiteral("没有可用的默认麦克风");
    } else {
        _recording_format = device.isFormatSupported(protocol_format)
            ? protocol_format : device.preferredFormat();
        if (!device.isFormatSupported(_recording_format)
            || !isConvertiblePcmFormat(_recording_format)) {
            error = QStringLiteral("麦克风首选 PCM 格式无法转换");
        }
    }
    if (!error.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        return false;
    }
    _recorded_content.clear();
    _record_buffer = new QBuffer(&_recorded_content, this);
    if (!_record_buffer->open(QIODevice::WriteOnly)) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法创建录音缓冲区");
        }
        resetRecording();
        return false;
    }
    _source = new QAudioSource(device, _recording_format, this);
    connect(_source, &QAudioSource::stateChanged, this,
            [this, source = _source](QAudio::State state) {
                if (state == QAudio::StoppedState && !_stopping_recording
                    && _source == source
                    && source->error() != QAudio::NoError) {
                    const QString message = QStringLiteral("麦克风录制意外停止");
                    QTimer::singleShot(0, this, [this, source, message]() {
                        if (_source != source || _stopping_recording) {
                            return;
                        }
                        resetRecording();
                        emit recordingFailed(message);
                    });
                }
            });
    _stopping_recording = false;
    _source->start(_record_buffer);
    if (_source->error() != QAudio::NoError) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("麦克风录制启动失败");
        }
        resetRecording();
        return false;
    }
    _record_limit_timer->start(kMaximumVoiceDurationMs);
    return true;
} // startRecording：使用麦克风原生格式开始录制并保留后续归一化上下文

AudioCaptureResult QtAudioDeviceService::stopRecording() {
    AudioCaptureResult result;
    if (_source == nullptr || _record_buffer == nullptr) {
        result.error = QStringLiteral("当前没有正在进行的录音");
        return result;
    }
    _stopping_recording = true;
    _record_limit_timer->stop();
    _source->stop();
    _record_buffer->close();
    result.content = convertPcmFormat(_recorded_content, _recording_format,
                                      voiceFormat(), &result.error);
    if (result.error.isEmpty()) {
        result.content = result.content.left(kMaximumVoiceBytes);
        if (result.content.size() % kVoiceBytesPerSample != 0) {
            result.content.chop(
                result.content.size() % kVoiceBytesPerSample);
        }
    }
    resetRecording();
    return result;
} // stopRecording：停止麦克风并将原生采集数据归一化为协议固定 PCM

void QtAudioDeviceService::cancelRecording() {
    _stopping_recording = true;
    if (_source != nullptr) {
        _source->stop();
    }
    resetRecording();
} // cancelRecording：停止输入设备并丢弃尚未确认的录音字节

bool QtAudioDeviceService::play(QByteArray content,
                                QString* errorMessage) {
    stopPlayback();
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    const QAudioFormat protocol_format = voiceFormat();
    QAudioFormat output_format;
    QString error;
    if (device.isNull()) {
        error = QStringLiteral("没有可用的默认扬声器");
    } else {
        output_format = device.isFormatSupported(protocol_format)
            ? protocol_format : device.preferredFormat();
        if (!device.isFormatSupported(output_format)
            || !isConvertiblePcmFormat(output_format)) {
            error = QStringLiteral("扬声器首选 PCM 格式无法转换");
        }
    }
    if (!error.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        return false;
    }
    _playback_content = convertPcmFormat(content, protocol_format,
                                         output_format, &error);
    if (!error.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        resetPlayback();
        return false;
    }
    _playback_buffer = new QBuffer(&_playback_content, this);
    if (!_playback_buffer->open(QIODevice::ReadOnly)) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法打开语音播放缓冲区");
        }
        resetPlayback();
        return false;
    }
    _sink = new QAudioSink(device, output_format, this);
    connect(_sink, &QAudioSink::stateChanged, this,
            [this, sink = _sink](QAudio::State state) {
                if (_sink != sink || _stopping_playback) {
                    return;
                }
                if (state == QAudio::IdleState) {
                    QTimer::singleShot(0, this, [this, sink]() {
                        if (_sink != sink || _stopping_playback) {
                            return;
                        }
                        resetPlayback();
                        emit playbackFinished();
                    });
                } else if (state == QAudio::StoppedState
                           && sink->error() != QAudio::NoError) {
                    const QString message = QStringLiteral("语音播放意外停止");
                    QTimer::singleShot(0, this, [this, sink, message]() {
                        if (_sink != sink || _stopping_playback) {
                            return;
                        }
                        resetPlayback();
                        emit playbackFailed(message);
                    });
                }
            });
    _stopping_playback = false;
    _sink->start(_playback_buffer);
    if (_sink->error() != QAudio::NoError) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("语音播放启动失败");
        }
        resetPlayback();
        return false;
    }
    return true;
} // play：将协议固定 PCM 转为扬声器支持的原生格式并播放

void QtAudioDeviceService::stopPlayback() {
    _stopping_playback = true;
    if (_sink != nullptr) {
        _sink->stop();
    }
    resetPlayback();
} // stopPlayback：停止当前单路语音播放并释放输出资源

QAudioFormat QtAudioDeviceService::voiceFormat() {
    QAudioFormat format;
    format.setSampleRate(kVoiceSampleRate);
    format.setChannelCount(kVoiceChannelCount);
    format.setSampleFormat(QAudioFormat::Int16);
    return format;
} // voiceFormat：构造客户端与服务端共同约定的裸 PCM 音频格式

void QtAudioDeviceService::resetRecording() {
    _record_limit_timer->stop();
    if (_source != nullptr) {
        disconnect(_source, nullptr, this, nullptr);
        delete _source;
        _source = nullptr;
    }
    if (_record_buffer != nullptr) {
        _record_buffer->close();
        delete _record_buffer;
        _record_buffer = nullptr;
    }
    _recorded_content.clear();
    _recording_format = {};
    _stopping_recording = false;
} // resetRecording：释放输入对象、缓冲区与临时录音正文

void QtAudioDeviceService::resetPlayback() {
    if (_sink != nullptr) {
        disconnect(_sink, nullptr, this, nullptr);
        delete _sink;
        _sink = nullptr;
    }
    if (_playback_buffer != nullptr) {
        _playback_buffer->close();
        delete _playback_buffer;
        _playback_buffer = nullptr;
    }
    _playback_content.clear();
    _stopping_playback = false;
} // resetPlayback：释放输出对象、只读缓冲区与播放正文

} // namespace im::qt
