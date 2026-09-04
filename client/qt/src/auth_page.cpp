#include "im/qt/auth_page.h"

#include "im/qt/auth_controller.h"

#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QVBoxLayout>

namespace im::qt {

AuthPage::AuthPage(AuthController* controller, QWidget* parent)
    : QWidget(parent),
      _controller(controller),
      _title_label(new QLabel(this)),
      _nickname_edit(new QLineEdit(this)),
      _password_edit(new QLineEdit(this)),
      _confirmation_label(new QLabel(QStringLiteral("确认密码"), this)),
      _confirmation_edit(new QLineEdit(this)),
      _message_label(new QLabel(this)),
      _submit_button(new QPushButton(this)),
      _switch_button(new QPushButton(this)) {
    setObjectName(QStringLiteral("authPage"));

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(48, 36, 48, 36);
    outerLayout->addStretch();

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("authCard"));
    card->setMaximumWidth(440);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(36, 32, 36, 32);
    cardLayout->setSpacing(18);

    _title_label->setObjectName(QStringLiteral("authTitle"));
    _nickname_edit->setObjectName(QStringLiteral("nicknameEdit"));
    _password_edit->setObjectName(QStringLiteral("passwordEdit"));
    _confirmation_edit->setObjectName(QStringLiteral("confirmationEdit"));
    _message_label->setObjectName(QStringLiteral("authMessage"));
    _submit_button->setObjectName(QStringLiteral("authSubmitButton"));
    _switch_button->setObjectName(QStringLiteral("authSwitchButton"));

    _nickname_edit->setPlaceholderText(QStringLiteral("3～15 位用户名"));
    _nickname_edit->setMaxLength(15);
    _nickname_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-z0-9_-]{0,15}")),
        _nickname_edit));
    _password_edit->setPlaceholderText(QStringLiteral("6～15 位密码"));
    _password_edit->setMaxLength(15);
    _password_edit->setEchoMode(QLineEdit::Password);
    _password_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-z0-9]{0,15}")),
        _password_edit));
    _confirmation_edit->setPlaceholderText(QStringLiteral("再次输入密码"));
    _confirmation_edit->setMaxLength(15);
    _confirmation_edit->setEchoMode(QLineEdit::Password);
    _confirmation_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-z0-9]{0,15}")),
        _confirmation_edit));

    auto* formLayout = new QFormLayout;
    formLayout->setHorizontalSpacing(14);
    formLayout->setVerticalSpacing(14);
    formLayout->addRow(QStringLiteral("用户名"), _nickname_edit);
    formLayout->addRow(QStringLiteral("密码"), _password_edit);
    formLayout->addRow(_confirmation_label, _confirmation_edit);

    _message_label->setWordWrap(true);
    cardLayout->addWidget(_title_label);
    cardLayout->addLayout(formLayout);
    cardLayout->addWidget(_message_label);
    cardLayout->addWidget(_submit_button);
    cardLayout->addWidget(_switch_button);
    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();

    connect(_submit_button, &QPushButton::clicked, this, &AuthPage::submit);
    connect(_switch_button, &QPushButton::clicked, this, &AuthPage::switchMode);
    connect(_password_edit, &QLineEdit::returnPressed, this, &AuthPage::submit);
    connect(_confirmation_edit, &QLineEdit::returnPressed, this, &AuthPage::submit);
    if (_controller != nullptr) {
        connect(_controller, &AuthController::stateChanged,
                this, &AuthPage::refresh);
        connect(_controller, &AuthController::registrationSucceeded,
                this, &AuthPage::clearPasswords);
        connect(_controller, &AuthController::authenticated,
                this, &AuthPage::clearPasswords);
    }
    refresh();
} // AuthPage：创建登录注册共用表单并连接用户动作与控制器状态

void AuthPage::submit() {
    if (_controller != nullptr) {
        _controller->submit(_nickname_edit->text(),
                            _password_edit->text(),
                            _confirmation_edit->text());
    }
} // submit：把当前表单内容交给控制器校验和异步提交

void AuthPage::switchMode() {
    if (_controller != nullptr && !_controller->isBusy()) {
        _confirmation_edit->clear();
        _controller->toggleMode();
    }
} // switchMode：清理确认密码并请求控制器切换登录注册模式

void AuthPage::clearPasswords() {
    _password_edit->clear();
    _confirmation_edit->clear();
} // clearPasswords：注册成功后清除两个不应继续保留的密码输入框

void AuthPage::refresh() {
    const bool available = _controller != nullptr;
    const bool registerMode = available
        && _controller->mode() == AuthController::Mode::Register;
    const bool busy = available && _controller->isBusy();

    _title_label->setText(registerMode
        ? QStringLiteral("创建账号") : QStringLiteral("欢迎登录"));
    _submit_button->setText(registerMode
        ? QStringLiteral("注册") : QStringLiteral("登录"));
    _switch_button->setText(registerMode
        ? QStringLiteral("已有账号？返回登录")
        : QStringLiteral("没有账号？立即注册"));
    _confirmation_label->setVisible(registerMode);
    _confirmation_edit->setVisible(registerMode);
    _nickname_edit->setEnabled(available && !busy);
    _password_edit->setEnabled(available && !busy);
    _confirmation_edit->setEnabled(available && !busy);
    _submit_button->setEnabled(available && !busy);
    _switch_button->setEnabled(available && !busy);

    _message_label->setText(available ? _controller->message()
                                      : QStringLiteral("认证服务未初始化"));
    _message_label->setProperty(
        "error", !available || _controller->messageIsError());
    _message_label->style()->unpolish(_message_label);
    _message_label->style()->polish(_message_label);
} // refresh：根据模式、busy 和结果统一刷新表单可见性、按钮与提示

} // namespace im::qt
