#include "im/qt/app_window.h"

#include "im/qt/app_config.h"
#include "im/qt/attachment_controller.h"
#include "im/qt/auth_controller.h"
#include "im/qt/auth_page.h"
#include "im/qt/friend_controller.h"
#include "im/qt/friend_notification_router.h"
#include "im/qt/friend_page.h"
#include "im/qt/http_transport.h"
#include "im/qt/message_controller.h"
#include "im/qt/message_history_controller.h"
#include "im/qt/message_notification_router.h"
#include "im/qt/profile_controller.h"
#include "im/qt/profile_edit_dialog.h"
#include "im/qt/privacy_logger.h"
#include "im/qt/realtime_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_notification_router.h"
#include "im/qt/session_page.h"
#include "im/qt/voice_controller.h"

#include <QColor>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStyle>
#include <QTabWidget>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace im::qt {

namespace {

QPixmap MakeDefaultAvatarPixmap() {
    QPixmap pixmap(88, 88);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#dce6f1")));
    painter.drawEllipse(pixmap.rect());
    painter.setPen(QColor(QStringLiteral("#52657a")));
    QFont font = painter.font();
    font.setPixelSize(34);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("人"));
    return pixmap;
} // MakeDefaultAvatarPixmap：绘制无需外部资源的本地默认头像

} // namespace

AppWindow::AppWindow(const AppConfig& config,
                     AuthController* authController,
                     RealtimeController* realtimeController,
                     ProfileController* profileController,
                     FriendController* friendController,
                     FriendNotificationRouter* friendNotificationRouter,
                     SessionController* sessionController,
                     SessionNotificationRouter* sessionNotificationRouter,
                     MessageController* messageController,
                     MessageNotificationRouter* messageNotificationRouter,
                     MessageHistoryController* messageHistoryController,
                     AttachmentController* attachmentController,
                     VoiceController* voiceController,
                     HttpTransport* httpTransport,
                     PrivacyLogger* privacyLogger,
                     QWidget* parent)
    : QMainWindow(parent),
      _auth_controller(authController),
      _realtime_controller(realtimeController),
      _profile_controller(profileController),
      _friend_controller(friendController),
      _friend_notification_router(friendNotificationRouter),
      _session_controller(sessionController),
      _session_notification_router(sessionNotificationRouter),
      _message_controller(messageController),
      _message_notification_router(messageNotificationRouter),
      _message_history_controller(messageHistoryController),
      _attachment_controller(attachmentController),
      _voice_controller(voiceController),
      _http_transport(httpTransport),
      _privacy_logger(privacyLogger),
      _websocket_url(config.websocketUrl()),
      _pages(new QStackedWidget(this)) {
    setObjectName(QStringLiteral("appWindow"));
    setWindowTitle(QStringLiteral("即时通讯客户端"));
    setMinimumSize(1000, 650);

    _pages->setObjectName(QStringLiteral("pageContainer"));
    _pages->addWidget(new AuthPage(authController, _pages));
    _pages->addWidget(createOverviewPage(config));
    _pages->setCurrentIndex(static_cast<int>(Page::Auth));
    setCentralWidget(_pages);
    restorePreferences();

    if (authController != nullptr) {
        connect(authController, &AuthController::authenticated,
                this, [this](const QString& sessionId) {
                    if (_privacy_logger != nullptr) {
                        (void)_privacy_logger->write(
                            ClientLogEvent::Authenticated);
                    }
                    if (_profile_controller != nullptr) {
                        _profile_controller->clear();
                    }
                    if (_friend_controller != nullptr) {
                        _friend_controller->clear();
                    }
                    if (_session_controller != nullptr) {
                        _session_controller->clear();
                    }
                    if (_message_controller != nullptr) {
                        _message_controller->start(sessionId);
                    }
                    if (_message_history_controller != nullptr) {
                        _message_history_controller->start(sessionId);
                    }
                    if (_attachment_controller != nullptr) {
                        _attachment_controller->start(sessionId);
                    }
                    if (_voice_controller != nullptr) {
                        _voice_controller->start(sessionId);
                    }
                    showPage(Page::Overview);
                    if (_realtime_controller != nullptr) {
                        _realtime_controller->connectToGateway(
                            _websocket_url, sessionId);
                    }
                });
    }
    if (realtimeController != nullptr) {
        connect(realtimeController, &RealtimeController::stateChanged,
                this, [this]() {
                    refreshRealtimeStatus();
                    loadDataWhenReady();
                });
        connect(realtimeController, &RealtimeController::authenticationLost,
                this, [this](const QString& reason) {
                    if (_privacy_logger != nullptr) {
                        (void)_privacy_logger->write(
                            ClientLogEvent::AuthenticationLost);
                    }
                    endAccount(reason, true, true);
                });
        if (_friend_notification_router != nullptr) {
            connect(realtimeController,
                    &RealtimeController::notificationReceived,
                    _friend_notification_router,
                    &FriendNotificationRouter::handlePayload);
        }
        if (_session_notification_router != nullptr) {
            connect(realtimeController,
                    &RealtimeController::notificationReceived,
                    _session_notification_router,
                    &SessionNotificationRouter::handlePayload);
        }
        if (_message_notification_router != nullptr) {
            connect(realtimeController,
                    &RealtimeController::notificationReceived,
                    _message_notification_router,
                    &MessageNotificationRouter::handlePayload);
        }
    }
    if (profileController != nullptr) {
        connect(profileController, &ProfileController::stateChanged,
                this, &AppWindow::refreshProfile);
        connect(profileController, &ProfileController::editStateChanged,
                this, &AppWindow::refreshProfile);
    }
    if (messageController != nullptr && sessionController != nullptr) {
        connect(messageController, &MessageController::sessionRefreshRequested,
                sessionController, &SessionController::retrySessions);
    }
    refreshRealtimeStatus();
    refreshProfile();
} // AppWindow：组装认证、实时鉴权、消息附件语音及 Ready 后数据加载流程

