#include "im/qt/session_page.h"

#include "im/qt/chat_session_list_model.h"
#include "im/qt/create_group_dialog.h"
#include "im/qt/friend_controller.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyle>
#include <QVBoxLayout>

namespace im::qt {
namespace {

void RefreshStateStyle(QLabel* label, bool error) {
    if (label == nullptr) {
        return;
    }
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
} // RefreshStateStyle：刷新会话页状态文本的错误动态样式

} // namespace

SessionPage::SessionPage(SessionController* controller,
                         FriendController* friendController,
                         ProfileController* profileController,
                         QWidget* parent)
    : QWidget(parent),
      _controller(controller),
      _friend_controller(friendController),
      _profile_controller(profileController),
      _model(new ChatSessionListModel(this)),
      _status_label(new QLabel(this)),
      _event_label(new QLabel(this)),
      _retry_button(new QPushButton(QStringLiteral("刷新会话"), this)),
      _create_button(new QPushButton(QStringLiteral("创建群聊"), this)),
      _session_view(new QListView(this)),
      _detail_title(new QLabel(this)),
      _detail_kind(new QLabel(this)),
      _detail_id(new QLabel(this)),
      _detail_peer(new QLabel(this)),
      _member_status(new QLabel(this)),
      _member_retry_button(new QPushButton(QStringLiteral("重试成员"), this)),
      _member_list(new QListWidget(this)) {
    setObjectName(QStringLiteral("sessionPage"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(12);
    auto* heading = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("会话"), this);
    title->setObjectName(QStringLiteral("sessionPageTitle"));
    auto* subtitle = new QLabel(
        QStringLiteral("查看单聊、群聊与会话成员"), this);
    subtitle->setObjectName(QStringLiteral("sessionPageSubtitle"));
    titles->addWidget(title);
    titles->addWidget(subtitle);
    heading->addLayout(titles);
    heading->addStretch();
    _retry_button->setObjectName(QStringLiteral("sessionRetryButton"));
    _create_button->setObjectName(QStringLiteral("createGroupEntryButton"));
    heading->addWidget(_retry_button);
    heading->addWidget(_create_button);

    _status_label->setObjectName(QStringLiteral("sessionListStatus"));
    _event_label->setObjectName(QStringLiteral("sessionEventStatus"));
    _event_label->setWordWrap(true);

    auto* body = new QFrame(this);
    body->setObjectName(QStringLiteral("sessionWorkspace"));
    auto* body_layout = new QHBoxLayout(body);
    body_layout->setContentsMargins(0, 0, 0, 0);
    body_layout->setSpacing(14);
    _session_view->setObjectName(QStringLiteral("chatSessionList"));
    _session_view->setModel(_model);
    _session_view->setMinimumWidth(260);
    _session_view->setMaximumWidth(340);
    _session_view->setIconSize(QSize(52, 52));
    _session_view->setSpacing(8);
    _session_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    _session_view->setSelectionMode(QAbstractItemView::SingleSelection);

    auto* detail = new QFrame(body);
    detail->setObjectName(QStringLiteral("sessionDetail"));
    auto* detail_layout = new QVBoxLayout(detail);
    detail_layout->setContentsMargins(24, 22, 24, 22);
    detail_layout->setSpacing(10);
    _detail_title->setObjectName(QStringLiteral("sessionDetailTitle"));
    _detail_kind->setObjectName(QStringLiteral("sessionDetailKind"));
    _detail_id->setObjectName(QStringLiteral("sessionDetailId"));
    _detail_id->setTextInteractionFlags(Qt::TextSelectableByMouse);
    _detail_peer->setObjectName(QStringLiteral("sessionDetailPeer"));
    _detail_peer->setTextInteractionFlags(Qt::TextSelectableByMouse);
    _member_status->setObjectName(QStringLiteral("sessionMemberStatus"));
    _member_retry_button->setObjectName(
        QStringLiteral("sessionMemberRetryButton"));
    _member_list->setObjectName(QStringLiteral("sessionMemberList"));
    _member_list->setSelectionMode(QAbstractItemView::NoSelection);
    detail_layout->addWidget(_detail_title);
    detail_layout->addWidget(_detail_kind);
    detail_layout->addWidget(_detail_id);
    detail_layout->addWidget(_detail_peer);
    detail_layout->addSpacing(8);
    detail_layout->addWidget(_member_status);
    detail_layout->addWidget(_member_retry_button, 0, Qt::AlignLeft);
    detail_layout->addWidget(_member_list, 1);
    body_layout->addWidget(_session_view);
    body_layout->addWidget(detail, 1);

    root->addLayout(heading);
    root->addWidget(_event_label);
    root->addWidget(_status_label);
    root->addWidget(body, 1);

    connect(_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retrySessions();
        }
    });
    connect(_create_button, &QPushButton::clicked,
            this, &SessionPage::openCreateGroup);
    connect(_session_view, &QListView::clicked, this,
            [this](const QModelIndex& index) {
                const auto* session = _model->sessionAt(index.row());
                if (_controller != nullptr && session != nullptr) {
                    _controller->selectSession(session->sessionId);
                }
            });
    connect(_member_retry_button, &QPushButton::clicked, this, [this]() {
        if (_controller != nullptr) {
            _controller->retryMembers(_controller->selectedSessionId());
        }
    });
    if (_controller != nullptr) {
        connect(_controller, &SessionController::sessionsChanged,
                this, &SessionPage::refreshSessions);
        connect(_controller, &SessionController::selectionChanged,
                this, &SessionPage::refreshSelection);
        connect(_controller, &SessionController::membersChanged,
                this, &SessionPage::refreshMembers);
        connect(_controller, &SessionController::createStateChanged,
                this, &SessionPage::refreshCreateAvailability);
        connect(_controller, &SessionController::eventMessageChanged,
                this, &SessionPage::refreshSessions);
    }
    if (_friend_controller != nullptr) {
        connect(_friend_controller, &FriendController::friendsChanged,
                this, &SessionPage::refreshCreateAvailability);
    }
    if (_profile_controller != nullptr) {
        connect(_profile_controller, &ProfileController::stateChanged,
                this, &SessionPage::refreshCreateAvailability);
    }
    refreshSessions();
    refreshSelection();
    refreshCreateAvailability();
} // SessionPage：按 1A 创建会话列表与常驻详情双栏页

