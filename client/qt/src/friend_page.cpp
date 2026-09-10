#include "im/qt/friend_page.h"

#include "im/qt/friend_controller.h"
#include "im/qt/friend_search_dialog.h"
#include "im/qt/user_detail_dialog.h"
#include "im/qt/user_list_model.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace im::qt {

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
        QStringLiteral("查看好友资料，或搜索并发送新的好友申请"), this);
    subtitle->setObjectName(QStringLiteral("friendPageSubtitle"));
    auto* search = new QPushButton(QStringLiteral("搜索新朋友"), this);
    search->setObjectName(QStringLiteral("friendSearchButton"));
    titles->addWidget(title);
    titles->addWidget(subtitle);
    heading->addLayout(titles);
    heading->addStretch();
    heading->addWidget(search);

    _status_label = new QLabel(this);
    _status_label->setObjectName(QStringLiteral("friendListStatus"));
    _retry_button = new QPushButton(QStringLiteral("重新加载"), this);
    _retry_button->setObjectName(QStringLiteral("friendListRetryButton"));
    _friend_view = new QListView(this);
    _friend_view->setObjectName(QStringLiteral("friendListView"));
    _friend_view->setModel(_model);
    _friend_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _friend_view->setSelectionMode(QAbstractItemView::SingleSelection);
    _friend_view->setIconSize(QSize(52, 52));
    _friend_view->setSpacing(8);

    root->addLayout(heading);
    root->addWidget(_status_label);
    root->addWidget(_retry_button, 0, Qt::AlignLeft);
    root->addWidget(_friend_view, 1);

    connect(search, &QPushButton::clicked, this, &FriendPage::openSearch);
    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retryFriends();
        }
    });
    connect(_friend_view, &QListView::clicked,
            this, &FriendPage::openFriend);
    if (_controller != nullptr) {
        connect(_controller, &FriendController::friendsChanged,
                this, &FriendPage::refreshFriends);
    }
    refreshFriends();
} // FriendPage：创建基础好友标签页及列表、搜索和失败重试入口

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
    _status_label->setProperty("error", failed);
    _status_label->style()->unpolish(_status_label);
    _status_label->style()->polish(_status_label);
    _retry_button->setVisible(failed);
} // refreshFriends：把好友快照和加载四态同步到列表页面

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
} // openFriend：打开只读好友详情且不提前提供删除或会话功能

} // namespace im::qt
