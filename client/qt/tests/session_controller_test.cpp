#include "im/qt/session_controller.h"

#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString sessionId,
                       im::qt::SessionListCallback callback) override {
        _account_ids.push_back(std::move(sessionId));
        _list_callbacks.push_back(std::move(callback));
    } // fetchSessions：记录会话快照请求并保留可控回调

    void createGroup(QString sessionId, QString groupName,
                     QList<QString> memberIds,
                     im::qt::SessionCreateCallback callback) override {
        _account_ids.push_back(std::move(sessionId));
        _group_names.push_back(std::move(groupName));
        _member_ids.push_back(std::move(memberIds));
        _create_callbacks.push_back(std::move(callback));
    } // createGroup：记录规范化群名、成员与可控创建回调

    void fetchMembers(QString sessionId, QString chatSessionId,
                      im::qt::SessionMemberCallback callback) override {
        _account_ids.push_back(std::move(sessionId));
        _chat_ids.push_back(std::move(chatSessionId));
        _member_callbacks.push_back(std::move(callback));
    } // fetchMembers：记录成员请求并保留可控回调

    std::vector<QString> _account_ids;
    std::vector<QString> _group_names;
    std::vector<QList<QString>> _member_ids;
    std::vector<QString> _chat_ids;
    std::vector<im::qt::SessionListCallback> _list_callbacks;
    std::vector<im::qt::SessionCreateCallback> _create_callbacks;
    std::vector<im::qt::SessionMemberCallback> _member_callbacks;
};

im::qt::ChatSessionSummary Chat(QString id, QString name) {
    im::qt::ChatSessionSummary session;
    session.sessionId = std::move(id);
    session.name = std::move(name);
    session.previewText = QStringLiteral("暂无消息");
    return session;
} // Chat：构造控制器测试使用的群聊摘要

im::qt::SessionListResult Chats(
    std::initializer_list<im::qt::ChatSessionSummary> sessions) {
    im::qt::SessionListResult result;
    result.sessions = QList<im::qt::ChatSessionSummary>(sessions);
    return result;
} // Chats：构造成功会话列表结果

class SessionControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void mergesNotificationOverInflightSnapshot();
    void appliesNotificationAfterEmptySnapshot();
    void createsWithDistinctFriendsAndSelf();
    void rejectsBoundariesAndLateAccountCallbacks();
    void loadsMembersPerSelectedSession();
    void preservesInputStateOnCreateAndMemberFailures();
};

void SessionControllerTest::mergesNotificationOverInflightSnapshot() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("account"));
    QVERIFY(controller.applySessionCreated(
        Chat(QStringLiteral("new"), QStringLiteral("通知会话"))));
    auto callback = std::move(service._list_callbacks.at(0));
    callback(Chats({Chat(QStringLiteral("old"), QStringLiteral("快照会话"))}));

    QCOMPARE(controller.sessions().size(), 2);
    QCOMPARE(controller.sessions().front().sessionId, QStringLiteral("new"));
    QVERIFY(controller.applySessionCreated(
        Chat(QStringLiteral("new"), QStringLiteral("更新名称"))));
    QCOMPARE(controller.sessions().size(), 2);
    QCOMPARE(controller.sessions().front().name, QStringLiteral("更新名称"));
    controller.retrySessions();
    auto authoritative = std::move(service._list_callbacks.at(1));
    authoritative(Chats({Chat(QStringLiteral("old"),
                              QStringLiteral("快照会话"))}));
    QCOMPARE(controller.sessions().size(), 1);
    QCOMPARE(controller.sessions().front().sessionId, QStringLiteral("old"));
} // mergesNotificationOverInflightSnapshot：验证通知先到不会被旧快照覆盖且重复通知幂等

void SessionControllerTest::appliesNotificationAfterEmptySnapshot() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("account"));
    auto snapshot = std::move(service._list_callbacks.at(0));
    snapshot(Chats({}));
    QCOMPARE(controller.listState(),
             im::qt::SessionController::ListState::Ready);
    QCOMPARE(controller.listMessage(), QStringLiteral("还没有会话"));

    QVERIFY(controller.applySessionCreated(
        Chat(QStringLiteral("new"), QStringLiteral("实时单聊"))));
    QCOMPARE(controller.sessions().size(), 1);
    QCOMPARE(controller.listState(),
             im::qt::SessionController::ListState::Ready);
    QCOMPARE(controller.listMessage(), QStringLiteral("共 1 个会话"));
    QCOMPARE(controller.selectedSessionId(), QStringLiteral("new"));
    QCOMPARE(service._chat_ids.size(), 1U);
} // appliesNotificationAfterEmptySnapshot：验证空快照完成后的实时会话立即更新计数、选中项和成员加载

