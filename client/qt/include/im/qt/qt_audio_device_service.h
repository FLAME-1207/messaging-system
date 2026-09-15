#pragma once

#include "im/qt/audio_device_service.h"

#include <QAudioFormat>

class QAudioSink;
class QAudioSource;
class QBuffer;
class QTimer;

namespace im::qt {

class QtAudioDeviceService final : public AudioDeviceService {
    Q_OBJECT

public:
    explicit QtAudioDeviceService(QObject* parent = nullptr);
    ~QtAudioDeviceService() override;

    bool startRecording(QString* errorMessage) override;
    AudioCaptureResult stopRecording() override;
    void cancelRecording() override;
    bool play(QByteArray content, QString* errorMessage) override;
    void stopPlayback() override;

private:
    [[nodiscard]] static QAudioFormat voiceFormat();
    void resetRecording();
    void resetPlayback();

    QByteArray _recorded_content;
    QByteArray _playback_content;
    QAudioFormat _recording_format;
    QAudioSource* _source = nullptr;
    QAudioSink* _sink = nullptr;
    QBuffer* _record_buffer = nullptr;
    QBuffer* _playback_buffer = nullptr;
    QTimer* _record_limit_timer = nullptr;
    bool _stopping_recording = false;
    bool _stopping_playback = false;
};

} // namespace im::qt
