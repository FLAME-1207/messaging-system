#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace im::qt {

class AuthController;

class AuthPage final : public QWidget {
public:
    explicit AuthPage(AuthController* controller, QWidget* parent = nullptr);

private:
    void submit();
    void switchMode();
    void clearPasswords();
    void refresh();

    AuthController* _controller;
    QLabel* _title_label;
    QLineEdit* _nickname_edit;
    QLineEdit* _password_edit;
    QLabel* _confirmation_label;
    QLineEdit* _confirmation_edit;
    QLabel* _message_label;
    QPushButton* _submit_button;
    QPushButton* _switch_button;
};

} // namespace im::qt
