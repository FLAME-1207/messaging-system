#include "im/qt/app_config.h"
#include "im/qt/app_window.h"

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

class AppWindowTest final : public QObject {
    Q_OBJECT

private slots:
    void createsAndShowsOverviewObjectTree();
    void showsInjectedAddresses();
    void keepsValidPageSelection();
    void persistsOnlyWindowPreferences();
};

void AppWindowTest::createsAndShowsOverviewObjectTree() {
    im::qt::AppWindow window(im::qt::AppConfig::defaults(), nullptr);
    window.show();
    QApplication::processEvents();

    QVERIFY(window.isVisible());
    QCOMPARE(window.pageCount(), 2);
    QCOMPARE(window.currentPageIndex(), 0);
    QVERIFY(window.findChild<QStackedWidget*>(QStringLiteral("pageContainer")));
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("authPage")));
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("overviewPage")));
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("friendPage")));
    QVERIFY(window.findChild<QWidget*>(QStringLiteral("sessionPage")));
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("logoutButton")));
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("fullSyncButton")));
    const auto* workspace_tabs =
        window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"));
    QVERIFY(workspace_tabs != nullptr);
    QCOMPARE(workspace_tabs->count(), 2);
    const auto* sidebar =
        window.findChild<QWidget*>(QStringLiteral("mainSidebar"));
    const auto* user_id =
        window.findChild<QLabel*>(QStringLiteral("profileUserIdLabel"));
    QVERIFY(sidebar != nullptr);
    QVERIFY(user_id != nullptr);
    QCOMPARE(sidebar->minimumWidth(), 390);
    QCOMPARE(sidebar->maximumWidth(), 390);
    QVERIFY(user_id->wordWrap());
} // createsAndShowsOverviewObjectTree：验证窗口默认显示认证页且对象树持有两个页面

void AppWindowTest::showsInjectedAddresses() {
    QString error_message;
    const auto config = im::qt::AppConfig::fromUrls(
        QStringLiteral("https://chat.example.com"),
        QStringLiteral("wss://chat.example.com/ws"),
        &error_message);
    QVERIFY2(config.has_value(), qPrintable(error_message));

    im::qt::AppWindow window(*config, nullptr);
    const auto* http_label =
        window.findChild<QLabel*>(QStringLiteral("httpEndpointValue"));
    const auto* websocket_label =
        window.findChild<QLabel*>(QStringLiteral("websocketEndpointValue"));

    QVERIFY(http_label != nullptr);
    QVERIFY(websocket_label != nullptr);
    QCOMPARE(http_label->text(), QStringLiteral("https://chat.example.com"));
    QCOMPARE(websocket_label->text(), QStringLiteral("wss://chat.example.com/ws"));
    QCOMPARE(http_label->toolTip(), http_label->text());
    QCOMPARE(websocket_label->toolTip(), websocket_label->text());
} // showsInjectedAddresses：验证概览页展示的是注入配置而不是源码硬编码副本

void AppWindowTest::keepsValidPageSelection() {
    im::qt::AppWindow window(im::qt::AppConfig::defaults(), nullptr);

    QVERIFY(window.showPage(im::qt::AppWindow::Page::Auth));
    QCOMPARE(window.currentPageIndex(), 0);
    QVERIFY(window.showPage(im::qt::AppWindow::Page::Overview));
    QCOMPARE(window.currentPageIndex(), 1);
    QVERIFY(!window.showPage(static_cast<im::qt::AppWindow::Page>(99)));
    QCOMPARE(window.currentPageIndex(), 1);
} // keepsValidPageSelection：验证合法切换成功且非法页码不会破坏当前页面

void AppWindowTest::persistsOnlyWindowPreferences() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       directory.path());
    QCoreApplication::setOrganizationName(QStringLiteral("qt15-test"));
    QCoreApplication::setApplicationName(QStringLiteral("settings-test"));

    {
        im::qt::AppWindow window(im::qt::AppConfig::defaults(), nullptr);
        auto* tabs = window.findChild<QTabWidget*>(
            QStringLiteral("workspaceTabs"));
        QVERIFY(tabs != nullptr);
        tabs->setCurrentIndex(1);
        window.resize(1110, 710);
        window.close();
    }

    QSettings settings;
    const QStringList keys = settings.allKeys();
    QCOMPARE(keys,
             QStringList({QStringLiteral("window/geometry"),
                          QStringLiteral("window/topLevelTab")}));
    QCOMPARE(settings.value(QStringLiteral("window/topLevelTab")).toInt(), 1);
    QVERIFY(!settings.contains(QStringLiteral("session")));
    QVERIFY(!settings.contains(QStringLiteral("http-url")));
} // persistsOnlyWindowPreferences：验证 3A 仅保存窗口几何与顶层页签且不落盘 Session 或端点

QTEST_MAIN(AppWindowTest)

#include "app_window_test.moc"
