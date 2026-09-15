#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace im::qt {

struct AudioCaptureResult {
    QByteArray content;
    QString error;

    [[nodiscard]] bool isOk() const {
        return error.isEmpty();
    } // isOk：判断录音设备是否成功交付 PCM 正文
};

class AudioDeviceService : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    ~AudioDeviceService() override = default; // ~AudioDeviceService：允许通过音频设备抽象安全销毁平台实现

    virtual bool startRecording(QString* errorMessage) = 0;
    virtual AudioCaptureResult stopRecording() = 0;
    virtual void cancelRecording() = 0;
    virtual bool play(QByteArray content, QString* errorMessage) = 0;
    virtual void stopPlayback() = 0;

signals:
    void recordingLimitReached();
    void recordingFailed(const QString& message);
    void playbackFinished();
    void playbackFailed(const QString& message);
};

} // namespace im::qt