int AppWindow::pageCount() const {
    return _pages->count();
} // pageCount：返回当前已经装入页面容器的页面数量

int AppWindow::currentPageIndex() const {
    return _pages->currentIndex();
} // currentPageIndex：返回页面容器当前展示页面的索引

bool AppWindow::showPage(Page page) {
    const int index = static_cast<int>(page);
    if (index < 0 || index >= _pages->count()) {
        return false;
    }
    if (page == Page::Auth && _profile_dialog != nullptr) {
        _profile_dialog->hide();
    }
    _pages->setCurrentIndex(index);
    return true;
} // showPage：在索引有效时切换页面并向调用方报告结果

QWidget* AppWindow::createOverviewPage(const AppConfig& config) {
    auto* page = new QWidget(_pages);
    page->setObjectName(QStringLiteral("overviewPage"));

    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* sidebar = new QFrame(page);
    sidebar->setObjectName(QStringLiteral("mainSidebar"));
    sidebar->setFixedWidth(76);
    auto* sidebar_layout = new QVBoxLayout(sidebar);
    sidebar_layout->setContentsMargins(8, 18, 8, 14);
    sidebar_layout->setSpacing(10);

    _profile_nav_button = new QPushButton(sidebar);
    _profile_nav_button->setObjectName(QStringLiteral("profileNavButton"));
    _profile_nav_button->setAccessibleName(QStringLiteral("个人资料"));
    _profile_nav_button->setToolTip(QStringLiteral("查看个人资料"));
    _profile_nav_button->setIcon(QIcon(MakeDefaultAvatarPixmap()));
    _profile_nav_button->setIconSize(QSize(46, 46));
    _profile_nav_button->setFixedSize(60, 60);
    sidebar_layout->addWidget(_profile_nav_button, 0, Qt::AlignHCenter);
    sidebar_layout->addSpacing(18);

    _chat_nav_button = new QPushButton(QStringLiteral("会话"), sidebar);
    _chat_nav_button->setObjectName(QStringLiteral("chatNavButton"));
    _chat_nav_button->setToolTip(QStringLiteral("会话"));
    _chat_nav_button->setCheckable(true);
    _friend_nav_button = new QPushButton(QStringLiteral("好友"), sidebar);
    _friend_nav_button->setObjectName(QStringLiteral("friendNavButton"));
    _friend_nav_button->setToolTip(QStringLiteral("好友"));
    _friend_nav_button->setCheckable(true);
    sidebar_layout->addWidget(_chat_nav_button);
    sidebar_layout->addWidget(_friend_nav_button);
    sidebar_layout->addStretch();

    _connection_indicator = new QLabel(QStringLiteral("●"), sidebar);
    _connection_indicator->setObjectName(QStringLiteral("connectionIndicator"));
    _connection_indicator->setAlignment(Qt::AlignCenter);
    sidebar_layout->addWidget(_connection_indicator);

    _full_sync_button = new QPushButton(QStringLiteral("同步"), sidebar);
    _full_sync_button->setObjectName(QStringLiteral("fullSyncButton"));
    _full_sync_button->setToolTip(QStringLiteral("重新同步全部"));
    _logout_button = new QPushButton(QStringLiteral("退出"), sidebar);
    _logout_button->setObjectName(QStringLiteral("logoutButton"));
    _logout_button->setToolTip(QStringLiteral("退出登录"));
    sidebar_layout->addWidget(_full_sync_button);
    sidebar_layout->addWidget(_logout_button);
    connect(_full_sync_button, &QPushButton::clicked,
            this, &AppWindow::requestFullSync);
    connect(_logout_button, &QPushButton::clicked,
            this, &AppWindow::requestLogout);

    _profile_dialog = new QDialog(page);
    _profile_dialog->setObjectName(QStringLiteral("profileSheet"));
    _profile_dialog->setWindowTitle(QStringLiteral("个人资料"));
    _profile_dialog->setMinimumWidth(430);
    auto* profile_layout = new QVBoxLayout(_profile_dialog);
    profile_layout->setContentsMargins(24, 24, 24, 24);
    profile_layout->setSpacing(12);
    auto* profile_title = new QLabel(QStringLiteral("个人资料"), _profile_dialog);
    profile_title->setObjectName(QStringLiteral("profileSheetTitle"));
    profile_layout->addWidget(profile_title);
    profile_layout->addWidget(createProfileCard(_profile_dialog));

    _realtime_status_label = new QLabel(_profile_dialog);
    _realtime_status_label->setObjectName(QStringLiteral("realtimeStatusLabel"));
    _realtime_retry_button = new QPushButton(
        QStringLiteral("重试实时连接"), _profile_dialog);
    _realtime_retry_button->setObjectName(
        QStringLiteral("realtimeRetryButton"));
    connect(_realtime_retry_button, &QPushButton::clicked, this, [this]() {
        if (_realtime_controller != nullptr) {
            _realtime_controller->retry();
        }
    });
    profile_layout->addWidget(_realtime_status_label);
    profile_layout->addWidget(_realtime_retry_button, 0, Qt::AlignLeft);
    profile_layout->addWidget(createEndpointRow(
        _profile_dialog, QStringLiteral("HTTP"), config.httpBaseUrl().toString(),
        QStringLiteral("httpEndpointValue")));
    profile_layout->addWidget(createEndpointRow(
        _profile_dialog, QStringLiteral("WebSocket"),
        config.websocketUrl().toString(),
        QStringLiteral("websocketEndpointValue")));
    connect(_profile_nav_button, &QPushButton::clicked,
            _profile_dialog, &QDialog::open);

    _workspace_tabs = new QTabWidget(page);
    _workspace_tabs->setObjectName(QStringLiteral("workspaceTabs"));
    _session_page = new SessionPage(
        _session_controller, _friend_controller, _profile_controller,
        _message_controller, _message_history_controller,
        _attachment_controller, _voice_controller,
        _workspace_tabs);
    _friend_page = new FriendPage(_friend_controller, _workspace_tabs);
    _workspace_tabs->addTab(_session_page, QStringLiteral("会话"));
    _workspace_tabs->addTab(_friend_page, QStringLiteral("好友"));
    _workspace_tabs->tabBar()->hide();
    connect(_chat_nav_button, &QPushButton::clicked,
            this, [this]() { _workspace_tabs->setCurrentIndex(0); });
    connect(_friend_nav_button, &QPushButton::clicked,
            this, [this]() { _workspace_tabs->setCurrentIndex(1); });
    connect(_workspace_tabs, &QTabWidget::currentChanged,
            this, [this](int index) {
                _chat_nav_button->setChecked(index == 0);
                _friend_nav_button->setChecked(index == 1);
            });
    _chat_nav_button->setChecked(true);
    layout->addWidget(sidebar);
    layout->addWidget(_workspace_tabs, 1);
    return page;
} // createOverviewPage：创建深色窄导航与独立资料面板并保留会话和好友功能

