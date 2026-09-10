#include "im/qt/friend_controller.h"

#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString sessionId,
                      im::qt::FriendListCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _friend_callbacks.push_back(std::move(callback));
    } // fetchFriends：记录好友加载 Session 与可控回调

    void searchUsers(QString sessionId,
                     QString searchKey,
                     im::qt::FriendListCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _search_keys.push_back(std::move(searchKey));
        _search_callbacks.push_back(std::move(callback));
    } // searchUsers：记录搜索关键词并保存可乱序完成的回调

    void sendFriendApplication(
        QString sessionId,
        QString respondentId,
        im::qt::FriendMutationCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _respondent_ids.push_back(std::move(respondentId));
        _application_callbacks.push_back(std::move(callback));
    } // sendFriendApplication：记录申请目标并保存服务器确认回调

    void fetchPendingApplications(
        QString sessionId,
        im::qt::PendingFriendListCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _pending_callbacks.push_back(std::move(callback));
    } // fetchPendingApplications：记录待处理申请 Session 与可控回调

    void processFriendApplication(
        QString sessionId,
        QString eventId,
        QString applicantId,
        bool agree,
        im::qt::FriendMutationCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _processed_event_ids.push_back(std::move(eventId));
        _applicant_ids.push_back(std::move(applicantId));
        _agreements.push_back(agree);
        _process_callbacks.push_back(std::move(callback));
    } // processFriendApplication：记录申请处理字段并保存确认回调

    void removeFriend(
        QString sessionId,
        QString peerId,
        im::qt::FriendMutationCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _removed_user_ids.push_back(std::move(peerId));
        _removal_callbacks.push_back(std::move(callback));
    } // removeFriend：记录删除目标并保存确认回调

    void completeFriends(std::size_t index,
                         im::qt::FriendListResult result) {
        auto callback = std::move(_friend_callbacks.at(index));
        callback(std::move(result));
    } // completeFriends：完成指定好友列表请求

    void completeSearch(std::size_t index,
                        im::qt::FriendListResult result) {
        auto callback = std::move(_search_callbacks.at(index));
        callback(std::move(result));
    } // completeSearch：按索引完成搜索以模拟响应乱序

    void completeApplication(std::size_t index,
                             im::qt::FriendMutationResult result = {}) {
        auto callback = std::move(_application_callbacks.at(index));
        callback(std::move(result));
    } // completeApplication：完成指定好友申请请求

    void completePending(std::size_t index,
                         im::qt::PendingFriendListResult result = {}) {
        auto callback = std::move(_pending_callbacks.at(index));
        callback(std::move(result));
    } // completePending：完成指定待处理申请列表请求

    void completeProcess(std::size_t index,
                         im::qt::FriendMutationResult result = {}) {
        auto callback = std::move(_process_callbacks.at(index));
        callback(std::move(result));
    } // completeProcess：完成指定好友申请处理请求

    void completeRemoval(std::size_t index,
                         im::qt::FriendMutationResult result = {}) {
        auto callback = std::move(_removal_callbacks.at(index));
        callback(std::move(result));
    } // completeRemoval：完成指定删除好友请求

    std::vector<QString> _sessions;
    std::vector<QString> _search_keys;
    std::vector<QString> _respondent_ids;
    std::vector<QString> _processed_event_ids;
    std::vector<QString> _applicant_ids;
    std::vector<bool> _agreements;
    std::vector<QString> _removed_user_ids;
    std::vector<im::qt::FriendListCallback> _friend_callbacks;
    std::vector<im::qt::FriendListCallback> _search_callbacks;
    std::vector<im::qt::FriendMutationCallback> _application_callbacks;
    std::vector<im::qt::PendingFriendListCallback> _pending_callbacks;
    std::vector<im::qt::FriendMutationCallback> _process_callbacks;
    std::vector<im::qt::FriendMutationCallback> _removal_callbacks;
};

im::qt::FriendUser User(QString id, QString nickname = QStringLiteral("用户")) {
    im::qt::FriendUser user;
    user.userId = std::move(id);
    user.nickname = std::move(nickname);
    return user;
} // User：构造控制器测试使用的好友域用户

im::qt::FriendListResult Users(std::initializer_list<im::qt::FriendUser> users) {
    im::qt::FriendListResult result;
    result.users = QList<im::qt::FriendUser>(users);
    return result;
} // Users：构造成功好友或搜索列表结果

