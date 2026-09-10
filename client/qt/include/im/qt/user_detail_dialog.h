#pragma once

#include "im/qt/friend_service.h"

#include <QDialog>

class QLabel;
class QPushButton;

namespace im::qt {

class FriendController;

class UserDetailDialog final : public QDialog {
    Q_OBJECT

public:
    UserDetailDialog(FriendController* controller,
                     FriendUser user,
                     bool canApply,
                     QWidget* parent = nullptr);

private:
    void refreshApplication();
    void refreshRemoval();
    void confirmRemoval();

    FriendController* _controller;
    FriendUser _user;
    bool _can_apply;
    QLabel* _application_status{};
    QPushButton* _application_button{};
    QLabel* _removal_status{};
    QPushButton* _removal_button{};
};

} // namespace im::qt