QWidget* AppWindow::createProfileCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("profileCard"));
    auto* layout = new QGridLayout(card);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setHorizontalSpacing(18);
    layout->setVerticalSpacing(10);

    _profile_avatar_label = new QLabel(card);
    _profile_avatar_label->setObjectName(QStringLiteral("profileAvatarLabel"));
    _profile_avatar_label->setFixedSize(88, 88);
    _profile_avatar_label->setPixmap(MakeDefaultAvatarPixmap());
    _profile_avatar_label->setProperty("defaultAvatar", true);

    auto add_row = [layout, card](int row, const QString& name,
                                  const QString& objectName) {
        auto* name_label = new QLabel(name, card);
        name_label->setObjectName(QStringLiteral("profileFieldName"));
        auto* value_label = new QLabel(QStringLiteral("—"), card);
        value_label->setObjectName(objectName);
        value_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value_label->setWordWrap(true);
        layout->addWidget(name_label, row, 1);
        layout->addWidget(value_label, row, 2);
        return value_label;
    }; // add_row：为资料卡创建一行可选择复制的名称和值控件

    _profile_nickname_label = add_row(
        0, QStringLiteral("昵称"), QStringLiteral("profileNicknameLabel"));
    _profile_user_id_label = add_row(
        1, QStringLiteral("用户 ID"), QStringLiteral("profileUserIdLabel"));
    _profile_description_label = add_row(
        2, QStringLiteral("个性签名"),
        QStringLiteral("profileDescriptionLabel"));
    _profile_phone_label = add_row(
        3, QStringLiteral("手机号"), QStringLiteral("profilePhoneLabel"));

    _profile_status_label = new QLabel(card);
    _profile_status_label->setObjectName(QStringLiteral("profileStatusLabel"));
    _profile_retry_button = new QPushButton(
        QStringLiteral("重新加载资料"), card);
    _profile_retry_button->setObjectName(QStringLiteral("profileRetryButton"));
    connect(_profile_retry_button, &QPushButton::clicked, this, [this]() {
        if (_profile_controller != nullptr) {
            _profile_controller->retry();
        }
    });
    _profile_edit_button = new QPushButton(
        QStringLiteral("编辑资料"), card);
    _profile_edit_button->setObjectName(QStringLiteral("profileEditButton"));
    connect(_profile_edit_button, &QPushButton::clicked,
            this, &AppWindow::openProfileEditor);

    layout->addWidget(_profile_avatar_label, 0, 0, 4, 1, Qt::AlignTop);
    layout->addWidget(_profile_status_label, 4, 0, 1, 2);
    auto* actions = new QHBoxLayout;
    actions->addWidget(_profile_retry_button);
    actions->addWidget(_profile_edit_button);
    layout->addLayout(actions, 4, 2, Qt::AlignRight);
    layout->setColumnStretch(2, 1);
    return card;
} // createProfileCard：创建头像、只读资料字段、状态和失败重试入口

