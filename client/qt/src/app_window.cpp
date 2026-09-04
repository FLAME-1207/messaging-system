#include "im/qt/app_window.h"

#include "im/qt/app_config.h"
#include "im/qt/auth_controller.h"
#include "im/qt/auth_page.h"
#include "im/qt/realtime_controller.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

namespace im::qt {

AppWindow::AppWindow(const AppConfig& config,
                     AuthController* authController,
                     RealtimeController* realtimeController,
                     QWidget* parent)
    : QMainWindow(parent),
      _auth_controller(authController),
      _realtime_controller(realtimeController),
      _websocket_url(config.websocketUrl()),
      _pages(new QStackedWidget(this)) {
    setObjectName(QStringLiteral("appWindow"));
    setWindowTitle(QStringLiteral("即时通讯客户端"));
    setMinimumSize(720, 480);

    _pages->setObjectName(QStringLiteral("pageContainer"));
    _pages->addWidget(new AuthPage(authController, _pages));
    _pages->addWidget(createOverviewPage(config));
    _pages->setCurrentIndex(static_cast<int>(Page::Auth));
    setCentralWidget(_pages);

    if (authController != nullptr) {
        connect(authController, &AuthController::authenticated,
                this, [this](const QString& sessionId) {
                    showPage(Page::Overview);
                    if (_realtime_controller != nullptr) {
                        _realtime_controller->connectToGateway(
                            _websocket_url, sessionId);
                    }
                });
    }
    if (realtimeController != nullptr) {
        connect(realtimeController, &RealtimeController::stateChanged,
                this, &AppWindow::refreshRealtimeStatus);
        connect(realtimeController, &RealtimeController::authenticationLost,
                this, [this](const QString& reason) {
                    if (_auth_controller != nullptr) {
                        _auth_controller->invalidateSession(reason);
                    }
                    showPage(Page::Auth);
                });
    }
    refreshRealtimeStatus();
} // AppWindow：建立认证页与概览页并在登录成功后启动实时鉴权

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
    _pages->setCurrentIndex(index);
    return true;
} // showPage：在索引有效时切换页面并向调用方报告结果

QWidget* AppWindow::createOverviewPage(const AppConfig& config) {
    auto* page = new QWidget(_pages);
    page->setObjectName(QStringLiteral("overviewPage"));

    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(48, 44, 48, 44);
    layout->setSpacing(18);

    auto* title = new QLabel(QStringLiteral("Qt 客户端工程骨架已就绪"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    auto* description = new QLabel(
        QStringLiteral(
            "用户名登录完成后，客户端会建立 WebSocket 并使用内存 Session 鉴权。\n"
            "只有网关确认身份后，实时连接才会进入就绪状态。"),
        page);
    description->setObjectName(QStringLiteral("pageDescription"));
    description->setWordWrap(true);

    layout->addWidget(title);
    layout->addWidget(description);
    layout->addSpacing(12);
    layout->addWidget(createEndpointRow(
        page,
        QStringLiteral("HTTP 网关"),
        config.httpBaseUrl().toString(),
        QStringLiteral("httpEndpointValue")));
    layout->addWidget(createEndpointRow(
        page,
        QStringLiteral("WebSocket 网关"),
        config.websocketUrl().toString(),
        QStringLiteral("websocketEndpointValue")));
    _realtime_status_label = new QLabel(page);
    _realtime_status_label->setObjectName(QStringLiteral("realtimeStatusLabel"));
    _realtime_retry_button = new QPushButton(
        QStringLiteral("重试实时连接"), page);
    _realtime_retry_button->setObjectName(
        QStringLiteral("realtimeRetryButton"));
    connect(_realtime_retry_button, &QPushButton::clicked, this, [this]() {
        if (_realtime_controller != nullptr) {
            _realtime_controller->retry();
        }
    });
    layout->addWidget(_realtime_status_label);
    layout->addWidget(_realtime_retry_button, 0, Qt::AlignLeft);
    layout->addStretch();

    auto* hint = new QLabel(
        QStringLiteral("下一阶段：Qt-5 读取并展示当前用户资料。"),
        page);
    hint->setObjectName(QStringLiteral("nextStageHint"));
    layout->addWidget(hint);
    return page;
} // createOverviewPage：创建包含网关地址、实时状态和人工重试入口的概览页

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
    _realtime_retry_button->setVisible(
        available && _realtime_controller->canRetry());
} // refreshRealtimeStatus：把鉴权状态文本和可重试性同步到概览页控件

} // namespace im::qt
