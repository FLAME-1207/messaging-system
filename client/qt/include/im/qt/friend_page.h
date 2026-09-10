#pragma once

#include <QWidget>

class QLabel;
class QListView;
class QPushButton;

namespace im::qt {

class FriendController;
class UserListModel;

class FriendPage final : public QWidget {
    Q_OBJECT

public:
    explicit FriendPage(FriendController* controller,
                        QWidget* parent = nullptr);

private:
    void refreshFriends();
    void openSearch();
    void openFriend(const QModelIndex& index);

    FriendController* _controller;
    UserListModel* _model;
    QLabel* _status_label{};
    QPushButton* _retry_button{};
    QListView* _friend_view{};
};

} // namespace im::qt