void SessionPage::refreshSessions() {
    const QString selected_id = _controller == nullptr
        ? QString{} : _controller->selectedSessionId();
    _model->setSessions(_controller == nullptr
        ? QList<ChatSessionSummary>{} : _controller->sessions());
    const int selected_row = _model->rowForId(selected_id);
    if (selected_row >= 0) {
        QSignalBlocker blocker(_session_view->selectionModel());
        _session_view->setCurrentIndex(_model->index(selected_row, 0));
    } else {
        _session_view->clearSelection();
    }
    if (_controller == nullptr) {
        _status_label->setText(QStringLiteral("会话服务尚未接入"));
        _event_label->hide();
        _retry_button->hide();
    } else {
        _status_label->setText(_controller->listMessage());
        const bool failed = _controller->listState()
            == SessionController::ListState::Failed;
        RefreshStateStyle(_status_label, failed);
        _retry_button->show();
        _retry_button->setEnabled(
            _controller->listState() != SessionController::ListState::Loading);
        _event_label->setText(_controller->eventMessage());
        _event_label->setVisible(!_controller->eventMessage().isEmpty());
    }
    refreshSelection();
} // refreshSessions：刷新会话快照并按稳定 ID 恢复选中项

void SessionPage::refreshSelection() {
    const auto* session = _controller == nullptr
        ? nullptr : _controller->selectedSession();
    if (session == nullptr) {
        _detail_title->setText(QStringLiteral("选择一个会话"));
        _detail_kind->setText(QStringLiteral("会话详情将显示在这里"));
        _detail_id->clear();
        _detail_peer->clear();
        _member_status->clear();
        _member_retry_button->hide();
        _member_list->clear();
        return;
    }
    _detail_title->setText(session->name);
    _detail_kind->setText(session->kind == ChatSessionKind::Single
        ? QStringLiteral("单聊") : QStringLiteral("群聊"));
    _detail_id->setText(QStringLiteral("会话 ID：%1").arg(session->sessionId));
    _detail_peer->setText(session->kind == ChatSessionKind::Single
        ? QStringLiteral("对端用户 ID：%1").arg(session->singlePeerId)
        : QStringLiteral("群聊成员"));
    const int row = _model->rowForId(session->sessionId);
    if (row >= 0) {
        QSignalBlocker blocker(_session_view->selectionModel());
        _session_view->setCurrentIndex(_model->index(row, 0));
    }
    refreshMembers(session->sessionId);
} // refreshSelection：将选中会话类型、ID 与对端信息映射到常驻详情栏

void SessionPage::refreshMembers(const QString& sessionId) {
    if (_controller == nullptr || _controller->selectedSession() == nullptr) {
        return;
    }
    const QString selected_id = _controller->selectedSessionId();
    if (!sessionId.isEmpty() && sessionId != selected_id) {
        return;
    }
    _member_list->clear();
    for (const auto& user : _controller->members(selected_id)) {
        _member_list->addItem(
            QStringLiteral("%1  ·  %2").arg(user.nickname, user.userId));
    }
    const auto state = _controller->memberState(selected_id);
    _member_status->setText(_controller->memberMessage(selected_id));
    RefreshStateStyle(_member_status,
                      state == SessionController::MemberState::Failed);
    _member_retry_button->setVisible(
        state == SessionController::MemberState::Failed);
} // refreshMembers：仅将当前选中会话的成员快照和失败重试映射到详情栏

void SessionPage::refreshCreateAvailability() {
    const bool profile_ready = _profile_controller != nullptr
        && _profile_controller->state() == ProfileController::State::Ready;
    const bool friends_ready = _friend_controller != nullptr
        && _friend_controller->listState() == FriendController::ListState::Ready;
    const bool enough_friends = friends_ready
        && _friend_controller->friends().size() >= 2;
    const bool idle = _controller != nullptr
        && _controller->createState()
            != SessionController::CreateState::Submitting;
    _create_button->setEnabled(profile_ready && enough_friends && idle);
    _create_button->setToolTip(!profile_ready
        ? QStringLiteral("请先等待个人资料加载")
        : !enough_friends
            ? QStringLiteral("创建群聊至少需要 2 位好友") : QString{});
} // refreshCreateAvailability：仅在本人资料就绪且有至少两位好友时开放建群入口

void SessionPage::openCreateGroup() {
    if (!_create_button->isEnabled() || _controller == nullptr
        || _friend_controller == nullptr || _profile_controller == nullptr) {
        return;
    }
    _controller->resetCreateState();
    auto* dialog = new CreateGroupDialog(
        _controller, _friend_controller->friends(),
        _profile_controller->profile().userId, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
} // openCreateGroup：用当前好友快照和本人稳定 ID 打开全局建群对话框

} // namespace im::qt
