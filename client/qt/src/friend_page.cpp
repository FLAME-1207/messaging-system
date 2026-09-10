#include "im/qt/friend_page.h"

#include "im/qt/friend_controller.h"
#include "im/qt/friend_search_dialog.h"
#include "im/qt/user_detail_dialog.h"
#include "im/qt/user_list_model.h"

#include <QAbstractItemView>
#include <QColor>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QTabWidget>
#include <QVBoxLayout>

namespace im::qt {
namespace {

QPixmap PendingAvatar(const QByteArray& bytes) {
    QPixmap pixmap;
    if (!bytes.isEmpty() && pixmap.loadFromData(bytes)) {
        return pixmap.scaled(48, 48, Qt::KeepAspectRatioByExpanding,
                             Qt::SmoothTransformation);
    }
    pixmap = QPixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#e3eaf3")));
    painter.drawEllipse(pixmap.rect());
    painter.setPen(QColor(QStringLiteral("#52657a")));
    QFont font = painter.font();
    font.setPixelSize(20);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("人"));
    return pixmap;
} // PendingAvatar：解码申请人头像并在失败时绘制紧凑默认头像

void RefreshErrorStyle(QLabel* label, bool error) {
    if (label == nullptr) {
        return;
    }
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
} // RefreshErrorStyle：刷新状态标签的错误动态属性样式

} // namespace

FriendPage::FriendPage(FriendController* controller, QWidget* parent)
    : QWidget(parent),
      _controller(controller),
      _model(new UserListModel(this)) {
    setObjectName(QStringLiteral("friendPage"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(30, 28, 30, 28);
    root->setSpacing(14);
    auto* heading = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("好友"), this);
    title->setObjectName(QStringLiteral("friendPageTitle"));
    auto* subtitle = new QLabel(
        QStringLiteral("查看好友资料，或处理新的好友申请"), this);
    subtitle->setObjectName(QStringLiteral("friendPageSubtitle"));
    auto* search = new QPushButton(QStringLiteral("搜索新朋友"), this);
    search->setObjectName(QStringLiteral("friendSearchButton"));
    titles->addWidget(title);
    titles->addWidget(subtitle);
    heading->addLayout(titles);
    heading->addStretch();
    heading->addWidget(search);

    _event_status_label = new QLabel(this);
    _event_status_label->setObjectName(QStringLiteral("friendEventStatus"));
    _tabs = new QTabWidget(this);
    _tabs->setObjectName(QStringLiteral("friendTabs"));
    _tabs->addTab(createFriendListTab(), QStringLiteral("好友列表"));
    _tabs->addTab(createPendingTab(), QStringLiteral("新的朋友"));
    root->addLayout(heading);
    root->addWidget(_event_status_label);
    root->addWidget(_tabs, 1);

    connect(search, &QPushButton::clicked, this, &FriendPage::openSearch);
    if (_controller != nullptr) {
        connect(_controller, &FriendController::friendsChanged,
                this, &FriendPage::refreshFriends);
        connect(_controller,
                &FriendController::pendingApplicationsChanged,
                this, &FriendPage::refreshPendingApplications);
        connect(_controller, &FriendController::processStateChanged,
                this, [this](const QString&) {
                    refreshPendingApplications();
                }, Qt::QueuedConnection);
        connect(_controller, &FriendController::eventMessageChanged,
                this, &FriendPage::refreshEventMessage);
    }
    refreshFriends();
    refreshPendingApplications();
    refreshEventMessage();
} // FriendPage：创建 1A 常驻好友列表与新的朋友双视图

QWidget* FriendPage::createFriendListTab() {
    auto* tab = new QWidget(this);
    tab->setObjectName(QStringLiteral("friendListTab"));
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(8, 14, 8, 8);
    layout->setSpacing(10);
    _status_label = new QLabel(tab);
    _status_label->setObjectName(QStringLiteral("friendListStatus"));
    _retry_button = new QPushButton(QStringLiteral("重新加载"), tab);
    _retry_button->setObjectName(QStringLiteral("friendListRetryButton"));
    _friend_view = new QListView(tab);
    _friend_view->setObjectName(QStringLiteral("friendListView"));
    _friend_view->setModel(_model);
    _friend_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _friend_view->setSelectionMode(QAbstractItemView::SingleSelection);
    _friend_view->setIconSize(QSize(52, 52));
    _friend_view->setSpacing(8);
    layout->addWidget(_status_label);
    layout->addWidget(_retry_button, 0, Qt::AlignLeft);
    layout->addWidget(_friend_view, 1);
    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retryFriends();
        }
    });
    connect(_friend_view, &QListView::clicked,
            this, &FriendPage::openFriend);
    return tab;
} // createFriendListTab：创建好友快照、状态和重试组成的常驻视图

QWidget* FriendPage::createPendingTab() {
    auto* tab = new QWidget(this);
    tab->setObjectName(QStringLiteral("pendingFriendTab"));
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(8, 14, 8, 8);
    layout->setSpacing(10);
    _pending_status_label = new QLabel(tab);
    _pending_status_label->setObjectName(
        QStringLiteral("pendingFriendStatus"));
    _pending_retry_button = new QPushButton(
        QStringLiteral("重新加载"), tab);
    _pending_retry_button->setObjectName(
        QStringLiteral("pendingFriendRetryButton"));
    _pending_view = new QListWidget(tab);
    _pending_view->setObjectName(QStringLiteral("pendingApplicationList"));
    _pending_view->setSelectionMode(QAbstractItemView::NoSelection);
    _pending_view->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(_pending_status_label);
    layout->addWidget(_pending_retry_button, 0, Qt::AlignLeft);
    layout->addWidget(_pending_view, 1);
    connect(_pending_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retryPendingApplications();
        }
    });
    return tab;
} // createPendingTab：创建待处理申请、操作按钮和失败重试常驻视图

