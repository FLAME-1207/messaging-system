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

    std::vector<QString> _sessions;
    std::vector<QString> _search_keys;
    std::vector<QString> _respondent_ids;
    std::vector<im::qt::FriendListCallback> _friend_callbacks;
    std::vector<im::qt::FriendListCallback> _search_callbacks;
    std::vector<im::qt::FriendMutationCallback> _application_callbacks;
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

class FriendControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void loadsEmptyFriendsAndRetriesFailure();
    void debouncesSearchAndRejectsOlderResponse();
    void confirmsApplicationBeforeLockingTarget();
    void clearsLateCallbacksAcrossAccounts();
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
    QCOMPARE(service._sessions.at(1), QStringLiteral("new-session"));
} // clearsLateCallbacksAcrossAccounts：验证切换账号会作废旧 Session 的迟到好友响应

} // namespace

QTEST_MAIN(FriendControllerTest)

#include "friend_controller_test.moc"
