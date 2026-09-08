#include "im/qt/profile_controller.h"
#include "im/qt/profile_service.h"

#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString sessionId,
                             im::qt::ProfileCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _callbacks.push_back(std::move(callback));
    } // fetchCurrentProfile：记录每轮 Session 与回调以控制完成顺序

    void complete(std::size_t index, im::qt::ProfileResult result) {
        auto callback = std::move(_callbacks.at(index));
        callback(std::move(result));
    } // complete：按索引完成指定资料请求以模拟迟到和乱序响应

    [[nodiscard]] int requestCount() const {
        return static_cast<int>(_callbacks.size());
    } // requestCount：返回资料控制器实际发起的请求数量

    [[nodiscard]] const QString& sessionAt(std::size_t index) const {
        return _sessions.at(index);
    } // sessionAt：返回指定请求携带的内存 Session

private:
    std::vector<QString> _sessions;
    std::vector<im::qt::ProfileCallback> _callbacks;
};

im::qt::ProfileResult SuccessProfile(QString userId = QStringLiteral("user-1"),
                                     QString nickname = QStringLiteral("alice")) {
    im::qt::ProfileResult result;
    result.profile.userId = std::move(userId);
    result.profile.nickname = std::move(nickname);
    result.profile.description = QStringLiteral("保持好奇");
    result.profile.phone = QStringLiteral("13800138000");
    result.profile.avatar = QByteArray("A\0B", 3);
    return result;
} // SuccessProfile：构造包含文字和二进制头像的成功资料结果

im::qt::ProfileResult FailureProfile(QString message) {
    im::qt::ProfileResult result;
    result.error.code = im::qt::ClientErrorCode::Business;
    result.error.message = std::move(message);
    return result;
} // FailureProfile：构造可展示并允许重试的资料业务失败

class ProfileControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void loadsProfileAndBlocksDuplicateRequest();
    void rejectsInvalidInputsAndSupportsRetry();
    void ignoresCallbacksFromClearedOrOlderSession();
};

void ProfileControllerTest::loadsProfileAndBlocksDuplicateRequest() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QStringLiteral("session-1"));
    controller.load(QStringLiteral("session-1"));
    QCOMPARE(service.requestCount(), 1);
    QCOMPARE(service.sessionAt(0), QStringLiteral("session-1"));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Loading);

    service.complete(0, SuccessProfile());
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().userId, QStringLiteral("user-1"));
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice"));
    QCOMPARE(controller.profile().avatar, QByteArray("A\0B", 3));
    QVERIFY(!controller.canRetry());
} // loadsProfileAndBlocksDuplicateRequest：验证成功映射和同一在途请求去重

void ProfileControllerTest::rejectsInvalidInputsAndSupportsRetry() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QString{});
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QCOMPARE(service.requestCount(), 0);
    QVERIFY(!controller.canRetry());

    controller.load(QStringLiteral("session-2"));
    service.complete(0, FailureProfile(QStringLiteral("头像文件暂不可用")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QVERIFY(controller.canRetry());
    QCOMPARE(controller.statusText(), QStringLiteral("头像文件暂不可用"));

    controller.retry();
    QCOMPARE(service.requestCount(), 2);
    service.complete(1, SuccessProfile(QStringLiteral("user-2"), QString{}));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QCOMPARE(controller.statusText(),
             QStringLiteral("个人资料响应缺少必要身份字段"));
} // rejectsInvalidInputsAndSupportsRetry：验证空 Session、业务失败重试和缺字段响应边界

void ProfileControllerTest::ignoresCallbacksFromClearedOrOlderSession() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QStringLiteral("old-session"));
    controller.clear();
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Idle);
    controller.load(QStringLiteral("new-session"));
    QCOMPARE(service.requestCount(), 2);

    service.complete(0, SuccessProfile(QStringLiteral("old-user")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Loading);
    QVERIFY(controller.profile().userId.isEmpty());

    service.complete(1, SuccessProfile(QStringLiteral("new-user")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().userId, QStringLiteral("new-user"));
} // ignoresCallbacksFromClearedOrOlderSession：验证清空和新登录代次会隔离旧回调

} // namespace

QTEST_APPLESS_MAIN(ProfileControllerTest)

#include "profile_controller_test.moc"
