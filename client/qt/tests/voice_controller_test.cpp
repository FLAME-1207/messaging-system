#include "im/qt/audio_device_service.h"
#include "im/qt/voice_controller.h"
#include "im/qt/voice_policy.h"

#include <QSignalSpy>
#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeAudioDeviceService final : public im::qt::AudioDeviceService {
public:
    bool startRecording(QString* errorMessage) override {
        ++_start_count;
        if (!_start_error.isEmpty()) {
            if (errorMessage != nullptr) {
                *errorMessage = _start_error;
            }
            return false;
        }
        _recording = true;
        return true;
    } // startRecording：记录可控录音启动并模拟设备错误

    im::qt::AudioCaptureResult stopRecording() override {
        ++_stop_count;
        _recording = false;
        return _capture;
    } // stopRecording：交付测试预设的 PCM 或录音失败

    void cancelRecording() override {
        _recording = false;
        ++_cancel_count;
    } // cancelRecording：记录草稿取消与账号清理

    bool play(QByteArray content, QString* errorMessage) override {
        ++_play_count;
        _played = std::move(content);
        if (!_play_error.isEmpty()) {
            if (errorMessage != nullptr) {
                *errorMessage = _play_error;
            }
            return false;
        }
        return true;
    } // play：记录单路播放正文并模拟输出设备错误

    void stopPlayback() override {
        ++_play_stop_count;
    } // stopPlayback：记录显式停止播放次数

    void reachLimit() {
        emit recordingLimitReached();
    } // reachLimit：模拟 60 秒计时器自动停止信号

    void finishPlaying() {
        emit playbackFinished();
    } // finishPlaying：模拟输出设备自然播放完毕

    void failRecording(QString message) {
        emit recordingFailed(std::move(message));
    } // failRecording：模拟录音中设备拔出或输入错误

    im::qt::AudioCaptureResult _capture;
    QString _start_error;
    QString _play_error;
    QByteArray _played;
    int _start_count = 0;
    int _stop_count = 0;
    int _cancel_count = 0;
    int _play_count = 0;
    int _play_stop_count = 0;
    bool _recording = false;
};

class FakeSpeechService final : public im::qt::SpeechService {
public:
    void recognize(QString sessionId, QByteArray content,
                   im::qt::SpeechRecognitionCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _contents.push_back(std::move(content));
        _callbacks.push_back(std::move(callback));
    } // recognize：记录手动识别请求并保留可乱序完成的回调

    std::vector<QString> _sessions;
    std::vector<QByteArray> _contents;
    std::vector<im::qt::SpeechRecognitionCallback> _callbacks;
};

QByteArray Pcm(qint64 bytes = im::qt::kMinimumVoiceBytes) {
    return QByteArray(bytes, '\0');
} // Pcm：构造符合固定格式边界的测试音频正文

class VoiceControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void recordsPreviewsAndAcceptsDraft();
    void rejectsShortRecordingAndStopsAtLimit();
    void recoversFromUnavailableDeviceAndCrossChatCancellation();
    void keepsPlaybackSingleAndReportsDeviceFailure();
    void deduplicatesRetriesAndRejectsLateRecognition();
};

void VoiceControllerTest::recordsPreviewsAndAcceptsDraft() {
    FakeAudioDeviceService audio;
    FakeSpeechService speech;
    im::qt::VoiceController controller(&audio, &speech);
    controller.start(QStringLiteral("sid"));
    controller.bindChatSession(QStringLiteral("chat"));
    audio._capture.content = Pcm();

    QVERIFY(controller.toggleRecording());
    QCOMPARE(controller.draftState(),
             im::qt::VoiceController::DraftState::Recording);
    QVERIFY(controller.toggleRecording());
    QCOMPARE(controller.draftState(), im::qt::VoiceController::DraftState::Ready);
    QCOMPARE(controller.draftContent(), audio._capture.content);
    QVERIFY(controller.previewDraft());
    QCOMPARE(audio._played, audio._capture.content);
    audio.finishPlaying();
    controller.acceptDraft();
    QCOMPARE(controller.draftState(), im::qt::VoiceController::DraftState::Idle);
} // recordsPreviewsAndAcceptsDraft：验证点击录音、停止成草稿、试听和发送接受生命周期

void VoiceControllerTest::rejectsShortRecordingAndStopsAtLimit() {
    FakeAudioDeviceService audio;
    FakeSpeechService speech;
    im::qt::VoiceController controller(&audio, &speech);
    controller.start(QStringLiteral("sid"));
    controller.bindChatSession(QStringLiteral("chat"));
    audio._capture.content = Pcm(im::qt::kMinimumVoiceBytes - 2);
    QVERIFY(controller.toggleRecording());
    QVERIFY(!controller.toggleRecording());
    QCOMPARE(controller.draftState(),
             im::qt::VoiceController::DraftState::Failed);
    QVERIFY(controller.draftMessage().contains(QStringLiteral("0.5")));

    controller.cancelDraft();
    audio._capture.content = Pcm(im::qt::kMaximumVoiceBytes);
    QVERIFY(controller.toggleRecording());
    audio.reachLimit();
    QCOMPARE(controller.draftState(), im::qt::VoiceController::DraftState::Ready);
    QVERIFY(controller.draftMessage().contains(QStringLiteral("60 秒")));
} // rejectsShortRecordingAndStopsAtLimit：验证过短失败与 60 秒自动停止成草稿

