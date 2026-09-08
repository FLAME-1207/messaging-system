#include "im/qt/auth_page.h"

#include "im/qt/auth_controller.h"

#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QHBoxLayout>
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
      _nickname_label(new QLabel(QStringLiteral("用户名"), this)),
      _nickname_edit(new QLineEdit(this)),
      _password_label(new QLabel(QStringLiteral("密码"), this)),
      _password_edit(new QLineEdit(this)),
      _confirmation_label(new QLabel(QStringLiteral("确认密码"), this)),
      _confirmation_edit(new QLineEdit(this)),
      _phone_label(new QLabel(QStringLiteral("手机号"), this)),
      _phone_edit(new QLineEdit(this)),
      _verify_code_label(new QLabel(QStringLiteral("验证码"), this)),
      _verify_code_edit(new QLineEdit(this)),
      _phone_code_button(new QPushButton(this)),
      _message_label(new QLabel(this)),
      _submit_button(new QPushButton(this)),
      _switch_button(new QPushButton(this)),
      _method_button(new QPushButton(this)) {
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
    _phone_edit->setObjectName(QStringLiteral("phoneEdit"));
    _verify_code_edit->setObjectName(QStringLiteral("verifyCodeEdit"));
    _phone_code_button->setObjectName(QStringLiteral("phoneCodeButton"));
    _message_label->setObjectName(QStringLiteral("authMessage"));
    _submit_button->setObjectName(QStringLiteral("authSubmitButton"));
    _switch_button->setObjectName(QStringLiteral("authSwitchButton"));
    _method_button->setObjectName(QStringLiteral("authMethodButton"));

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
    _phone_edit->setPlaceholderText(QStringLiteral("11 位手机号"));
    _phone_edit->setMaxLength(11);
    _phone_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9]{0,11}")), _phone_edit));
    _verify_code_edit->setPlaceholderText(QStringLiteral("4 位验证码"));
    _verify_code_edit->setMaxLength(4);
    _verify_code_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9]{0,4}")),
        _verify_code_edit));

    auto* codeRow = new QWidget(this);
    codeRow->setObjectName(QStringLiteral("phoneCodeRow"));
    auto* codeLayout = new QHBoxLayout(codeRow);
    codeLayout->setContentsMargins(0, 0, 0, 0);
    codeLayout->setSpacing(8);
    codeLayout->addWidget(_verify_code_edit, 1);
    codeLayout->addWidget(_phone_code_button);

    auto* formLayout = new QFormLayout;
    formLayout->setHorizontalSpacing(14);
    formLayout->setVerticalSpacing(14);
    formLayout->addRow(_nickname_label, _nickname_edit);
    formLayout->addRow(_password_label, _password_edit);
    formLayout->addRow(_confirmation_label, _confirmation_edit);
    formLayout->addRow(_phone_label, _phone_edit);
    formLayout->addRow(_verify_code_label, codeRow);

    _message_label->setWordWrap(true);
    cardLayout->addWidget(_title_label);
    cardLayout->addLayout(formLayout);
    cardLayout->addWidget(_message_label);
    cardLayout->addWidget(_submit_button);
    cardLayout->addWidget(_switch_button);
    cardLayout->addWidget(_method_button);
    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();

    connect(_submit_button, &QPushButton::clicked, this, &AuthPage::submit);
    connect(_switch_button, &QPushButton::clicked, this, &AuthPage::switchMode);
    connect(_method_button, &QPushButton::clicked,
            this, &AuthPage::switchMethod);
    connect(_phone_code_button, &QPushButton::clicked,
            this, &AuthPage::requestPhoneCode);
    connect(_password_edit, &QLineEdit::returnPressed, this, &AuthPage::submit);
    connect(_confirmation_edit, &QLineEdit::returnPressed, this, &AuthPage::submit);
    connect(_verify_code_edit, &QLineEdit::returnPressed,
            this, &AuthPage::submit);
    connect(_phone_edit, &QLineEdit::textChanged, this,
            [this](const QString& phone) {
                if (_controller != nullptr) {
                    _controller->updatePhoneNumber(phone);
                }
            }); // textChanged：把手机号编辑同步给控制器以便立即作废旧凭证
    if (_controller != nullptr) {
        connect(_controller, &AuthController::stateChanged,
                this, &AuthPage::refresh);
        connect(_controller, &AuthController::registrationSucceeded,
                this, &AuthPage::clearPasswords);
        connect(_controller, &AuthController::registrationSucceeded,
                this, &AuthPage::clearVerifyCode);
        connect(_controller, &AuthController::authenticated,
                this, &AuthPage::clearPasswords);
        connect(_controller, &AuthController::authenticated,
                this, &AuthPage::clearVerifyCode);
    }
    refresh();
} // AuthPage：创建登录注册共用表单并连接用户动作与控制器状态

