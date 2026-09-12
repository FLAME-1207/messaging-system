#include "im/qt/friend_controller.h"
#include "im/qt/message_controller.h"
#include "im/qt/message_list_model.h"
#include "im/qt/profile_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/session_page.h"

#include <QListView>
#include <QPushButton>
#include <QTest>
#include <QTextEdit>

#include <utility>

namespace {

class SessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString, im::qt::SessionListCallback callback) override {
        _callback = std::move(callback);
    } // fetchSessions：保留界面测试会话快照回调
    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：文字界面测试不创建群聊
    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：文字界面测试不完成成员查询
    im::qt::SessionListCallback _callback;
};

class MessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString, int,
                     im::qt::RecentMessagesCallback callback) override {
        _recent = std::move(callback);
    } // fetchRecent：保留界面测试最近消息回调
    void sendText(QString, QString, QString text,
                  im::qt::SendTextCallback callback) override {
        _sent = std::move(text);
        _send = std::move(callback);
    } // sendText：记录界面提交正文并保留回调
    im::qt::RecentMessagesCallback _recent;
    im::qt::SendTextCallback _send;
    QString _sent;
};

class NullFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：文字界面测试不加载好友
    void searchUsers(QString, QString, im::qt::FriendListCallback) override {
    } // searchUsers：文字界面测试不搜索用户
    void sendFriendApplication(QString, QString,
                               im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：文字界面测试不申请好友
    void fetchPendingApplications(QString,
        im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：文字界面测试不加载申请
    void processFriendApplication(QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：文字界面测试不处理申请
    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：文字界面测试不删除好友
};

class NullProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString, im::qt::ProfileCallback) override {
    } // fetchCurrentProfile：文字界面测试不加载资料
    void requestProfilePhoneCode(QString, im::qt::PhoneCodeCallback) override {
    } // requestProfilePhoneCode：文字界面测试不申请验证码
    void setNickname(QString, QString, im::qt::ProfileMutationCallback) override {
    } // setNickname：文字界面测试不修改昵称
    void setDescription(QString, QString,
                        im::qt::ProfileMutationCallback) override {
    } // setDescription：文字界面测试不修改签名
    void setAvatar(QString, QByteArray,
                   im::qt::ProfileMutationCallback) override {
    } // setAvatar：文字界面测试不修改头像
    void setPhone(QString, QString, QString, QString,
                  im::qt::ProfileMutationCallback) override {
    } // setPhone：文字界面测试不修改手机号
};

class MessageUiTest final : public QObject {
    Q_OBJECT

private slots:
    void exposesChatWorkspaceAndSubmitsWithEnter();
};

void MessageUiTest::exposesChatWorkspaceAndSubmitsWithEnter() {
    SessionService session_service;
    MessageService message_service;
    NullFriendService friend_service;
    NullProfileService profile_service;
    im::qt::SessionController sessions(&session_service);
    im::qt::MessageController messages(&message_service, &sessions, {0});
    im::qt::FriendController friends(&friend_service);
    im::qt::ProfileController profile(&profile_service);
    sessions.start(QStringLiteral("account"));
    im::qt::SessionListResult list;
    im::qt::ChatSessionSummary chat;
    chat.sessionId = QStringLiteral("chat");
    chat.name = QStringLiteral("Alice");
    list.sessions.push_back(chat);
    session_service._callback(std::move(list));
    messages.start(QStringLiteral("sid"));
    messages.setCurrentUserId(QStringLiteral("self"));
    im::qt::SessionPage page(&sessions, &friends, &profile, &messages);
    page.show();
    QCoreApplication::processEvents();

    auto* view = page.findChild<QListView*>(QStringLiteral("messageList"));
    auto* editor = page.findChild<QTextEdit*>(QStringLiteral("messageComposer"));
    auto* send = page.findChild<QPushButton*>(QStringLiteral("messageSendButton"));
    QVERIFY(view != nullptr);
    QVERIFY(editor != nullptr);
    QVERIFY(send != nullptr);
    QVERIFY(qobject_cast<im::qt::MessageListModel*>(view->model()) != nullptr);
    im::qt::RecentMessagesResult recent;
    message_service._recent(std::move(recent));
    editor->setFocus();
    editor->setPlainText(QStringLiteral("你好"));
    QTest::keyClick(editor, Qt::Key_Return);
    QCOMPARE(message_service._sent, QStringLiteral("你好"));
    QVERIFY(!send->isEnabled());
} // exposesChatWorkspaceAndSubmitsWithEnter：验证聊天控件、消息模型和 Enter 串行发送

} // namespace

QTEST_MAIN(MessageUiTest)

#include "message_ui_test.moc"