void VoiceControllerTest::recoversFromUnavailableDeviceAndCrossChatCancellation() {
    FakeAudioDeviceService audio;
    FakeSpeechService speech;
    im::qt::VoiceController controller(&audio, &speech);
    controller.start(QStringLiteral("sid"));
    controller.bindChatSession(QStringLiteral("first"));
    audio._start_error = QStringLiteral("没有麦克风权限");
    QVERIFY(!controller.toggleRecording());
    QCOMPARE(controller.draftState(),
             im::qt::VoiceController::DraftState::Failed);
    QCOMPARE(controller.draftMessage(), QStringLiteral("没有麦克风权限"));
    QVERIFY(controller.cancelDraft());

    audio._start_error.clear();
    QVERIFY(controller.toggleRecording());
    audio.failRecording(QStringLiteral("麦克风已断开"));
    QCOMPARE(controller.draftState(),
             im::qt::VoiceController::DraftState::Failed);
    QCOMPARE(controller.draftMessage(), QStringLiteral("麦克风已断开"));
    controller.cancelDraft();

    audio._capture.content = Pcm();
    QVERIFY(controller.toggleRecording());
    QVERIFY(controller.toggleRecording());
    controller.bindChatSession(QStringLiteral("second"));
    QCOMPARE(controller.draftState(), im::qt::VoiceController::DraftState::Idle);
    QVERIFY(controller.draftContent().isEmpty());
    QVERIFY(audio._cancel_count > 0);
} // recoversFromUnavailableDeviceAndCrossChatCancellation：验证无权限、热断开与跨会话草稿清理均可恢复

void VoiceControllerTest::keepsPlaybackSingleAndReportsDeviceFailure() {
    FakeAudioDeviceService audio;
    FakeSpeechService speech;
    im::qt::VoiceController controller(&audio, &speech);
    controller.start(QStringLiteral("sid"));
    QVERIFY(controller.togglePlayback(QStringLiteral("m1"), Pcm()));
    QCOMPARE(controller.playbackState(QStringLiteral("m1")),
             im::qt::VoiceController::PlaybackState::Playing);
    QVERIFY(controller.togglePlayback(QStringLiteral("m2"), Pcm()));
    QCOMPARE(controller.playbackState(QStringLiteral("m1")),
             im::qt::VoiceController::PlaybackState::Idle);
    QCOMPARE(controller.playbackState(QStringLiteral("m2")),
             im::qt::VoiceController::PlaybackState::Playing);
    audio.finishPlaying();
    QCOMPARE(controller.playbackState(QStringLiteral("m2")),
             im::qt::VoiceController::PlaybackState::Idle);

    audio._play_error = QStringLiteral("没有扬声器");
    QVERIFY(!controller.togglePlayback(QStringLiteral("m3"), Pcm()));
    QCOMPARE(controller.playbackState(QStringLiteral("m3")),
             im::qt::VoiceController::PlaybackState::Failed);
    QCOMPARE(controller.playbackMessage(QStringLiteral("m3")),
             QStringLiteral("没有扬声器"));
} // keepsPlaybackSingleAndReportsDeviceFailure：验证稳定 ID 单路播放、自然结束和输出错误

void VoiceControllerTest::deduplicatesRetriesAndRejectsLateRecognition() {
    FakeAudioDeviceService audio;
    FakeSpeechService speech;
    im::qt::VoiceController controller(&audio, &speech);
    controller.start(QStringLiteral("old-session"));
    QVERIFY(controller.recognize(QStringLiteral("m1"), Pcm()));
    QVERIFY(controller.recognize(QStringLiteral("m1"), Pcm()));
    QCOMPARE(speech._callbacks.size(), 1U);
    im::qt::SpeechRecognitionResult failed;
    failed.error.code = im::qt::ClientErrorCode::Network;
    failed.error.message = QStringLiteral("网络失败");
    speech._callbacks.front()(std::move(failed));
    QCOMPARE(controller.recognitionState(QStringLiteral("m1")),
             im::qt::VoiceController::RecognitionState::Failed);
    QVERIFY(controller.recognize(QStringLiteral("m1"), Pcm()));
    QCOMPARE(speech._callbacks.size(), 2U);
    auto late = std::move(speech._callbacks.back());
    controller.start(QStringLiteral("new-session"));
    im::qt::SpeechRecognitionResult success;
    success.text = QStringLiteral("旧账号结果");
    late(std::move(success));
    QCOMPARE(controller.recognitionState(QStringLiteral("m1")),
             im::qt::VoiceController::RecognitionState::Idle);
} // deduplicatesRetriesAndRejectsLateRecognition：验证在途合并、失败重试和账号代际隔离

} // namespace

QTEST_APPLESS_MAIN(VoiceControllerTest)

#include "voice_controller_test.moc"
