#pragma once

#include "im/qt/friend_service.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace im::qt {

class SessionController;

class CreateGroupDialog final : public QDialog {
    Q_OBJECT

public:
    CreateGroupDialog(SessionController* controller,
                      QList<FriendUser> friends,
                      QString currentUserId,
                      QWidget* parent = nullptr);

private:
    void submit();
    void refreshState();
    [[nodiscard]] QList<QString> selectedFriendIds() const;

    SessionController* _controller;
    QString _current_user_id;
    QLineEdit* _name_edit;
    QListWidget* _member_list;
    QLabel* _status_label;
    QPushButton* _submit_button;
};

} // namespace im::qt