QWidget* AppWindow::createEndpointRow(
    QWidget* parent,
    const QString& name,
    const QString& value,
    const QString& value_object_name) {
    auto* row = new QFrame(parent);
    row->setObjectName(QStringLiteral("endpointRow"));
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(16, 14, 16, 14);

    auto* name_label = new QLabel(name, row);
    name_label->setObjectName(QStringLiteral("endpointName"));
    auto* value_label = new QLabel(value, row);
    value_label->setObjectName(value_object_name);
    value_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    value_label->setWordWrap(true);
    value_label->setToolTip(value);

    layout->addWidget(name_label);
    layout->addStretch();
    layout->addWidget(value_label);
    return row;
} // createEndpointRow：创建带名称和值的地址展示行并保存可测试标签指针

void AppWindow::refreshRealtimeStatus() {
    if (_realtime_status_label == nullptr || _realtime_retry_button == nullptr) {
        return;
    }
    const bool available = _realtime_controller != nullptr;
    _realtime_status_label->setText(available
        ? _realtime_controller->statusText()
        : QStringLiteral("实时服务尚未接入"));
    _realtime_status_label->setProperty(
        "error", available
            && _realtime_controller->state() == RealtimeController::State::Failed);
    _realtime_status_label->style()->unpolish(_realtime_status_label);
    _realtime_status_label->style()->polish(_realtime_status_label);
    if (_connection_indicator != nullptr) {
        const bool ready = available
            && _realtime_controller->state() == RealtimeController::State::Ready;
        _connection_indicator->setProperty("ready", ready);
        _connection_indicator->setToolTip(_realtime_status_label->text());
        _connection_indicator->style()->unpolish(_connection_indicator);
        _connection_indicator->style()->polish(_connection_indicator);
    }
    _realtime_retry_button->setVisible(
        available && _realtime_controller->canRetry());
    if (_full_sync_button != nullptr) {
        _full_sync_button->setEnabled(
            available
            && _realtime_controller->state() == RealtimeController::State::Ready);
    }
} // refreshRealtimeStatus：把鉴权状态文本和可重试性同步到概览页控件

