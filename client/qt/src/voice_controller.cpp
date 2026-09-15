#include "im/qt/voice_controller.h"

#include "im/qt/audio_device_service.h"
#include "im/qt/voice_policy.h"

#include <utility>

namespace im::qt {

VoiceController::VoiceController(AudioDeviceService* audioService,
                                 SpeechService* speechService,
                                 QObject* parent)
    : QObject(parent),
      _audio_service(audioService),
      _speech_service(speechService) {
    if (_audio_service != nullptr) {
        connect(_audio_service, &AudioDeviceService::recordingLimitReached,
                this, [this]() { finishRecording(true); });
        connect(_audio_service, &AudioDeviceService::recordingFailed,
                this, &VoiceController::failAudio);
        connect(_audio_service, &AudioDeviceService::playbackFinished,
                this, &VoiceController::finishPlayback);
        connect(_audio_service, &AudioDeviceService::playbackFailed,
                this, &VoiceController::failAudio);
    }
} // VoiceController：连接可替换音频设备并初始化录音、播放与识别状态

void VoiceController::start(QString sessionId) {
    clear();
    _session_id = std::move(sessionId);
} // start：切换账号代际并保存识别请求所需 Session

void VoiceController::clear() {
    ++_generation;
    if (_audio_service != nullptr) {
        _audio_service->cancelRecording();
        _audio_service->stopPlayback();
    }
    _session_id.clear();
    _chat_session_id.clear();
    _draft_state = DraftState::Idle;
    _draft_message.clear();
    _draft_content.clear();
    _playing_message_id.clear();
    _playback_message.clear();
    _previewing_draft = false;
    _playback_state = PlaybackState::Idle;
    _recognition_entries.clear();
    emit draftChanged();
    emit voiceChanged({});
} // clear：停止设备并清空旧账号草稿、播放和识别缓存

void VoiceController::bindChatSession(QString chatSessionId) {
    if (_chat_session_id == chatSessionId) {
        return;
    }
    if (_audio_service != nullptr) {
        _audio_service->cancelRecording();
        if (_previewing_draft) {
            _audio_service->stopPlayback();
            _playback_state = PlaybackState::Idle;
            _playback_message.clear();
        }
    }
    _chat_session_id = std::move(chatSessionId);
    _draft_state = DraftState::Idle;
    _draft_message.clear();
    _draft_content.clear();
    _previewing_draft = false;
    emit draftChanged();
} // bindChatSession：切换会话时停止录音并丢弃不应跨会话漂移的草稿

bool VoiceController::toggleRecording() {
    if (_draft_state == DraftState::Recording) {
        finishRecording(false);
        return _draft_state == DraftState::Ready;
    }
    if (_audio_service == nullptr || _session_id.isEmpty()
        || _chat_session_id.isEmpty()) {
        failDraft(QStringLiteral("语音录制服务尚未就绪"));
        return false;
    }
    if (_draft_state == DraftState::Ready) {
        _draft_message = QStringLiteral("请先发送或取消当前录音草稿");
        emit draftChanged();
        return false;
    }
    if (_audio_service != nullptr
        && _playback_state == PlaybackState::Playing) {
        _audio_service->stopPlayback();
        finishPlayback();
    }
    QString error;
    if (!_audio_service->startRecording(&error)) {
        failDraft(error.isEmpty() ? QStringLiteral("录音启动失败") : error);
        return false;
    }
    _draft_content.clear();
    _draft_state = DraftState::Recording;
    _draft_message = QStringLiteral("正在录音…再次点击停止（最长 60 秒）");
    emit draftChanged();
    return true;
} // toggleRecording：点击开始录音并在再次点击时停止形成待确认草稿

bool VoiceController::cancelDraft() {
    const bool had_draft = _draft_state != DraftState::Idle;
    const bool was_previewing = _previewing_draft;
    if (_audio_service != nullptr) {
        _audio_service->cancelRecording();
        if (was_previewing) {
            _audio_service->stopPlayback();
        }
    }
    _draft_state = DraftState::Idle;
    _draft_message.clear();
    _draft_content.clear();
    _previewing_draft = false;
    if (was_previewing) {
        _playback_state = PlaybackState::Idle;
        _playback_message.clear();
    }
    emit draftChanged();
    return had_draft;
} // cancelDraft：停止录制或试听并明确丢弃当前语音草稿

bool VoiceController::previewDraft() {
    if (_audio_service == nullptr || _draft_state != DraftState::Ready) {
        return false;
    }
    if (_previewing_draft && _playback_state == PlaybackState::Playing) {
        _audio_service->stopPlayback();
        finishPlayback();
        return true;
    }
    QString error;
    const QString old_message_id = _playing_message_id;
    if (!_audio_service->play(_draft_content, &error)) {
        _draft_message = error.isEmpty() ? QStringLiteral("草稿试听失败") : error;
        emit draftChanged();
        return false;
    }
    _playing_message_id.clear();
    _previewing_draft = true;
    _playback_state = PlaybackState::Playing;
    _playback_message.clear();
    if (!old_message_id.isEmpty()) {
        emit voiceChanged(old_message_id);
    }
    emit draftChanged();
    return true;
} // previewDraft：使用全局单路播放器试听或停止当前合法草稿

void VoiceController::acceptDraft() {
    if (_draft_state == DraftState::Ready) {
        cancelDraft();
    }
} // acceptDraft：HTTP 接受语音发送后清除已提交草稿

bool VoiceController::togglePlayback(QString messageId, QByteArray content) {
    if (_audio_service == nullptr || messageId.isEmpty()) {
        return false;
    }
    if (_playing_message_id == messageId
        && _playback_state == PlaybackState::Playing) {
        _audio_service->stopPlayback();
        finishPlayback();
        return true;
    }
    QString error;
    if (!validateVoiceContent(content, &error)) {
        _playback_state = PlaybackState::Failed;
        _playback_message = error;
        _playing_message_id = messageId;
        emit voiceChanged(messageId);
        return false;
    }
    const QString old_message_id = _playing_message_id;
    if (!_audio_service->play(std::move(content), &error)) {
        _playback_state = PlaybackState::Failed;
        _playback_message = error.isEmpty()
            ? QStringLiteral("语音播放失败") : error;
        _playing_message_id = messageId;
        emit voiceChanged(old_message_id);
        emit voiceChanged(messageId);
        return false;
    }
    _previewing_draft = false;
    _playing_message_id = std::move(messageId);
    _playback_state = PlaybackState::Playing;
    _playback_message.clear();
    if (!old_message_id.isEmpty() && old_message_id != _playing_message_id) {
        emit voiceChanged(old_message_id);
    }
    emit voiceChanged(_playing_message_id);
    return true;
} // togglePlayback：按稳定消息 ID 切换全客户端唯一一路语音播放

bool VoiceController::recognize(QString messageId, QByteArray content) {
    if (_speech_service == nullptr || _session_id.isEmpty()
        || messageId.isEmpty()) {
        return false;
    }
    auto& entry = _recognition_entries[messageId];
    if (entry.state == RecognitionState::Loading
        || entry.state == RecognitionState::Ready) {
        return true;
    }
    QString error;
    if (!validateVoiceContent(content, &error)) {
        entry.state = RecognitionState::Failed;
        entry.message = error;
        emit voiceChanged(messageId);
        return false;
    }
    entry.state = RecognitionState::Loading;
    entry.text.clear();
    entry.message = QStringLiteral("正在转文字…");
    const quint64 generation = _generation;
    const quint64 revision = ++entry.revision;
    emit voiceChanged(messageId);
    _speech_service->recognize(
        _session_id, std::move(content),
        [this, generation, revision, messageId](SpeechRecognitionResult result) {
            finishRecognition(generation, revision, messageId,
                              std::move(result));
        });
    return true;
} // recognize：按消息合并在途请求并提交可重试的手动模拟识别

VoiceController::DraftState VoiceController::draftState() const {
    return _draft_state;
} // draftState：返回当前会话录音草稿生命周期状态

QString VoiceController::draftMessage() const {
    return _draft_message;
} // draftMessage：返回录音、边界或设备失败反馈

QByteArray VoiceController::draftContent() const {
    return _draft_content;
} // draftContent：返回发送与试听使用的当前固定 PCM 草稿副本

VoiceController::PlaybackState VoiceController::playbackState(
    const QString& messageId) const {
    return messageId == _playing_message_id
        ? _playback_state : PlaybackState::Idle;
} // playbackState：按稳定消息 ID 返回单路播放状态

QString VoiceController::playbackMessage(const QString& messageId) const {
    return messageId == _playing_message_id ? _playback_message : QString{};
} // playbackMessage：返回指定语音的播放失败反馈

VoiceController::RecognitionState VoiceController::recognitionState(
    const QString& messageId) const {
    const auto entry = _recognition_entries.constFind(messageId);
    return entry == _recognition_entries.cend()
        ? RecognitionState::Idle : entry->state;
} // recognitionState：返回指定语音在当前账号内的识别状态

QString VoiceController::recognitionText(const QString& messageId) const {
    const auto entry = _recognition_entries.constFind(messageId);
    return entry == _recognition_entries.cend() ? QString{} : entry->text;
} // recognitionText：返回当前账号内存缓存的模拟识别文字

QString VoiceController::recognitionMessage(const QString& messageId) const {
    const auto entry = _recognition_entries.constFind(messageId);
    return entry == _recognition_entries.cend() ? QString{} : entry->message;
} // recognitionMessage：返回指定语音的识别进度或可重试错误

void VoiceController::finishRecording(bool reachedLimit) {
    if (_draft_state != DraftState::Recording || _audio_service == nullptr) {
        return;
    }
    AudioCaptureResult result = _audio_service->stopRecording();
    QString error;
    if (!result.isOk() || !validateVoiceContent(result.content, &error)) {
        failDraft(result.error.isEmpty() ? error : result.error);
        return;
    }
    _draft_content = std::move(result.content);
    _draft_state = DraftState::Ready;
    _draft_message = reachedLimit
        ? QStringLiteral("已达到 60 秒上限，草稿已停止：%1")
              .arg(formatVoiceDuration(_draft_content))
        : QStringLiteral("录音草稿：%1").arg(
              formatVoiceDuration(_draft_content));
    emit draftChanged();
} // finishRecording：停止录音并把合法 0.5～60 秒 PCM 转为可确认草稿

void VoiceController::failDraft(QString message) {
    if (_audio_service != nullptr) {
        _audio_service->cancelRecording();
    }
    _draft_state = DraftState::Failed;
    _draft_content.clear();
    _draft_message = message.isEmpty() ? QStringLiteral("录音失败")
                                       : std::move(message);
    emit draftChanged();
} // failDraft：丢弃无效录音并保留用户可见的恢复反馈

void VoiceController::finishRecognition(
    quint64 generation,
    quint64 revision,
    QString messageId,
    SpeechRecognitionResult result) {
    auto entry = _recognition_entries.find(messageId);
    if (generation != _generation || entry == _recognition_entries.end()
        || revision != entry->revision) {
        return;
    }
    if (!result.isOk()) {
        entry->state = RecognitionState::Failed;
        entry->text.clear();
        entry->message = result.error.message.isEmpty()
            ? QStringLiteral("转文字失败，右键重试")
            : result.error.message;
    } else {
        entry->state = RecognitionState::Ready;
        entry->text = std::move(result.text);
        entry->message.clear();
    }
    emit voiceChanged(messageId);
} // finishRecognition：拒绝旧账号和旧修订回调并缓存成功或可重试失败

void VoiceController::finishPlayback() {
    const QString message_id = _playing_message_id;
    const bool was_draft = _previewing_draft;
    _playing_message_id.clear();
    _previewing_draft = false;
    _playback_state = PlaybackState::Idle;
    _playback_message.clear();
    if (was_draft) {
        emit draftChanged();
    }
    if (!message_id.isEmpty()) {
        emit voiceChanged(message_id);
    }
} // finishPlayback：清除单路播放归属并刷新草稿或消息气泡

void VoiceController::failAudio(const QString& message) {
    if (_draft_state == DraftState::Recording) {
        failDraft(message);
        return;
    }
    const QString message_id = _playing_message_id;
    const bool was_draft = _previewing_draft;
    _playing_message_id.clear();
    _previewing_draft = false;
    _playback_state = PlaybackState::Failed;
    _playback_message = message;
    if (was_draft) {
        _draft_message = message;
        emit draftChanged();
    }
    if (!message_id.isEmpty()) {
        _playing_message_id = message_id;
        emit voiceChanged(message_id);
    }
} // failAudio：把输入或输出设备异常映射为草稿或指定消息的失败状态

} // namespace im::qt
