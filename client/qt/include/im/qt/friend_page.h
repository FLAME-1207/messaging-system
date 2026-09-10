#pragma once

#include <QWidget>

class QLabel;
class QListView;
class QListWidget;
class QPushButton;
class QTabWidget;

namespace im::qt {

class FriendController;
class UserListModel;

class FriendPage final : public QWidget {
    Q_OBJECT

public:
    explicit FriendPage(FriendController* controller,
                        QWidget* parent = nullptr);

private:
    QWidget* createFriendListTab();
    QWidget* createPendingTab();
    void refreshFriends();
    void refreshPendingApplications();
    void refreshEventMessage();
    void openSearch();
    void openFriend(const QModelIndex& index);

    FriendController* _controller;
    UserListModel* _model;
    QTabWidget* _tabs{};
    QLabel* _status_label{};
    QPushButton* _retry_button{};
    QListView* _friend_view{};
    QLabel* _pending_status_label{};
    QPushButton* _pending_retry_button{};
    QListWidget* _pending_view{};
    QLabel* _event_status_label{};
};

} // namespace im::qt
