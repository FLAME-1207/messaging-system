#include "im/qt/app_window.h"

#include "im/qt/app_config.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace im::qt {

AppWindow::AppWindow(const AppConfig& config, QWidget* parent)
    : QMainWindow(parent),
      _pages(new QStackedWidget(this)) {
    setObjectName(QStringLiteral("appWindow"));
    setWindowTitle(QStringLiteral("即时通讯客户端"));
    setMinimumSize(720, 480);

    _pages->setObjectName(QStringLiteral("pageContainer"));
    _pages->addWidget(createOverviewPage(config));
    setCentralWidget(_pages);
} // AppWindow：建立主窗口、对象树和后续业务页面共用的堆叠容器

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
            "当前仅验证 QApplication、对象树、页面容器、资源与地址配置。\n"
            "HTTP、WebSocket 和登录页面会在后续阶段逐项接入。"),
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
    layout->addStretch();

    auto* hint = new QLabel(
        QStringLiteral("下一阶段：实现可测试的 HTTP / Protobuf 传输基础。"),
        page);
    hint->setObjectName(QStringLiteral("nextStageHint"));
    layout->addWidget(hint);
    return page;
} // createOverviewPage：创建只展示工程状态与注入地址的 Qt-1 概览页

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

} // namespace im::qt
