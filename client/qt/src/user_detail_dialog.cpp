#include "im/qt/user_detail_dialog.h"

#include "im/qt/friend_controller.h"

#include <QColor>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <utility>

namespace im::qt {
namespace {

QPixmap DetailAvatar(const QByteArray& bytes) {
    QPixmap pixmap;
    if (!bytes.isEmpty() && pixmap.loadFromData(bytes)) {
        return pixmap.scaled(96, 96, Qt::KeepAspectRatioByExpanding,
                             Qt::SmoothTransformation);
    }
    pixmap = QPixmap(96, 96);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#e3eaf3")));
    painter.drawEllipse(pixmap.rect());
    painter.setPen(QColor(QStringLiteral("#52657a")));
    QFont font = painter.font();
    font.setPixelSize(36);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("人"));
    return pixmap;
} // DetailAvatar：解码用户头像并在失败时绘制默认头像

} // namespace

UserDetailDialog::UserDetailDialog(FriendController* controller,
                                   FriendUser user,
                                   bool canApply,
                                   QWidget* parent)
    : QDialog(parent),
      _controller(controller),
      _user(std::move(user)),
      _can_apply(canApply) {
    setObjectName(QStringLiteral("userDetailDialog"));
    setWindowTitle(QStringLiteral("用户详情"));
    setMinimumWidth(440);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);
    auto* heading = new QLabel(QStringLiteral("用户详情"), this);
    heading->setObjectName(QStringLiteral("userDetailTitle"));
    root->addWidget(heading);

    auto* body = new QGridLayout;
    body->setHorizontalSpacing(18);
    body->setVerticalSpacing(12);
    auto* avatar = new QLabel(this);
    avatar->setObjectName(QStringLiteral("userDetailAvatar"));
    avatar->setFixedSize(96, 96);
    avatar->setPixmap(DetailAvatar(_user.avatar));
    body->addWidget(avatar, 0, 0, 4, 1, Qt::AlignTop);

    auto add_row = [body, this](int row, const QString& name,
                                const QString& value,
                                const QString& objectName) {
        auto* name_label = new QLabel(name, this);
        name_label->setObjectName(QStringLiteral("userDetailFieldName"));
        auto* value_label = new QLabel(value, this);
        value_label->setObjectName(objectName);
        value_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value_label->setWordWrap(true);
        body->addWidget(name_label, row, 1);
        body->addWidget(value_label, row, 2);
    }; // add_row：向用户详情网格加入名称和值标签

    add_row(0, QStringLiteral("昵称"), _user.nickname,
            QStringLiteral("userDetailNickname"));
    add_row(1, QStringLiteral("用户 ID"), _user.userId,
            QStringLiteral("userDetailUserId"));
    add_row(2, QStringLiteral("个性签名"),
            _user.description.isEmpty()
                ? QStringLiteral("暂无个性签名") : _user.description,
            QStringLiteral("userDetailDescription"));
    add_row(3, QStringLiteral("手机号"),
            _user.phone.isEmpty()
                ? QStringLiteral("未绑定手机号") : _user.phone,
            QStringLiteral("userDetailPhone"));
    body->setColumnStretch(2, 1);
    root->addLayout(body);

    _application_status = new QLabel(this);
    _application_status->setObjectName(
        QStringLiteral("friendApplicationStatus"));
    _application_button = new QPushButton(
        QStringLiteral("发送好友申请"), this);
    _application_button->setObjectName(
        QStringLiteral("friendApplicationButton"));
    root->addWidget(_application_status);
    root->addWidget(_application_button);
    _application_status->setVisible(_can_apply);
    _application_button->setVisible(_can_apply);

    _removal_status = new QLabel(this);
    _removal_status->setObjectName(QStringLiteral("friendRemovalStatus"));
    _removal_button = new QPushButton(QStringLiteral("删除好友"), this);
    _removal_button->setObjectName(QStringLiteral("friendRemoveButton"));
    root->addWidget(_removal_status);
    root->addWidget(_removal_button);
    _removal_status->setVisible(!_can_apply);
    _removal_button->setVisible(!_can_apply);

    connect(_application_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->sendApplication(_user.userId);
        }
    });
    connect(_removal_button, &QPushButton::clicked,
            this, &UserDetailDialog::confirmRemoval);
    if (_controller != nullptr) {
        connect(_controller, &FriendController::applicationStateChanged,
                this, [this](const QString& userId) {
                    if (userId == _user.userId) {
                        refreshApplication();
                    }
                });
        connect(_controller, &FriendController::removalStateChanged,
                this, [this](const QString& userId) {
                    if (userId == _user.userId) {
                        refreshRemoval();
                    }
                });
        connect(_controller, &FriendController::friendsChanged,
                this, [this]() {
                    if (!_can_apply
                        && !_controller->isFriend(_user.userId)) {
                        accept();
                    }
                });
    }
    refreshApplication();
    refreshRemoval();
} // UserDetailDialog：展示用户资料并区分申请与删除好友操作