im::qt::FriendListResult Failure(QString message) {
    im::qt::FriendListResult result;
    result.error.code = im::qt::ClientErrorCode::Business;
    result.error.message = std::move(message);
    return result;
} // Failure：构造可展示并重试的好友域失败

im::qt::PendingFriendApplication Pending(QString eventId,
                                         QString userId,
                                         QString nickname =
                                             QStringLiteral("申请人")) {
    im::qt::PendingFriendApplication application;
    application.eventId = std::move(eventId);
    application.sender = User(std::move(userId), std::move(nickname));
    return application;
} // Pending：构造控制器测试使用的待处理申请

im::qt::PendingFriendListResult PendingList(
    std::initializer_list<im::qt::PendingFriendApplication> applications) {
    im::qt::PendingFriendListResult result;
    result.applications =
        QList<im::qt::PendingFriendApplication>(applications);
    return result;
} // PendingList：构造成功待处理申请列表结果

class FriendControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void loadsEmptyFriendsAndRetriesFailure();
    void debouncesSearchAndRejectsOlderResponse();
    void confirmsApplicationBeforeLockingTarget();
    void clearsLateCallbacksAcrossAccounts();
    void mergesNotificationsOverInflightSnapshots();
    void processesAndRemovesOnlyAfterSuccess();
};

void FriendControllerTest::loadsEmptyFriendsAndRetriesFailure() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);

    controller.start(QStringLiteral("session-1"));
    QCOMPARE(controller.listState(),
             im::qt::FriendController::ListState::Loading);
    service.completeFriends(0, Failure(QStringLiteral("关系库暂不可用")));
    QCOMPARE(controller.listState(),
             im::qt::FriendController::ListState::Failed);
    controller.retryFriends();
    QCOMPARE(service._friend_callbacks.size(), 2U);
    service.completeFriends(1, Users({}));
    QCOMPARE(controller.listState(),
             im::qt::FriendController::ListState::Ready);
    QVERIFY(controller.friends().isEmpty());
    QVERIFY(controller.listMessage().contains(QStringLiteral("还没有好友")));
} // loadsEmptyFriendsAndRetriesFailure：验证列表故障可重试且成功空列表有独立空态

void FriendControllerTest::debouncesSearchAndRejectsOlderResponse() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);
    controller.start(QStringLiteral("session-2"));
    service.completeFriends(0, Users({}));

    controller.setSearchText(QStringLiteral(" old "));
    QCOMPARE(controller.searchState(),
             im::qt::FriendController::SearchState::Debouncing);
    controller.searchNow();
    controller.setSearchText(QStringLiteral("new"));
    controller.searchNow();
    QCOMPARE(service._search_keys.size(), 2U);
    QCOMPARE(service._search_keys.at(0), QStringLiteral("old"));
    QCOMPARE(service._search_keys.at(1), QStringLiteral("new"));

    service.completeSearch(1, Users({User(QStringLiteral("new-user"))}));
    service.completeSearch(0, Users({User(QStringLiteral("old-user"))}));
    QCOMPARE(controller.searchResults().size(), 1);
    QCOMPARE(controller.searchResults().front().userId,
             QStringLiteral("new-user"));
} // debouncesSearchAndRejectsOlderResponse：验证关键词规范化且旧响应不能覆盖新结果

void FriendControllerTest::confirmsApplicationBeforeLockingTarget() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);
    controller.start(QStringLiteral("session-3"));
    service.completeFriends(0, Users({}));
    controller.setSearchText(QStringLiteral("target"));
    controller.searchNow();
    service.completeSearch(0, Users({User(QStringLiteral("target-user"))}));

    QVERIFY(controller.sendApplication(QStringLiteral("target-user")));
    QVERIFY(!controller.sendApplication(QStringLiteral("target-user")));
    QCOMPARE(controller.applicationState(QStringLiteral("target-user")),
             im::qt::FriendController::ApplicationState::Submitting);
    im::qt::FriendMutationResult failed;
    failed.error.code = im::qt::ClientErrorCode::Business;
    failed.error.message = QStringLiteral("同方向好友申请已存在");
    service.completeApplication(0, std::move(failed));
    QCOMPARE(controller.applicationState(QStringLiteral("target-user")),
             im::qt::FriendController::ApplicationState::Failed);

    QVERIFY(controller.sendApplication(QStringLiteral("target-user")));
    service.completeApplication(1);
    QCOMPARE(controller.applicationState(QStringLiteral("target-user")),
             im::qt::FriendController::ApplicationState::Succeeded);
    QVERIFY(!controller.sendApplication(QStringLiteral("target-user")));
    QVERIFY(controller.friends().isEmpty());
} // confirmsApplicationBeforeLockingTarget：验证失败恢复、成功去重且不提前加入好友