void FriendPage::refreshFriends() {
    if (_controller == nullptr) {
        _model->setUsers({});
        _status_label->setText(QStringLiteral("好友服务尚未接入"));
        _retry_button->hide();
        return;
    }
    _model->setUsers(_controller->friends());
    _status_label->setText(_controller->listMessage());
    const bool failed =
        _controller->listState() == FriendController::ListState::Failed;
    RefreshErrorStyle(_status_label, failed);
    _retry_button->setVisible(failed);
} // refreshFriends：把好友合并快照和加载四态同步到列表视图

void FriendPage::refreshPendingApplications() {
    if (_pending_view == nullptr || _pending_status_label == nullptr
        || _pending_retry_button == nullptr || _tabs == nullptr) {
        return;
    }
    _pending_view->clear();
    if (_controller == nullptr) {
        _pending_status_label->setText(QStringLiteral("好友服务尚未接入"));
        _pending_retry_button->hide();
        _tabs->setTabText(1, QStringLiteral("新的朋友"));
        return;
    }
    const auto& applications = _controller->pendingApplications();
    for (const auto& application : applications) {
        auto* item = new QListWidgetItem(_pending_view);
        item->setData(Qt::UserRole, application.eventId);
        auto* card = new QFrame(_pending_view);
        card->setObjectName(QStringLiteral("pendingApplicationCard"));
        auto* layout = new QGridLayout(card);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setHorizontalSpacing(12);
        layout->setVerticalSpacing(5);
        auto* avatar = new QLabel(card);
        avatar->setFixedSize(48, 48);
        avatar->setPixmap(PendingAvatar(application.sender.avatar));
        auto* nickname = new QLabel(application.sender.nickname, card);
        nickname->setObjectName(QStringLiteral("pendingApplicationNickname"));
        auto* detail = new QLabel(
            QStringLiteral("用户 ID：%1").arg(application.sender.userId), card);
        detail->setObjectName(QStringLiteral("pendingApplicationDetail"));
        auto* reject = new QPushButton(QStringLiteral("拒绝"), card);
        reject->setObjectName(QStringLiteral("pendingRejectButton"));
        auto* accept = new QPushButton(QStringLiteral("同意"), card);
        accept->setObjectName(QStringLiteral("pendingAcceptButton"));
        reject->setProperty("eventId", application.eventId);
        accept->setProperty("eventId", application.eventId);
        const auto state = _controller->processState(application.eventId);
        const bool busy = state == FriendController::MutationState::Submitting;
        reject->setEnabled(!busy);
        accept->setEnabled(!busy);
        if (busy) {
            accept->setText(QStringLiteral("处理中…"));
        }
        layout->addWidget(avatar, 0, 0, 2, 1);
        layout->addWidget(nickname, 0, 1);
        layout->addWidget(detail, 1, 1);
        layout->addWidget(reject, 0, 2, 2, 1);
        layout->addWidget(accept, 0, 3, 2, 1);
        layout->setColumnStretch(1, 1);
        connect(reject, &QPushButton::clicked, this,
                [this, event_id = application.eventId]() {
                    if (_controller != nullptr) {
                        _controller->processApplication(event_id, false);
                    }
                });
        connect(accept, &QPushButton::clicked, this,
                [this, event_id = application.eventId]() {
                    if (_controller != nullptr) {
                        _controller->processApplication(event_id, true);
                    }
                });
        item->setSizeHint(card->sizeHint());
        _pending_view->setItemWidget(item, card);
    }
    _pending_status_label->setText(_controller->pendingMessage());
    const bool failed =
        _controller->pendingState() == FriendController::ListState::Failed;
    RefreshErrorStyle(_pending_status_label, failed);
    _pending_retry_button->setVisible(failed);
    _tabs->setTabText(
        1, applications.isEmpty()
            ? QStringLiteral("新的朋友")
            : QStringLiteral("新的朋友 (%1)").arg(applications.size()));
} // refreshPendingApplications：重建申请卡片并同步计数、操作态和故障态

void FriendPage::refreshEventMessage() {
    if (_event_status_label == nullptr) {
        return;
    }
    const QString message = _controller == nullptr
        ? QString{} : _controller->eventMessage();
    _event_status_label->setText(message);
    _event_status_label->setVisible(!message.isEmpty());
} // refreshEventMessage：展示最近一次申请处理或删除的即时反馈

void FriendPage::openSearch() {
    if (_controller == nullptr) {
        return;
    }
    auto* dialog = new FriendSearchDialog(_controller, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->open();
} // openSearch：打开每次都会重置旧搜索提示的候选用户窗口

void FriendPage::openFriend(const QModelIndex& index) {
    const FriendUser* user = _model->userAt(index.row());
    if (user == nullptr) {
        return;
    }
    auto* dialog = new UserDetailDialog(_controller, *user, false, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->open();
} // openFriend：打开现有好友详情并提供明确删除入口

} // namespace im::qt
