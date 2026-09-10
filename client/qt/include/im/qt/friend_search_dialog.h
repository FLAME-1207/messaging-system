#pragma once

#include <QDialog>

class QLabel;
class QLineEdit;
class QListView;
class QPushButton;

namespace im::qt {

class FriendController;
class UserListModel;

class FriendSearchDialog final : public QDialog {
    Q_OBJECT

public:
    explicit FriendSearchDialog(FriendController* controller,
                                QWidget* parent = nullptr);

private:
    void refreshSearch();
    void openSelectedUser(const QModelIndex& index);

    FriendController* _controller;
    UserListModel* _model;
    QLineEdit* _search_edit{};
    QListView* _result_view{};
    QLabel* _status_label{};
    QPushButton* _retry_button{};
};

} // namespace im::qt
