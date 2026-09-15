#pragma once

#include "im/qt/message_service.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

namespace im::qt {

class SessionController;

class MessageController final : public QObject {
    Q_OBJECT

public:
    enum class LoadState { Idle, Loading, Ready, Failed };
    enum class SendState { Idle, Submitting, Syncing, Synced, Failed, Waiting };

    explicit MessageController(MessageService* service,
                               SessionController* sessionController,
                               QList<int> syncRetryDelays = {0, 250, 750, 1500},
                               QObject* parent = nullptr);

    [[nodiscard]] const QString& selectedSessionId() const;
    [[nodiscard]] LoadState loadState(const QString& sessionId) const;
    [[nodiscard]] QString loadMessage(const QString& sessionId) const;
    [[nodiscard]] QList<ChatMessage> visibleMessages(
        const QString& sessionId) const;
    [[nodiscard]] SendState sendState(const QString& sessionId) const;
    [[nodiscard]] QString sendMessage(const QString& sessionId) const;
    [[nodiscard]] bool canSend(const QString& sessionId) const;
    [[nodiscard]] bool hasPendingSend() const;

    void start(const QString& sessionId);
    void setCurrentUserId(QString userId);
    void clear();
    void selectSession(const QString& sessionId);
    void refreshRecent(const QString& sessionId);
    bool sendText(const QString& sessionId, QString text);
    bool sendImage(const QString& sessionId, QByteArray content);
    bool sendFile(const QString& sessionId,
                  QString fileName,
                  QByteArray content);
    bool sendSpeech(const QString& sessionId, QByteArray content);
    bool applyIncoming(ChatMessage message);
    void markVisible(const QString& sessionId);
    void reconcileSessions();

signals:
    void messagesChanged(const QString& sessionId);
    void sendStateChanged(const QString& sessionId);
    void draftAccepted(const QString& sessionId, const QString& text);
    void speechDraftAccepted(const QString& sessionId);
    void sessionRefreshRequested();

private:
    struct MessageOverlay {
        ChatMessage message;
        quint64 revision = 0;
    };
    struct SessionEntry {
        LoadState loadState = LoadState::Idle;
        QString loadMessage;
        QList<ChatMessage> messages;
        QHash<QString, MessageOverlay> eventOverlays;
        quint64 fetchRevision = 0;
        SendState sendState = SendState::Idle;
        QString sendMessage;
        quint64 sendRevision = 0;
        ChatMessageKind pendingKind = ChatMessageKind::Text;
        QString pendingText;
        QString pendingFileName;
        qint64 pendingFileSize = -1;
        QByteArray pendingDigest;
        QSet<QString> pendingBaselineIds;
        int nextSyncAttempt = 0;
        int unknownUnread = 0;
    };

    void requestRecent(const QString& sessionId,
                       bool showLoading,
                       quint64 sendRevision = 0,
                       bool continueSync = false);
    void completeRecent(quint64 generation,
                        quint64 fetchRevision,
                        quint64 baselineRevision,
                        QString sessionId,
                        quint64 sendRevision,
                        bool continueSync,
                        RecentMessagesResult result);
    void completeSend(quint64 generation,
                      quint64 sendRevision,
                      QString sessionId,
                      SendTextResult result);
    void scheduleNextSync(const QString& sessionId, quint64 sendRevision);
    [[nodiscard]] bool containsPendingAuthoritative(
        const SessionEntry& entry) const;
    static void beginPending(SessionEntry* entry,
                             ChatMessageKind kind,
                             QString text,
                             QString fileName,
                             const QByteArray& content);
    [[nodiscard]] static QByteArray digest(const QByteArray& content);
    [[nodiscard]] static bool insertUnique(QList<ChatMessage>* messages,
                                           ChatMessage message);
    static void sortMessages(QList<ChatMessage>* messages);
    [[nodiscard]] static const ChatMessage* latestMessage(
        const QList<ChatMessage>& messages);

    MessageService* _service;
    SessionController* _session_controller;
    QList<int> _sync_retry_delays;
    QString _session_id;
    QString _current_user_id;
    QString _selected_session_id;
    quint64 _generation = 0;
    quint64 _event_revision = 0;
    QHash<QString, SessionEntry> _entries;
};

} // namespace im::qt
