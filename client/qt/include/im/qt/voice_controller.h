#pragma once

#include "im/qt/speech_service.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

namespace im::qt {

class AudioDeviceService;

class VoiceController final : public QObject {
    Q_OBJECT

public:
    enum class DraftState { Idle, Recording, Ready, Failed };
    enum class PlaybackState { Idle, Playing, Failed };
    enum class RecognitionState { Idle, Loading, Ready, Failed };

    VoiceController(AudioDeviceService* audioService,
                    SpeechService* speechService,
                    QObject* parent = nullptr);

    void start(QString sessionId);
    void clear();
    void bindChatSession(QString chatSessionId);
    bool toggleRecording();
    bool cancelDraft();
    bool previewDraft();
    void acceptDraft();
    bool togglePlayback(QString messageId, QByteArray content);
    bool recognize(QString messageId, QByteArray content);

    [[nodiscard]] DraftState draftState() const;
    [[nodiscard]] QString draftMessage() const;
    [[nodiscard]] QByteArray draftContent() const;
    [[nodiscard]] PlaybackState playbackState(const QString& messageId) const;
    [[nodiscard]] QString playbackMessage(const QString& messageId) const;
    [[nodiscard]] RecognitionState recognitionState(
        const QString& messageId) const;
    [[nodiscard]] QString recognitionText(const QString& messageId) const;
    [[nodiscard]] QString recognitionMessage(const QString& messageId) const;

signals:
    void draftChanged();
    void voiceChanged(const QString& messageId);

private:
    struct RecognitionEntry {
        RecognitionState state = RecognitionState::Idle;
        QString text;
        QString message;
        quint64 revision = 0;
    };

    void finishRecording(bool reachedLimit);
    void failDraft(QString message);
    void finishRecognition(quint64 generation,
                           quint64 revision,
                           QString messageId,
                           SpeechRecognitionResult result);
    void finishPlayback();
    void failAudio(const QString& message);

    AudioDeviceService* _audio_service;
    SpeechService* _speech_service;
    QString _session_id;
    QString _chat_session_id;
    quint64 _generation = 0;
    DraftState _draft_state = DraftState::Idle;
    QString _draft_message;
    QByteArray _draft_content;
    QString _playing_message_id;
    QString _playback_message;
    bool _previewing_draft = false;
    PlaybackState _playback_state = PlaybackState::Idle;
    QHash<QString, RecognitionEntry> _recognition_entries;
};

} // namespace im::qt
