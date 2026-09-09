#include "im/qt/profile_edit_dialog.h"

#include "im/qt/profile_controller.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {

constexpr qint64 kMaximumAvatarBytes = 2 * 1024 * 1024;

void SetMessageStyle(QLabel* label, bool error) {
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
} // SetMessageStyle：刷新资料编辑提示标签的成功或错误动态样式

} // namespace

namespace im::qt {

ProfileEditDialog::ProfileEditDialog(ProfileController* controller,
                                     QWidget* parent)
    : QDialog(parent),
      _controller(controller) {
    setObjectName(QStringLiteral("profileEditDialog"));
    setWindowTitle(QStringLiteral("编辑个人资料"));
    setModal(true);
    setMinimumWidth(560);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(14);
    auto* title = new QLabel(QStringLiteral("编辑个人资料"), this);
    title->setObjectName(QStringLiteral("profileEditTitle"));
    root->addWidget(title);

    const UserProfile profile = controller != nullptr
        ? controller->profile() : UserProfile{};

    auto* textGroup = new QGroupBox(QStringLiteral("公开资料"), this);
    textGroup->setObjectName(QStringLiteral("profileEditGroup"));
    auto* textLayout = new QFormLayout(textGroup);
    _nickname_edit = new QLineEdit(profile.nickname, textGroup);
    _nickname_edit->setObjectName(QStringLiteral("profileNicknameEdit"));
    _nickname_edit->setMaxLength(15);
    _nickname_button = new QPushButton(QStringLiteral("保存昵称"), textGroup);
    _nickname_button->setObjectName(QStringLiteral("profileNicknameButton"));
    auto* nicknameRow = new QHBoxLayout;
    nicknameRow->addWidget(_nickname_edit, 1);
    nicknameRow->addWidget(_nickname_button);
    textLayout->addRow(QStringLiteral("昵称"), nicknameRow);
    _nickname_status = new QLabel(textGroup);
    _nickname_status->setObjectName(QStringLiteral("profileNicknameStatus"));
    textLayout->addRow(QString{}, _nickname_status);

    _description_edit = new QTextEdit(profile.description, textGroup);
    _description_edit->setObjectName(QStringLiteral("profileDescriptionEdit"));
    _description_edit->setAcceptRichText(false);
    _description_edit->setFixedHeight(72);
    _description_button = new QPushButton(
        QStringLiteral("保存签名"), textGroup);
    _description_button->setObjectName(
        QStringLiteral("profileDescriptionButton"));
    textLayout->addRow(QStringLiteral("个性签名"), _description_edit);
    textLayout->addRow(QString{}, _description_button);
    _description_status = new QLabel(textGroup);
    _description_status->setObjectName(
        QStringLiteral("profileDescriptionStatus"));
    textLayout->addRow(QString{}, _description_status);
    root->addWidget(textGroup);

    auto* avatarGroup = new QGroupBox(QStringLiteral("头像"), this);
    avatarGroup->setObjectName(QStringLiteral("profileEditGroup"));
    auto* avatarLayout = new QHBoxLayout(avatarGroup);
    _avatar_preview = new QLabel(QStringLiteral("选择图片后预览"), avatarGroup);
    _avatar_preview->setObjectName(QStringLiteral("profileAvatarPreview"));
    _avatar_preview->setAlignment(Qt::AlignCenter);
    _avatar_preview->setFixedSize(96, 96);
    QPixmap currentAvatar;
    if (!profile.avatar.isEmpty() && currentAvatar.loadFromData(profile.avatar)) {
        _avatar_preview->setPixmap(currentAvatar.scaled(
            96, 96, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    }
    auto* avatarActions = new QVBoxLayout;
    _avatar_select_button = new QPushButton(
        QStringLiteral("选择 PNG/JPG"), avatarGroup);
    _avatar_select_button->setObjectName(
        QStringLiteral("profileAvatarSelectButton"));
    _avatar_upload_button = new QPushButton(
        QStringLiteral("上传头像"), avatarGroup);
    _avatar_upload_button->setObjectName(
        QStringLiteral("profileAvatarUploadButton"));
    _avatar_status = new QLabel(
        QStringLiteral("原始文件需可解码且不超过 2 MiB"), avatarGroup);
    _avatar_status->setObjectName(QStringLiteral("profileAvatarStatus"));
    _avatar_status->setWordWrap(true);
    avatarActions->addWidget(_avatar_select_button);
    avatarActions->addWidget(_avatar_upload_button);
    avatarActions->addWidget(_avatar_status);
    avatarActions->addStretch();
    avatarLayout->addWidget(_avatar_preview);
    avatarLayout->addLayout(avatarActions, 1);
    root->addWidget(avatarGroup);

    auto* phoneGroup = new QGroupBox(QStringLiteral("换绑手机号"), this);
    phoneGroup->setObjectName(QStringLiteral("profileEditGroup"));
    auto* phoneLayout = new QFormLayout(phoneGroup);
    _phone_edit = new QLineEdit(profile.phone, phoneGroup);
    _phone_edit->setObjectName(QStringLiteral("profilePhoneEdit"));
    _phone_edit->setMaxLength(11);
    _phone_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9]{0,11}")), _phone_edit));
    auto* codeRow = new QHBoxLayout;
    _verify_code_edit = new QLineEdit(phoneGroup);
    _verify_code_edit->setObjectName(QStringLiteral("profileVerifyCodeEdit"));
    _verify_code_edit->setMaxLength(4);
    _verify_code_edit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9]{0,4}")),
        _verify_code_edit));
    _phone_code_button = new QPushButton(
        QStringLiteral("获取验证码"), phoneGroup);
    _phone_code_button->setObjectName(
        QStringLiteral("profilePhoneCodeButton"));
    codeRow->addWidget(_verify_code_edit, 1);
    codeRow->addWidget(_phone_code_button);
    _phone_button = new QPushButton(QStringLiteral("确认换绑"), phoneGroup);
    _phone_button->setObjectName(QStringLiteral("profilePhoneButton"));
    _phone_status = new QLabel(phoneGroup);
    _phone_status->setObjectName(QStringLiteral("profilePhoneStatus"));
    phoneLayout->addRow(QStringLiteral("新手机号"), _phone_edit);
    phoneLayout->addRow(QStringLiteral("验证码"), codeRow);
    phoneLayout->addRow(QString{}, _phone_button);
    phoneLayout->addRow(QString{}, _phone_status);
    root->addWidget(phoneGroup);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Close, Qt::Horizontal, this);
    buttons->setObjectName(QStringLiteral("profileDialogButtons"));
    connect(buttons, &QDialogButtonBox::rejected,
            this, &QDialog::reject);
    root->addWidget(buttons);

    connect(_nickname_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _has_local_edit_action = true;
            _controller->submitNickname(_nickname_edit->text());
        }
    }); // clicked：把昵称输入交给资料控制器校验和提交
    connect(_description_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _has_local_edit_action = true;
            _controller->submitDescription(_description_edit->toPlainText());
        }
    }); // clicked：把允许为空的纯文本签名交给资料控制器提交
    connect(_avatar_select_button, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("选择头像"), QString{},
            QStringLiteral("图片 (*.png *.jpg *.jpeg)"));
        if (!path.isEmpty()) {
            loadAvatarFile(path);
        }
    }); // clicked：打开本地图片选择器并使用统一加载门禁生成预览
    connect(_avatar_upload_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _has_local_edit_action = true;
            _avatar_submission_pending = true;
            _controller->submitAvatar(_avatar_bytes);
        }
    }); // clicked：把已校验的原始头像字节交给资料控制器上传
    connect(_phone_edit, &QLineEdit::textChanged,
            this, [this](const QString& phone) {
                if (_controller != nullptr) {
                    _controller->updatePhoneNumber(phone);
                }
            }); // textChanged：手机号变化时立即作废不匹配的本地验证码凭证
    connect(_phone_code_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _has_local_edit_action = true;
            _controller->requestPhoneCode(_phone_edit->text());
        }
    }); // clicked：为当前输入手机号请求换绑验证码
    connect(_phone_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _has_local_edit_action = true;
            _controller->submitPhone(
                _phone_edit->text(), _verify_code_edit->text());
        }
    }); // clicked：提交新手机号和用户输入的四位验证码
    if (_controller != nullptr) {
        connect(_controller, &ProfileController::editStateChanged,
                this, &ProfileEditDialog::refreshUi);
    }
    refreshUi();
} // ProfileEditDialog：创建四个字段分区并连接可测试的资料编辑交互

