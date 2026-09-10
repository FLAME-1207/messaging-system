#include "im/qt/user_detail_dialog.h"

#include "im/qt/friend_controller.h"

#include <QColor>
#include <QGridLayout>
#include <QLabel>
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

    connect(_application_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->sendApplication(_user.userId);
        }
    });
    if (_controller != nullptr) {
        connect(_controller, &FriendController::applicationStateChanged,
                this, [this](const QString& userId) {
                    if (userId == _user.userId) {
                        refreshApplication();
                    }
                });
    }
    refreshApplication();
} // UserDetailDialog：展示课程用户资料并按服务器确认更新申请按钮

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

} // namespace im::qt