void FriendControllerTest::clearsLateCallbacksAcrossAccounts() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);
    controller.start(QStringLiteral("old-session"));
    controller.clear();
    controller.start(QStringLiteral("new-session"));
    service.completeFriends(1, Users({User(QStringLiteral("new-user"))}));
    service.completeFriends(0, Users({User(QStringLiteral("old-user"))}));

    QCOMPARE(controller.friends().size(), 1);
    QCOMPARE(controller.friends().front().userId,
             QStringLiteral("new-user"));
    QCOMPARE(service._sessions.at(2), QStringLiteral("new-session"));
} // clearsLateCallbacksAcrossAccounts：验证切换账号会作废旧 Session 的迟到好友响应

void FriendControllerTest::mergesNotificationsOverInflightSnapshots() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);
    controller.start(QStringLiteral("session-race"));

    QVERIFY(controller.applyIncomingApplication(
        Pending(QStringLiteral("event-new"), QStringLiteral("applicant"))));
    QVERIFY(controller.applyApplicationProcessed(
        QStringLiteral("event-out"), true,
        User(QStringLiteral("new-friend"), QStringLiteral("新好友"))));
    QVERIFY(controller.applyFriendRemoved(QStringLiteral("old-friend")));
    service.completeFriends(
        0, Users({User(QStringLiteral("old-friend"), QStringLiteral("旧好友"))}));
    service.completePending(0, PendingList({}));

    QCOMPARE(controller.friends().size(), 1);
    QCOMPARE(controller.friends().front().userId,
             QStringLiteral("new-friend"));
    QCOMPARE(controller.pendingApplications().size(), 1);
    QCOMPARE(controller.pendingApplications().front().eventId,
             QStringLiteral("event-new"));
} // mergesNotificationsOverInflightSnapshots：验证迟到快照不能覆盖通知增量或复活删除好友

void FriendControllerTest::processesAndRemovesOnlyAfterSuccess() {
    FakeFriendService service;
    im::qt::FriendController controller(&service);
    controller.start(QStringLiteral("session-write"));
    service.completeFriends(
        0, Users({User(QStringLiteral("friend-1"), QStringLiteral("好友一"))}));
    service.completePending(
        0, PendingList({Pending(QStringLiteral("event-1"),
                                QStringLiteral("applicant-1"))}));

    QVERIFY(controller.processApplication(QStringLiteral("event-1"), true));
    QCOMPARE(controller.pendingApplications().size(), 1);
    im::qt::FriendMutationResult failed;
    failed.error.code = im::qt::ClientErrorCode::Business;
    failed.error.message = QStringLiteral("事件已失效");
    service.completeProcess(0, failed);
    QCOMPARE(controller.pendingApplications().size(), 1);
    QVERIFY(controller.processApplication(QStringLiteral("event-1"), true));
    service.completeProcess(1);
    QVERIFY(controller.pendingApplications().isEmpty());
    QVERIFY(controller.isFriend(QStringLiteral("applicant-1")));
    QVERIFY(controller.applyIncomingApplication(
        Pending(QStringLiteral("event-1"),
                QStringLiteral("applicant-1"))));
    QVERIFY(controller.pendingApplications().isEmpty());

    QVERIFY(controller.removeFriend(QStringLiteral("friend-1")));
    QVERIFY(controller.isFriend(QStringLiteral("friend-1")));
    service.completeRemoval(0, failed);
    QVERIFY(controller.isFriend(QStringLiteral("friend-1")));
    QVERIFY(controller.removeFriend(QStringLiteral("friend-1")));
    service.completeRemoval(1);
    QVERIFY(!controller.isFriend(QStringLiteral("friend-1")));
} // processesAndRemovesOnlyAfterSuccess：验证写失败不改本地且旧申请通知不能复活已处理事件

} // namespace

QTEST_MAIN(FriendControllerTest)

#include "friend_controller_test.moc"