void AppWindow::refreshProfile() {
    if (_profile_status_label == nullptr || _profile_retry_button == nullptr) {
        return;
    }
    const bool available = _profile_controller != nullptr;
    const bool ready = available
        && _profile_controller->state() == ProfileController::State::Ready;
    const bool failed = available
        && _profile_controller->state() == ProfileController::State::Failed;
    _profile_status_label->setText(available
        ? _profile_controller->statusText()
        : QStringLiteral("个人资料服务尚未接入"));
    _profile_status_label->setProperty("error", failed);
    _profile_status_label->style()->unpolish(_profile_status_label);
    _profile_status_label->style()->polish(_profile_status_label);
    _profile_retry_button->setVisible(
        available && _profile_controller->canRetry());
    _profile_edit_button->setEnabled(
        ready && !_profile_controller->isEditBusy());

    const UserProfile profile = ready
        ? _profile_controller->profile() : UserProfile{};
    _profile_user_id_label->setText(ready ? profile.userId : QStringLiteral("—"));
    _profile_nickname_label->setText(ready ? profile.nickname : QStringLiteral("—"));
    _profile_description_label->setText(!ready
        ? QStringLiteral("—")
        : profile.description.isEmpty()
            ? QStringLiteral("暂无个性签名") : profile.description);
    _profile_phone_label->setText(!ready
        ? QStringLiteral("—")
        : profile.phone.isEmpty()
            ? QStringLiteral("未绑定手机号") : profile.phone);
    _profile_user_id_label->setToolTip(ready ? profile.userId : QString{});
    _profile_nickname_label->setToolTip(ready ? profile.nickname : QString{});
    _profile_description_label->setToolTip(
        ready ? profile.description : QString{});
    _profile_phone_label->setToolTip(ready ? profile.phone : QString{});
    if (_message_controller != nullptr) {
        _message_controller->setCurrentUserId(
            ready ? profile.userId : QString{});
    }
    if (_message_history_controller != nullptr) {
        _message_history_controller->setCurrentUserId(
            ready ? profile.userId : QString{});
    }

    QPixmap avatar;
    const bool decoded = ready && !profile.avatar.isEmpty()
        && avatar.loadFromData(profile.avatar);
    _profile_avatar_label->setPixmap(
        decoded
            ? avatar.scaled(88, 88, Qt::KeepAspectRatioByExpanding,
                            Qt::SmoothTransformation)
            : MakeDefaultAvatarPixmap());
    _profile_avatar_label->setProperty("defaultAvatar", !decoded);
    if (_profile_nav_button != nullptr) {
        _profile_nav_button->setIcon(QIcon(decoded
            ? avatar.scaled(46, 46, Qt::KeepAspectRatioByExpanding,
                            Qt::SmoothTransformation)
            : MakeDefaultAvatarPixmap()));
        _profile_nav_button->setToolTip(ready
            ? QStringLiteral("%1 · 个人资料").arg(profile.nickname)
            : QStringLiteral("查看个人资料"));
    }
} // refreshProfile：按资料四态刷新字段、错误样式、重试入口和头像回退