void SessionControllerTest::createsWithDistinctFriendsAndSelf() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("account"));
    QVERIFY(controller.createGroup(
        QStringLiteral("  学习群  "),
        {QStringLiteral("f1"), QStringLiteral("f1"),
         QStringLiteral("self"), QStringLiteral("f2")},
        QStringLiteral("self")));
    QCOMPARE(service._group_names.front(), QStringLiteral("学习群"));
    QCOMPARE(service._member_ids.front(),
             QList<QString>({QStringLiteral("f1"), QStringLiteral("f2"),
                             QStringLiteral("self")}));
    im::qt::SessionCreateResult created;
    created.session = Chat(QStringLiteral("group"), QStringLiteral("学习群"));
    auto callback = std::move(service._create_callbacks.at(0));
    callback(std::move(created));
    QCOMPARE(controller.createState(),
             im::qt::SessionController::CreateState::Succeeded);
    QCOMPARE(controller.selectedSessionId(), QStringLiteral("group"));
    QCOMPARE(controller.sessions().size(), 1);
} // createsWithDistinctFriendsAndSelf：验证群名去空白、好友去重、本人自动加入和 HTTP 立即插入

void SessionControllerTest::rejectsBoundariesAndLateAccountCallbacks() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("old"));
    QVERIFY(!controller.createGroup(QString(33, QChar('a')),
                                    {QStringLiteral("f1"), QStringLiteral("f2")},
                                    QStringLiteral("self")));
    QVERIFY(!controller.createGroup(QStringLiteral("群"),
                                    {QStringLiteral("f1")},
                                    QStringLiteral("self")));
    controller.clear();
    controller.start(QStringLiteral("new"));
    auto new_callback = std::move(service._list_callbacks.at(1));
    new_callback(Chats({Chat(QStringLiteral("new-chat"), QStringLiteral("新"))}));
    auto old_callback = std::move(service._list_callbacks.at(0));
    old_callback(Chats({Chat(QStringLiteral("old-chat"), QStringLiteral("旧"))}));
    QCOMPARE(controller.sessions().size(), 1);
    QCOMPARE(controller.sessions().front().sessionId, QStringLiteral("new-chat"));
} // rejectsBoundariesAndLateAccountCallbacks：验证群名上界、最少好友与跨账号迟到回调边界

void SessionControllerTest::loadsMembersPerSelectedSession() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("account"));
    auto callback = std::move(service._list_callbacks.at(0));
    callback(Chats({Chat(QStringLiteral("chat"), QStringLiteral("群"))}));
    QCOMPARE(service._chat_ids.size(), 1U);
    im::qt::SessionMemberResult result;
    im::qt::FriendUser user;
    user.userId = QStringLiteral("u1");
    user.nickname = QStringLiteral("Alice");
    result.members.push_back(user);
    auto member_callback = std::move(service._member_callbacks.at(0));
    member_callback(std::move(result));
    QCOMPARE(controller.memberState(QStringLiteral("chat")),
             im::qt::SessionController::MemberState::Ready);
    QCOMPARE(controller.members(QStringLiteral("chat")).size(), 1);
} // loadsMembersPerSelectedSession：验证首个选中会话惰性加载并缓存成员快照

void SessionControllerTest::preservesInputStateOnCreateAndMemberFailures() {
    FakeSessionService service;
    im::qt::SessionController controller(&service);
    controller.start(QStringLiteral("account"));
    auto list_callback = std::move(service._list_callbacks.at(0));
    list_callback(Chats({Chat(QStringLiteral("chat"), QStringLiteral("群"))}));
    im::qt::SessionMemberResult member_failure;
    member_failure.error.code = im::qt::ClientErrorCode::Business;
    member_failure.error.message = QStringLiteral("成员服务失败");
    auto member_callback = std::move(service._member_callbacks.at(0));
    member_callback(std::move(member_failure));
    QCOMPARE(controller.memberState(QStringLiteral("chat")),
             im::qt::SessionController::MemberState::Failed);
    controller.retryMembers(QStringLiteral("chat"));
    QCOMPARE(service._member_callbacks.size(), 2U);

    QVERIFY(controller.createGroup(
        QStringLiteral("保留输入群"),
        {QStringLiteral("f1"), QStringLiteral("f2")},
        QStringLiteral("self")));
    im::qt::SessionCreateResult create_failure;
    create_failure.error.code = im::qt::ClientErrorCode::Business;
    create_failure.error.message = QStringLiteral("关系库失败");
    auto create_callback = std::move(service._create_callbacks.at(0));
    create_callback(std::move(create_failure));
    QCOMPARE(controller.createState(),
             im::qt::SessionController::CreateState::Failed);
    QVERIFY(controller.createMessage().contains(QStringLiteral("关系库")));
    controller.resetCreateState();
    QCOMPARE(controller.createState(),
             im::qt::SessionController::CreateState::Idle);
} // preservesInputStateOnCreateAndMemberFailures：验证成员失败可重试且创建失败保留对话框上下文

} // namespace

QTEST_MAIN(SessionControllerTest)

#include "session_controller_test.moc"