void UserDetailDialog::refreshApplication() {
    if (!_can_apply || _application_button == nullptr
        || _application_status == nullptr) {
        return;
    }
    const auto state = _controller == nullptr
        ? FriendController::ApplicationState::Idle
        : _controller->applicationState(_user.userId);
    const QString message = _controller == nullptr
        ? QStringLiteral("好友服务尚未接入")
        : _controller->applicationMessage(_user.userId);
    _application_status->setText(message);
    _application_status->setProperty(
        "error", state == FriendController::ApplicationState::Failed);
    _application_status->style()->unpolish(_application_status);
    _application_status->style()->polish(_application_status);
    _application_button->setEnabled(
        _controller != nullptr
        && state != FriendController::ApplicationState::Submitting
        && state != FriendController::ApplicationState::Succeeded);
    _application_button->setText(
        state == FriendController::ApplicationState::Submitting
            ? QStringLiteral("正在发送…")
            : state == FriendController::ApplicationState::Succeeded
                ? QStringLiteral("申请已发送")
                : QStringLiteral("发送好友申请"));
} // refreshApplication：把当前候选用户的提交、成功和失败状态同步到详情页

void UserDetailDialog::refreshRemoval() {
    if (_can_apply || _removal_button == nullptr
        || _removal_status == nullptr) {
        return;
    }
    const auto state = _controller == nullptr
        ? FriendController::MutationState::Idle
        : _controller->removalState(_user.userId);
    _removal_status->setText(_controller == nullptr
        ? QStringLiteral("好友服务尚未接入")
        : _controller->removalMessage(_user.userId));
    _removal_status->setProperty(
        "error", state == FriendController::MutationState::Failed);
    _removal_status->style()->unpolish(_removal_status);
    _removal_status->style()->polish(_removal_status);
    _removal_button->setEnabled(
        _controller != nullptr
        && state != FriendController::MutationState::Submitting
        && state != FriendController::MutationState::Succeeded);
    _removal_button->setText(
        state == FriendController::MutationState::Submitting
            ? QStringLiteral("正在删除…") : QStringLiteral("删除好友"));
    if (state == FriendController::MutationState::Succeeded) {
        accept();
    }
} // refreshRemoval：同步删除好友的提交、失败与成功关闭状态

void UserDetailDialog::confirmRemoval() {
    if (_controller == nullptr
        || _controller->removalState(_user.userId)
            == FriendController::MutationState::Submitting) {
        return;
    }
    const auto answer = QMessageBox::question(
        this, QStringLiteral("删除好友"),
        QStringLiteral("确定删除好友“%1”吗？").arg(_user.nickname),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        _controller->removeFriend(_user.userId);
    }
} // confirmRemoval：二次确认后才向控制器提交删除好友请求

} // namespace im::qt
