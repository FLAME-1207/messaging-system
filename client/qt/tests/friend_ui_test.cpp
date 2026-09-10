#include "im/qt/friend_controller.h"
#include "im/qt/friend_page.h"
#include "im/qt/friend_search_dialog.h"
#include "im/qt/user_detail_dialog.h"
#include "im/qt/user_list_model.h"

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QPalette>
#include <QPushButton>
#include <QTabWidget>
#include <QTest>

namespace {

class NullFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：为纯界面测试保留不完成的好友请求

    void searchUsers(QString, QString,
                     im::qt::FriendListCallback) override {
    } // searchUsers：为纯界面测试保留不完成的搜索请求

    void sendFriendApplication(
        QString, QString, im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：为纯界面测试保留不完成的申请请求

    void fetchPendingApplications(
        QString, im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：为纯界面测试保留不完成的待处理列表请求

    void processFriendApplication(
        QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：为纯界面测试保留不完成的申请处理请求

    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：为纯界面测试保留不完成的删除好友请求
};

im::qt::FriendUser User(QString id, QString nickname) {
    im::qt::FriendUser user;
    user.userId = std::move(id);
    user.nickname = std::move(nickname);
    user.description = QStringLiteral("签名");
    return user;
} // User：构造列表模型与详情页测试用户

class FriendUiTest final : public QObject {
    Q_OBJECT

private slots:
    void modelDeduplicatesStableUsers();
    void pageAndSearchExposeExpectedObjectTree();
    void detailSeparatesFriendAndCandidateActions();
    void detailValuesRemainReadableWithDarkSystemPalette();
};

void FriendUiTest::modelDeduplicatesStableUsers() {
    im::qt::UserListModel model;
    model.setUsers({User(QStringLiteral("user-1"), QStringLiteral("Alice")),
                    User(QStringLiteral("user-1"), QStringLiteral("重复")),
                    User(QStringLiteral("user-2"), QStringLiteral("Bob"))});
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0), im::qt::UserListModel::UserIdRole),
             QVariant(QStringLiteral("user-1")));
    QCOMPARE(model.data(model.index(1), Qt::DisplayRole).toString(),
             QStringLiteral("Bob\n签名"));
    QVERIFY(model.userAt(-1) == nullptr);
} // modelDeduplicatesStableUsers：验证模型按用户 ID 去重并安全处理越界访问

void FriendUiTest::pageAndSearchExposeExpectedObjectTree() {
    NullFriendService service;
    im::qt::FriendController controller(&service);
    im::qt::FriendPage page(&controller);
    im::qt::FriendSearchDialog search(&controller);

    QVERIFY(page.findChild<QListView*>(QStringLiteral("friendListView")));
    QVERIFY(page.findChild<QPushButton*>(QStringLiteral("friendSearchButton")));
    QVERIFY(page.findChild<QTabWidget*>(QStringLiteral("friendTabs")));
    QVERIFY(page.findChild<QListWidget*>(
        QStringLiteral("pendingApplicationList")));
    QVERIFY(search.findChild<QListView*>(
        QStringLiteral("friendSearchResultView")));
    QVERIFY(search.findChild<QLabel*>(QStringLiteral("friendSearchStatus")));
} // pageAndSearchExposeExpectedObjectTree：验证 1A 好友页与 2A 搜索窗口的关键控件

void FriendUiTest::detailSeparatesFriendAndCandidateActions() {
    NullFriendService service;
    im::qt::FriendController controller(&service);
    const auto user = User(QStringLiteral("user-3"), QStringLiteral("Carol"));
    im::qt::UserDetailDialog friend_detail(&controller, user, false);
    im::qt::UserDetailDialog candidate_detail(&controller, user, true);
    auto* friend_button = friend_detail.findChild<QPushButton*>(
        QStringLiteral("friendApplicationButton"));
    auto* candidate_button = candidate_detail.findChild<QPushButton*>(
        QStringLiteral("friendApplicationButton"));
    auto* friend_remove_button = friend_detail.findChild<QPushButton*>(
        QStringLiteral("friendRemoveButton"));
    auto* candidate_remove_button = candidate_detail.findChild<QPushButton*>(
        QStringLiteral("friendRemoveButton"));

    QVERIFY(friend_button != nullptr);
    QVERIFY(candidate_button != nullptr);
    QVERIFY(friend_remove_button != nullptr);
    QVERIFY(candidate_remove_button != nullptr);
    QVERIFY(friend_button->isHidden());
    QVERIFY(!candidate_button->isHidden());
    QVERIFY(!friend_remove_button->isHidden());
    QVERIFY(candidate_remove_button->isHidden());
    QCOMPARE(candidate_detail.findChild<QLabel*>(
                 QStringLiteral("userDetailNickname"))->text(),
             QStringLiteral("Carol"));
} // detailSeparatesFriendAndCandidateActions：验证好友删除与候选申请入口严格分离

void FriendUiTest::detailValuesRemainReadableWithDarkSystemPalette() {
    const QPalette originalPalette = QApplication::palette();
    const QString originalStyleSheet = qApp->styleSheet();
    QPalette darkPalette = originalPalette;
    darkPalette.setColor(QPalette::WindowText, QColor(QStringLiteral("#f5f7fa")));
    QApplication::setPalette(darkPalette);

    QFile styleFile(QStringLiteral(":/styles/app.qss"));
    QVERIFY(styleFile.open(QIODevice::ReadOnly | QIODevice::Text));
    qApp->setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    NullFriendService service;
    im::qt::FriendController controller(&service);
    im::qt::UserDetailDialog detail(
        &controller, User(QStringLiteral("user-4"), QStringLiteral("Dora")),
        false);
    detail.show();
    QCoreApplication::processEvents();

    auto* nickname = detail.findChild<QLabel*>(
        QStringLiteral("userDetailNickname"));
    auto* userId = detail.findChild<QLabel*>(
        QStringLiteral("userDetailUserId"));
    QVERIFY(nickname != nullptr);
    QVERIFY(userId != nullptr);
    QCOMPARE(nickname->palette().color(QPalette::WindowText),
             QColor(QStringLiteral("#18212f")));
    QCOMPARE(userId->palette().color(QPalette::WindowText),
             QColor(QStringLiteral("#18212f")));

    qApp->setStyleSheet(originalStyleSheet);
    QApplication::setPalette(originalPalette);
} // detailValuesRemainReadableWithDarkSystemPalette：验证深色系统调色板下用户详情值文字仍与浅色背景保持对比

} // namespace

QTEST_MAIN(FriendUiTest)

#include "friend_ui_test.moc"
