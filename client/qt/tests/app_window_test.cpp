#include "im/qt/app_config.h"
#include "im/qt/app_window.h"
#include "im/qt/message_list_model.h"
#include "im/qt/session_controller.h"

#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>

namespace {

class PreviewSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString, im::qt::SessionListCallback) override {
    } // fetchSessions：让离屏预览无需连接真实服务器

    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：让离屏预览不执行建群请求

    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：让离屏预览不执行成员查询
};

} // namespace

class AppWindowTest final : public QObject {
    Q_OBJECT

private slots:
    void createsAndShowsOverviewObjectTree();
    void showsInjectedAddresses();
    void keepsValidPageSelection();
    void persistsOnlyWindowPreferences();
    void rendersDarkPreviewOnDemand();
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
    QVERIFY(window.findChild<QDialog*>(QStringLiteral("profileSheet")));
    const auto* workspace_tabs =
        window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"));
    QVERIFY(workspace_tabs != nullptr);
    QCOMPARE(workspace_tabs->count(), 2);
    QVERIFY(workspace_tabs->tabBar()->isHidden());
    const auto* sidebar =
        window.findChild<QWidget*>(QStringLiteral("mainSidebar"));
    const auto* user_id =
        window.findChild<QLabel*>(QStringLiteral("profileUserIdLabel"));
    QVERIFY(sidebar != nullptr);
    QVERIFY(user_id != nullptr);
    QCOMPARE(sidebar->minimumWidth(), 76);
    QCOMPARE(sidebar->maximumWidth(), 76);
    QVERIFY(user_id->wordWrap());
    QVERIFY(window.showPage(im::qt::AppWindow::Page::Overview));
    auto* friend_nav = window.findChild<QPushButton*>(
        QStringLiteral("friendNavButton"));
    auto* chat_nav = window.findChild<QPushButton*>(
        QStringLiteral("chatNavButton"));
    auto* profile_nav = window.findChild<QPushButton*>(
        QStringLiteral("profileNavButton"));
    QVERIFY(friend_nav != nullptr);
    QVERIFY(chat_nav != nullptr);
    QVERIFY(profile_nav != nullptr);
    QTest::mouseClick(friend_nav, Qt::LeftButton);
    QCOMPARE(workspace_tabs->currentIndex(), 1);
    QVERIFY(friend_nav->isChecked());
    QTest::mouseClick(chat_nav, Qt::LeftButton);
    QCOMPARE(workspace_tabs->currentIndex(), 0);
    QVERIFY(chat_nav->isChecked());
    QTest::mouseClick(profile_nav, Qt::LeftButton);
    auto* profile_sheet = window.findChild<QDialog*>(
        QStringLiteral("profileSheet"));
    QVERIFY(profile_sheet->isVisible());
    QVERIFY(window.showPage(im::qt::AppWindow::Page::Auth));
    QVERIFY(profile_sheet->isHidden());
} // createsAndShowsOverviewObjectTree：验证深色窄导航、资料入口与会话好友切换仍可用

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

void AppWindowTest::rendersDarkPreviewOnDemand() {
    const QString screenshot = qEnvironmentVariable("IM_QT_UI_SCREENSHOT");
    if (screenshot.isEmpty()) {
        return;
    }
    QFile style_file(qEnvironmentVariable("IM_QT_UI_STYLE_PATH"));
    QVERIFY(style_file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString original_style = qApp->styleSheet();
    qApp->setStyleSheet(QString::fromUtf8(style_file.readAll()));

    PreviewSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("preview-session"));
    im::qt::ChatSessionSummary first;
    first.sessionId = QStringLiteral("preview-one");
    first.name = QStringLiteral("项目讨论组");
    first.previewText = QStringLiteral("明天一起测试新版客户端");
    first.unreadCount = 2;
    first.latestTimestamp = 1789610000;
    first.kind = im::qt::ChatSessionKind::Group;
    im::qt::ChatSessionSummary second;
    second.sessionId = QStringLiteral("preview-two");
    second.name = QStringLiteral("测试好友");
    second.previewText = QStringLiteral("收到，稍后见！");
    second.latestTimestamp = 1789600000;
    second.kind = im::qt::ChatSessionKind::Single;
    {
        im::qt::AppWindow window(im::qt::AppConfig::defaults(), nullptr,
                                 nullptr, nullptr, nullptr, nullptr,
                                 &controller);
        window.resize(1320, 900);
        QVERIFY(window.showPage(im::qt::AppWindow::Page::Overview));
        window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"))
            ->setCurrentIndex(0);
        window.show();
        QVERIFY(controller.applySessionCreated(first));
        QVERIFY(controller.applySessionCreated(second));
        auto* message_view = window.findChild<QListView*>(
            QStringLiteral("messageList"));
        QVERIFY(message_view != nullptr);
        auto* message_model = qobject_cast<im::qt::MessageListModel*>(
            message_view->model());
        QVERIFY(message_model != nullptr);
        im::qt::ChatMessage incoming;
        incoming.messageId = QStringLiteral("preview-incoming");
        incoming.sessionId = first.sessionId;
        incoming.senderId = QStringLiteral("preview-friend");
        incoming.senderName = QStringLiteral("测试好友");
        incoming.timestamp = 1789600000;
        incoming.text = QStringLiteral("新版界面看起来怎么样？");
        im::qt::ChatMessage outgoing;
        outgoing.messageId = QStringLiteral("preview-outgoing");
        outgoing.sessionId = first.sessionId;
        outgoing.senderId = QStringLiteral("preview-self");
        outgoing.senderName = QStringLiteral("我");
        outgoing.timestamp = 1789600060;
        outgoing.text = QStringLiteral("不错，周末一起测试收发消息。");
        message_model->setMessages({incoming, outgoing},
                                   QStringLiteral("preview-self"));
        QApplication::processEvents();
        QVERIFY(window.grab().save(screenshot));
        const QString friend_screenshot = qEnvironmentVariable(
            "IM_QT_UI_FRIEND_SCREENSHOT");
        if (!friend_screenshot.isEmpty()) {
            window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"))
                ->setCurrentIndex(1);
            QApplication::processEvents();
            QVERIFY(window.grab().save(friend_screenshot));
            window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"))
                ->setCurrentIndex(0);
        }
        const QString profile_screenshot = qEnvironmentVariable(
            "IM_QT_UI_PROFILE_SCREENSHOT");
        if (!profile_screenshot.isEmpty()) {
            auto* profile_nav = window.findChild<QPushButton*>(
                QStringLiteral("profileNavButton"));
            QVERIFY(profile_nav != nullptr);
            QTest::mouseClick(profile_nav, Qt::LeftButton);
            QApplication::processEvents();
            auto* profile_sheet = window.findChild<QDialog*>(
                QStringLiteral("profileSheet"));
            QVERIFY(profile_sheet != nullptr);
            QVERIFY(profile_sheet->grab().save(profile_screenshot));
            profile_sheet->close();
        }
    }
    qApp->setStyleSheet(original_style);
} // rendersDarkPreviewOnDemand：按需用假会话离屏保存深色三栏真实渲染供人工核对

QTEST_MAIN(AppWindowTest)

#include "app_window_test.moc"
