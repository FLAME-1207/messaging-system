#pragma once

#include "im/qt/friend_service.h"

#include <QHash>
#include <QObject>
#include <QString>

class QTimer;

namespace im::qt {

class FriendController final : public QObject {
    Q_OBJECT

public:
    enum class ListState { Idle, Loading, Ready, Failed };
    enum class SearchState { Idle, Debouncing, Loading, Ready, Failed };
    enum class MutationState { Idle, Submitting, Succeeded, Failed };
    using ApplicationState = MutationState;

    explicit FriendController(FriendService* service,
                              QObject* parent = nullptr);

    [[nodiscard]] ListState listState() const;
    [[nodiscard]] const QString& listMessage() const;
    [[nodiscard]] const QList<FriendUser>& friends() const;
    [[nodiscard]] ListState pendingState() const;
    [[nodiscard]] const QString& pendingMessage() const;
    [[nodiscard]] const QList<PendingFriendApplication>&
        pendingApplications() const;
    [[nodiscard]] SearchState searchState() const;
    [[nodiscard]] const QString& searchMessage() const;
    [[nodiscard]] const QString& searchText() const;
    [[nodiscard]] const QList<FriendUser>& searchResults() const;
    [[nodiscard]] ApplicationState applicationState(
        const QString& userId) const;
    [[nodiscard]] QString applicationMessage(const QString& userId) const;
    [[nodiscard]] MutationState processState(const QString& eventId) const;
    [[nodiscard]] QString processMessage(const QString& eventId) const;
    [[nodiscard]] MutationState removalState(const QString& userId) const;
    [[nodiscard]] QString removalMessage(const QString& userId) const;
    [[nodiscard]] const QString& eventMessage() const;
    [[nodiscard]] bool isFriend(const QString& userId) const;

    void start(const QString& sessionId);
    void retryFriends();
    void retryPendingApplications();
    void clear();
    void clearSearch();
    void setSearchText(const QString& text);
    void searchNow();
    bool sendApplication(const QString& userId);
    bool processApplication(const QString& eventId, bool agree);
    bool removeFriend(const QString& userId);
    bool applyIncomingApplication(PendingFriendApplication application);
    bool applyApplicationProcessed(QString eventId,
                                   bool agree,
                                   FriendUser processor);
    bool applyFriendRemoved(const QString& userId);

signals:
    void friendsChanged();
    void pendingApplicationsChanged();
    void searchChanged();
    void applicationStateChanged(const QString& userId);
    void processStateChanged(const QString& eventId);
    void removalStateChanged(const QString& userId);
    void eventMessageChanged();

private:
    struct MutationFeedback {
        MutationState state = MutationState::Idle;
        QString message;
    };
    struct FriendOverlay {
        FriendUser user;
        quint64 revision = 0;
    };
    struct PendingOverlay {
        PendingFriendApplication application;
        quint64 revision = 0;
    };

    void loadFriends();
    void loadPendingApplications();
    void dispatchSearch(quint64 generation, QString key);
    void completeFriends(quint64 generation,
                         quint64 baselineRevision,
                         FriendListResult result);
    void completePendingApplications(
        quint64 generation,
        quint64 baselineRevision,
        PendingFriendListResult result);
    void completeSearch(quint64 generation,
                        QString key,
                        FriendListResult result);
    void completeApplication(quint64 accountGeneration,
                             QString userId,
                             FriendMutationResult result);
    void completeProcess(quint64 accountGeneration,
                         PendingFriendApplication application,
                         bool agree,
                         FriendMutationResult result);
    void completeRemoval(quint64 accountGeneration,
                         FriendUser user,
                         FriendMutationResult result);
    void upsertFriend(FriendUser user);
    void eraseFriend(const QString& userId);
    void upsertPending(PendingFriendApplication application);
    void erasePending(const QString& eventId);
    void setEventMessage(QString message);
    [[nodiscard]] const PendingFriendApplication* findPending(
        const QString& eventId) const;
    [[nodiscard]] const FriendUser* findFriend(
        const QString& userId) const;
    [[nodiscard]] bool isSearchCandidate(const QString& userId) const;

    FriendService* _service;
    QTimer* _search_timer;
    QString _session_id;
    ListState _list_state = ListState::Idle;
    QString _list_message;
    QList<FriendUser> _friends;
    quint64 _list_generation = 0;
    ListState _pending_state = ListState::Idle;
    QString _pending_message;
    QList<PendingFriendApplication> _pending_applications;
    quint64 _pending_generation = 0;
    SearchState _search_state = SearchState::Idle;
    QString _search_message;
    QString _search_text;
    QList<FriendUser> _search_results;
    quint64 _search_generation = 0;
    quint64 _account_generation = 0;
    quint64 _state_revision = 0;
    QHash<QString, MutationFeedback> _applications;
    QHash<QString, MutationFeedback> _processes;
    QHash<QString, MutationFeedback> _removals;
    QHash<QString, FriendOverlay> _friend_additions;
    QHash<QString, quint64> _friend_tombstones;
    QHash<QString, PendingOverlay> _pending_additions;
    QHash<QString, quint64> _pending_tombstones;
    QString _event_message;
};

} // namespace im::qt