void AppWindow::loadDataWhenReady() {
    if (_realtime_controller == nullptr || _auth_controller == nullptr
        || _realtime_controller->state() != RealtimeController::State::Ready
        || _auth_controller->sessionId().isEmpty()) {
        return;
    }
    const QString session_id = _auth_controller->sessionId();
    if (_profile_controller != nullptr
        && _profile_controller->state() == ProfileController::State::Idle) {
        _profile_controller->load(session_id);
    }
    if (_friend_controller != nullptr
        && _friend_controller->listState()
            == FriendController::ListState::Idle) {
        _friend_controller->start(session_id);
    }
    if (_session_controller != nullptr
        && _session_controller->listState()
            == SessionController::ListState::Idle) {
        _session_controller->start(session_id);
    }
} // loadDataWhenReady：在实时鉴权 Ready 后分别启动资料、好友与会话加载

void AppWindow::openProfileEditor() {
    if (_profile_controller == nullptr
        || _profile_controller->state() != ProfileController::State::Ready
        || _profile_controller->isEditBusy()) {
        return;
    }
    auto* dialog = new ProfileEditDialog(_profile_controller, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
} // openProfileEditor：仅在资料就绪且无编辑请求在途时打开模态资料编辑对话框

void AppWindow::requestLogout() {
    if (!confirmDiscardIfNeeded(QStringLiteral("退出登录"))) {
        return;
    }
    if (_privacy_logger != nullptr) {
        (void)_privacy_logger->write(ClientLogEvent::SignedOut);
    }
    endAccount(QStringLiteral("已退出登录"), true, false);
} // requestLogout：按 1A 在存在未保存工作时确认并结束当前账号

void AppWindow::requestFullSync() {
    if (_realtime_controller == nullptr || _auth_controller == nullptr
        || _realtime_controller->state() != RealtimeController::State::Ready
        || _auth_controller->sessionId().isEmpty()) {
        return;
    }
    const QString session_id = _auth_controller->sessionId();
    if (_profile_controller != nullptr) {
        _profile_controller->load(session_id);
    }
    if (_friend_controller != nullptr) {
        _friend_controller->retryFriends();
        _friend_controller->retryPendingApplications();
    }
    if (_session_controller != nullptr) {
        _session_controller->retrySessions();
    }
    if (_session_page != nullptr) {
        _session_page->refreshSelectedMessages();
    }
    if (_privacy_logger != nullptr) {
        (void)_privacy_logger->write(ClientLogEvent::FullSyncRequested);
    }
    _full_sync_button->setText(QStringLiteral("同步中"));
    _full_sync_button->setEnabled(false);
    QTimer::singleShot(1200, this, [this]() {
        _full_sync_button->setText(QStringLiteral("同步"));
        refreshRealtimeStatus();
    });
} // requestFullSync：在 Session 有效时刷新资料、好友申请、会话和当前消息权威快照

void AppWindow::endAccount(QString reason,
                           bool showLogin,
                           bool sessionInvalid) {
    if (_profile_controller != nullptr) {
        _profile_controller->clear();
    }
    if (_friend_controller != nullptr) {
        _friend_controller->clear();
    }
    if (_session_controller != nullptr) {
        _session_controller->clear();
    }
    if (_message_controller != nullptr) {
        _message_controller->clear();
    }
    if (_message_history_controller != nullptr) {
        _message_history_controller->clear();
    }
    if (_attachment_controller != nullptr) {
        _attachment_controller->clear();
    }
    if (_voice_controller != nullptr) {
        _voice_controller->clear();
    }
    if (_session_page != nullptr) {
        _session_page->clearAccountState();
    }
    const QList<QDialog*> dialogs = findChildren<QDialog*>();
    for (QDialog* dialog : dialogs) {
        dialog->close();
    }
    if (_http_transport != nullptr) {
        _http_transport->cancelAll();
    }
    if (_realtime_controller != nullptr) {
        _realtime_controller->disconnectFromGateway();
    }
    if (_auth_controller != nullptr) {
        if (sessionInvalid) {
            _auth_controller->invalidateSession(std::move(reason));
        } else {
            _auth_controller->signOut();
        }
    }
    if (showLogin) {
        showPage(Page::Auth);
    }
} // endAccount：统一作废领域状态、关闭账号窗口、取消网络并清除内存 Session

bool AppWindow::confirmDiscardIfNeeded(const QString& action) {
    if (_session_page == nullptr || !_session_page->hasUnsavedWork()) {
        return true;
    }
    return QMessageBox::question(
        this, action,
        QStringLiteral("存在未发送草稿、录音或在途操作，继续将丢弃这些内容。"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No) == QMessageBox::Yes;
} // confirmDiscardIfNeeded：仅在账号仍有未保存工作时请求用户确认丢弃

void AppWindow::restorePreferences() {
    if (QCoreApplication::organizationName().isEmpty()
        || QCoreApplication::applicationName().isEmpty()) {
        return;
    }
    QSettings settings;
    const QByteArray geometry = settings.value(
        QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    if (_workspace_tabs != nullptr) {
        const int index = settings.value(
            QStringLiteral("window/topLevelTab"), 0).toInt();
        if (index >= 0 && index < _workspace_tabs->count()) {
            _workspace_tabs->setCurrentIndex(index);
        }
    }
} // restorePreferences：只恢复窗口几何和顶层页签并忽略越界配置

void AppWindow::savePreferences() const {
    if (QCoreApplication::organizationName().isEmpty()
        || QCoreApplication::applicationName().isEmpty()) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    if (_workspace_tabs != nullptr) {
        settings.setValue(QStringLiteral("window/topLevelTab"),
                          _workspace_tabs->currentIndex());
    }
} // savePreferences：仅持久化 3A 允许的窗口几何和顶层页签

void AppWindow::closeEvent(QCloseEvent* event) {
    if (!confirmDiscardIfNeeded(QStringLiteral("退出客户端"))) {
        event->ignore();
        return;
    }
    if (_privacy_logger != nullptr) {
        (void)_privacy_logger->write(ClientLogEvent::Closing);
    }
    savePreferences();
    endAccount(QStringLiteral("应用正在关闭"), false, false);
    event->accept();
} // closeEvent：按 1A 确认未保存工作后完成账号清理并保存非敏感偏好

} // namespace im::qt
