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
    enum class ListState {
        Idle,
        Loading,
        Ready,
        Failed,
    };

    enum class SearchState {
        Idle,
        Debouncing,
        Loading,
        Ready,
        Failed,
    };

    enum class ApplicationState {
        Idle,
        Submitting,
        Succeeded,
        Failed,
    };

    explicit FriendController(FriendService* service,
                              QObject* parent = nullptr);

    [[nodiscard]] ListState listState() const;
    [[nodiscard]] const QString& listMessage() const;
    [[nodiscard]] const QList<FriendUser>& friends() const;
    [[nodiscard]] SearchState searchState() const;
    [[nodiscard]] const QString& searchMessage() const;
    [[nodiscard]] const QString& searchText() const;
    [[nodiscard]] const QList<FriendUser>& searchResults() const;
    [[nodiscard]] ApplicationState applicationState(
        const QString& userId) const;
    [[nodiscard]] QString applicationMessage(const QString& userId) const;
    [[nodiscard]] bool isFriend(const QString& userId) const;

    void start(const QString& sessionId);
    void retryFriends();
    void clear();
    void clearSearch();
    void setSearchText(const QString& text);
    void searchNow();
    bool sendApplication(const QString& userId);

signals:
    void friendsChanged();
    void searchChanged();
    void applicationStateChanged(const QString& userId);

private:
    struct ApplicationFeedback {
        ApplicationState state = ApplicationState::Idle;
        QString message;
    };

    void loadFriends();
    void dispatchSearch(quint64 generation, QString key);
    void completeFriends(quint64 generation, FriendListResult result);
    void completeSearch(quint64 generation,
                        QString key,
                        FriendListResult result);
    void completeApplication(quint64 accountGeneration,
                             QString userId,
                             FriendMutationResult result);
    [[nodiscard]] bool isSearchCandidate(const QString& userId) const;

    FriendService* _service;
    QTimer* _search_timer;
    QString _session_id;
    ListState _list_state = ListState::Idle;
    QString _list_message;
    QList<FriendUser> _friends;
    quint64 _list_generation = 0;
    SearchState _search_state = SearchState::Idle;
    QString _search_message;
    QString _search_text;
    QList<FriendUser> _search_results;
    quint64 _search_generation = 0;
    quint64 _account_generation = 0;
    QHash<QString, ApplicationFeedback> _applications;
};

} // namespace im::qt
