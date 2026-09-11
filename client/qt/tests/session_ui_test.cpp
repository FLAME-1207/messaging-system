#include "im/qt/chat_session_list_model.h"
#include "im/qt/create_group_dialog.h"
#include "im/qt/friend_controller.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_page.h"

#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QTest>

namespace {

class NullSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString,
                       im::qt::SessionListCallback) override {
    } // fetchSessions：为纯界面测试保留不完成的会话请求

    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：为纯界面测试保留不完成的建群请求

    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：为纯界面测试保留不完成的成员请求
};

class NullFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：为建群界面测试保留好友请求
    void searchUsers(QString, QString, im::qt::FriendListCallback) override {
    } // searchUsers：建群界面测试不使用搜索
    void sendFriendApplication(QString, QString,
                               im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：建群界面测试不使用好友申请
    void fetchPendingApplications(
        QString, im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：建群界面测试不使用待处理申请
    void processFriendApplication(
        QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：建群界面测试不处理好友申请
    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：建群界面测试不删除好友
};

class NullProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString, im::qt::ProfileCallback) override {
    } // fetchCurrentProfile：为建群界面测试保留资料请求
    void requestProfilePhoneCode(QString, im::qt::PhoneCodeCallback) override {
    } // requestProfilePhoneCode：建群界面测试不请求验证码
    void setNickname(QString, QString,
                     im::qt::ProfileMutationCallback) override {
    } // setNickname：建群界面测试不修改昵称
    void setDescription(QString, QString,
                        im::qt::ProfileMutationCallback) override {
    } // setDescription：建群界面测试不修改签名
    void setAvatar(QString, QByteArray,
                   im::qt::ProfileMutationCallback) override {
    } // setAvatar：建群界面测试不修改头像
    void setPhone(QString, QString, QString, QString,
                  im::qt::ProfileMutationCallback) override {
    } // setPhone：建群界面测试不修改手机号
};

im::qt::ChatSessionSummary Chat(QString id, QString name) {
    im::qt::ChatSessionSummary session;
    session.sessionId = std::move(id);
    session.name = std::move(name);
    session.previewText = QStringLiteral("暂无消息");
    return session;
} // Chat：构造会话模型测试项

class SessionUiTest final : public QObject {
    Q_OBJECT

private slots:
    void modelFindsSessionsByStableId();
    void pageAndDialogExposeExpectedObjectTree();
};

void SessionUiTest::modelFindsSessionsByStableId() {
    im::qt::ChatSessionListModel model;
    model.setSessions({Chat(QStringLiteral("one"), QStringLiteral("会话一")),
                       Chat(QStringLiteral("two"), QStringLiteral("会话二"))});
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.rowForId(QStringLiteral("two")), 1);
    QCOMPARE(model.data(model.index(0), Qt::UserRole).toString(),
             QStringLiteral("one"));
    QVERIFY(model.sessionAt(-1) == nullptr);
} // modelFindsSessionsByStableId：验证会话模型按稳定 ID 定位并安全处理越界

void SessionUiTest::pageAndDialogExposeExpectedObjectTree() {
    NullSessionService session_service;
    NullFriendService friend_service;
    NullProfileService profile_service;
    im::qt::SessionController session_controller(&session_service);
    im::qt::FriendController friend_controller(&friend_service);
    im::qt::ProfileController profile_controller(&profile_service);
    im::qt::SessionPage page(&session_controller, &friend_controller,
                             &profile_controller);
    QList<im::qt::FriendUser> friends;
    im::qt::FriendUser first;
    first.userId = QStringLiteral("f1");
    first.nickname = QStringLiteral("A");
    friends.push_back(first);
    im::qt::FriendUser second;
    second.userId = QStringLiteral("f2");
    second.nickname = QStringLiteral("B");
    friends.push_back(second);
    im::qt::CreateGroupDialog dialog(
        &session_controller, friends, QStringLiteral("self"));

    QVERIFY(page.findChild<QListView*>(QStringLiteral("chatSessionList")));
    QVERIFY(page.findChild<QWidget*>(QStringLiteral("sessionDetail")));
    QVERIFY(page.findChild<QPushButton*>(
        QStringLiteral("createGroupEntryButton")));
    auto* refresh = page.findChild<QPushButton*>(
        QStringLiteral("sessionRetryButton"));
    QVERIFY(refresh != nullptr);
    QCOMPARE(refresh->text(), QStringLiteral("刷新会话"));
    auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("groupNameEdit"));
    auto* members = dialog.findChild<QListWidget*>(
        QStringLiteral("groupMemberList"));
    QVERIFY(name != nullptr);
    QVERIFY(members != nullptr);
    QCOMPARE(name->text(), QStringLiteral("新的群聊"));
    QCOMPARE(members->count(), 2);
} // pageAndDialogExposeExpectedObjectTree：验证 1A 双栏页与 2A 建群对话框的关键控件

} // namespace

QTEST_MAIN(SessionUiTest)

#include "session_ui_test.moc"
