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
    void switchMethod();
    void requestPhoneCode();
    void clearPasswords();
    void clearVerifyCode();
    void refresh();

    AuthController* _controller;
    QLabel* _title_label;
    QLabel* _nickname_label;
    QLineEdit* _nickname_edit;
    QLabel* _password_label;
    QLineEdit* _password_edit;
    QLabel* _confirmation_label;
    QLineEdit* _confirmation_edit;
    QLabel* _phone_label;
    QLineEdit* _phone_edit;
    QLabel* _verify_code_label;
    QLineEdit* _verify_code_edit;
    QPushButton* _phone_code_button;
    QLabel* _message_label;
    QPushButton* _submit_button;
    QPushButton* _switch_button;
    QPushButton* _method_button;
};

} // namespace im::qt