bool ProfileEditDialog::loadAvatarFile(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        _avatar_bytes.clear();
        showLocalAvatarMessage(QStringLiteral("无法读取所选头像文件"), true);
        return false;
    }
    if (file.size() <= 0 || file.size() > kMaximumAvatarBytes) {
        _avatar_bytes.clear();
        showLocalAvatarMessage(
            QStringLiteral("头像必须非空且不超过 2 MiB"), true);
        return false;
    }

    QByteArray bytes = file.readAll();
    QPixmap preview;
    if (bytes.isEmpty() || !preview.loadFromData(bytes)) {
        _avatar_bytes.clear();
        showLocalAvatarMessage(QStringLiteral("所选文件不是可解码图片"), true);
        return false;
    }

    _avatar_bytes = std::move(bytes);
    _avatar_submission_pending = false;
    _avatar_preview->setPixmap(preview.scaled(
        96, 96, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    refreshUi();
    showLocalAvatarMessage(
        QStringLiteral("已选择 %1（%2 KiB），确认后才会上传")
            .arg(QFileInfo(path).fileName())
            .arg((_avatar_bytes.size() + 1023) / 1024),
        false);
    return true;
} // loadAvatarFile：读取非空且不超过 2 MiB 的可解码图片并保存原始字节预览

void ProfileEditDialog::refreshUi() {
    const bool available = _controller != nullptr
        && _controller->state() == ProfileController::State::Ready;
    const bool busy = available && _controller->isEditBusy();
    const auto operation = available
        ? _controller->editOperation()
        : ProfileController::EditOperation::None;
    _nickname_edit->setEnabled(
        !busy || operation != ProfileController::EditOperation::Nickname);
    _description_edit->setEnabled(
        !busy || operation != ProfileController::EditOperation::Description);
    const bool phoneBusy = busy
        && (operation == ProfileController::EditOperation::PhoneCode
            || operation == ProfileController::EditOperation::Phone);
    _phone_edit->setEnabled(!phoneBusy);
    _verify_code_edit->setEnabled(!phoneBusy);
    _nickname_button->setEnabled(available && !busy);
    _description_button->setEnabled(available && !busy);
    _avatar_select_button->setEnabled(available && !busy);
    _avatar_upload_button->setEnabled(
        available && !busy && !_avatar_bytes.isEmpty());
    _phone_button->setEnabled(available && !busy);
    _phone_code_button->setEnabled(
        available && !busy && _controller->phoneCodeCooldown() == 0);
    _phone_code_button->setText(
        available && _controller->phoneCodeCooldown() > 0
            ? QStringLiteral("%1 秒").arg(_controller->phoneCodeCooldown())
            : QStringLiteral("获取验证码"));

    _nickname_status->clear();
    _description_status->clear();
    _phone_status->clear();
    if (_controller == nullptr
        || !_has_local_edit_action
        || _controller->editOperation() == ProfileController::EditOperation::None) {
        return;
    }
    QLabel* target = nullptr;
    switch (_controller->editOperation()) {
    case ProfileController::EditOperation::Nickname:
        target = _nickname_status;
        break;
    case ProfileController::EditOperation::Description:
        target = _description_status;
        break;
    case ProfileController::EditOperation::Avatar:
        target = _avatar_status;
        break;
    case ProfileController::EditOperation::PhoneCode:
    case ProfileController::EditOperation::Phone:
        target = _phone_status;
        break;
    case ProfileController::EditOperation::None:
        break;
    }
    if (target != nullptr) {
        target->setText(_controller->editMessage());
        SetMessageStyle(target, _controller->editMessageIsError());
    }
    if (_controller->editOperation() == ProfileController::EditOperation::Avatar
        && _controller->editState() == ProfileController::EditState::Succeeded
        && _avatar_submission_pending) {
        _avatar_bytes.clear();
        _avatar_submission_pending = false;
        _avatar_upload_button->setEnabled(false);
    } else if (_controller->editOperation()
                   == ProfileController::EditOperation::Avatar
               && _controller->editState()
                   == ProfileController::EditState::Failed) {
        _avatar_submission_pending = false;
    }
    if (_controller->editOperation() == ProfileController::EditOperation::Phone
        && _controller->editState() == ProfileController::EditState::Succeeded) {
        _verify_code_edit->clear();
    }
} // refreshUi：按独立编辑状态更新按钮、倒计时和对应字段提示

void ProfileEditDialog::showLocalAvatarMessage(QString message, bool error) {
    _avatar_status->setText(std::move(message));
    SetMessageStyle(_avatar_status, error);
    _avatar_upload_button->setEnabled(
        _controller != nullptr && !_controller->isEditBusy()
        && !_avatar_bytes.isEmpty());
} // showLocalAvatarMessage：展示文件选择阶段的头像校验结果并同步上传入口

} // namespace im::qt
