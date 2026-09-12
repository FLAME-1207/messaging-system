#pragma once

#include "im/qt/session_service.h"

#include <QHash>
#include <QObject>
#include <QString>

namespace im::qt {

class SessionController final : public QObject {
    Q_OBJECT

public:
    enum class ListState { Idle, Loading, Ready, Failed };
    enum class CreateState { Idle, Submitting, Succeeded, Failed };
    enum class MemberState { Idle, Loading, Ready, Failed };

    explicit SessionController(SessionService* service,
                               QObject* parent = nullptr);

    [[nodiscard]] ListState listState() const;
    [[nodiscard]] const QString& listMessage() const;
    [[nodiscard]] const QList<ChatSessionSummary>& sessions() const;
    [[nodiscard]] const QString& selectedSessionId() const;
    [[nodiscard]] const ChatSessionSummary* selectedSession() const;
    [[nodiscard]] CreateState createState() const;
    [[nodiscard]] const QString& createMessage() const;
    [[nodiscard]] MemberState memberState(const QString& sessionId) const;
    [[nodiscard]] QString memberMessage(const QString& sessionId) const;
    [[nodiscard]] QList<FriendUser> members(const QString& sessionId) const;
    [[nodiscard]] const QString& eventMessage() const;
    [[nodiscard]] bool hasSession(const QString& sessionId) const;

    void start(const QString& sessionId);
    void retrySessions();
    void clear();
    void resetCreateState();
    bool selectSession(const QString& sessionId);
    void retryMembers(const QString& sessionId);
    bool createGroup(QString groupName,
                     QList<QString> selectedFriendIds,
                     QString currentUserId);
    bool applySessionCreated(ChatSessionSummary session);
    bool applyMessageActivity(const QString& sessionId,
                              QString messageId,
                              QString previewText,
                              qint64 timestamp,
                              int unreadDelta);
    bool clearUnread(const QString& sessionId);

signals:
    void sessionsChanged();
    void selectionChanged();
    void createStateChanged();
    void membersChanged(const QString& sessionId);
    void eventMessageChanged();

private:
    struct MemberEntry {
        MemberState state = MemberState::Idle;
        QString message;
        QList<FriendUser> users;
        quint64 revision = 0;
    };
    struct SessionOverlay {
        ChatSessionSummary session;
        quint64 revision = 0;
    };

    void loadSessions();
    void completeSessions(quint64 generation,
                          quint64 revision,
                          quint64 baselineRevision,
                          SessionListResult result);
    void loadMembers(const QString& sessionId);
    void completeMembers(quint64 generation,
                         quint64 revision,
                         QString sessionId,
                         SessionMemberResult result);
    void completeCreate(quint64 generation,
                        quint64 revision,
                        SessionCreateResult result);
    void upsertSession(ChatSessionSummary session, bool newestFirst);
    [[nodiscard]] int indexOfSession(const QString& sessionId) const;
    [[nodiscard]] static ChatSessionSummary mergeSession(
        ChatSessionSummary current,
        const ChatSessionSummary& incoming);
    [[nodiscard]] static bool isActivityNewer(
        qint64 timestamp,
        const QString& messageId,
        const ChatSessionSummary& session);
    void setEventMessage(QString message);

    SessionService* _service;
    QString _session_id;
    quint64 _generation = 0;
    quint64 _list_revision = 0;
    quint64 _create_revision = 0;
    ListState _list_state = ListState::Idle;
    QString _list_message;
    QList<ChatSessionSummary> _sessions;
    QString _selected_session_id;
    quint64 _state_revision = 0;
    QHash<QString, SessionOverlay> _session_additions;
    QList<QString> _session_addition_order;
    CreateState _create_state = CreateState::Idle;
    QString _create_message;
    QHash<QString, MemberEntry> _member_entries;
    QString _event_message;
    bool _reload_requested = false;
};

} // namespace im::qt