void AuthPage::submit() {
    if (_controller != nullptr) {
        if (_controller->method() == AuthController::Method::Phone) {
            _controller->submitPhone(
                _phone_edit->text(), _verify_code_edit->text());
        } else {
            _controller->submit(_nickname_edit->text(),
                                _password_edit->text(),
                                _confirmation_edit->text());
        }
    }
} // submit：把当前表单内容交给控制器校验和异步提交

void AuthPage::switchMode() {
    if (_controller != nullptr && !_controller->isBusy()) {
        _confirmation_edit->clear();
        _controller->toggleMode();
    }
} // switchMode：清理确认密码并请求控制器切换登录注册模式

void AuthPage::switchMethod() {
    if (_controller != nullptr && !_controller->isBusy()) {
        _verify_code_edit->clear();
        _controller->toggleMethod();
    }
} // switchMethod：清除明文验证码并请求控制器切换用户名与手机号方式

void AuthPage::requestPhoneCode() {
    if (_controller != nullptr) {
        _controller->requestPhoneCode(_phone_edit->text());
    }
} // requestPhoneCode：把当前手机号交给控制器申请验证码凭证

void AuthPage::clearPasswords() {
    _password_edit->clear();
    _confirmation_edit->clear();
} // clearPasswords：注册成功后清除两个不应继续保留的密码输入框

void AuthPage::clearVerifyCode() {
    _verify_code_edit->clear();
} // clearVerifyCode：认证成功后清除不应继续保留的明文验证码

void AuthPage::refresh() {
    const bool available = _controller != nullptr;
    const bool registerMode = available
        && _controller->mode() == AuthController::Mode::Register;
    const bool phoneMethod = available
        && _controller->method() == AuthController::Method::Phone;
    const bool busy = available && _controller->isBusy();

    _title_label->setText(registerMode ? QStringLiteral("创建账号")
                                       : QStringLiteral("欢迎登录"));
    _submit_button->setText(registerMode
        ? QStringLiteral("注册") : QStringLiteral("登录"));
    _switch_button->setText(registerMode
        ? QStringLiteral("已有账号？返回登录")
        : QStringLiteral("没有账号？立即注册"));
    _method_button->setText(phoneMethod
        ? QStringLiteral("使用用户名认证")
        : QStringLiteral("使用手机号认证"));
    _nickname_label->setVisible(!phoneMethod);
    _nickname_edit->setVisible(!phoneMethod);
    _password_label->setVisible(!phoneMethod);
    _password_edit->setVisible(!phoneMethod);
    _confirmation_label->setVisible(!phoneMethod && registerMode);
    _confirmation_edit->setVisible(!phoneMethod && registerMode);
    _phone_label->setVisible(phoneMethod);
    _phone_edit->setVisible(phoneMethod);
    _verify_code_label->setVisible(phoneMethod);
    _verify_code_edit->parentWidget()->setVisible(phoneMethod);
    _nickname_edit->setEnabled(available && !busy && !phoneMethod);
    _password_edit->setEnabled(available && !busy && !phoneMethod);
    _confirmation_edit->setEnabled(
        available && !busy && !phoneMethod && registerMode);
    _phone_edit->setEnabled(available && !busy && phoneMethod);
    _verify_code_edit->setEnabled(available && !busy && phoneMethod);
    const int cooldown = available ? _controller->phoneCodeCooldown() : 0;
    _phone_code_button->setText(cooldown > 0
        ? QStringLiteral("%1 秒").arg(cooldown)
        : _controller != nullptr && _controller->isRequestingPhoneCode()
            ? QStringLiteral("发送中……") : QStringLiteral("获取验证码"));
    _phone_code_button->setEnabled(
        available && phoneMethod && !busy && cooldown == 0);
    _submit_button->setEnabled(available && !busy);
    _switch_button->setEnabled(available && !busy);
    _method_button->setEnabled(available && !busy);

    _message_label->setText(available ? _controller->message()
                                      : QStringLiteral("认证服务未初始化"));
    _message_label->setProperty(
        "error", !available || _controller->messageIsError());
    _message_label->style()->unpolish(_message_label);
    _message_label->style()->polish(_message_label);
} // refresh：根据认证方式、模式、请求状态和冷却统一刷新表单

} // namespace im::qt
