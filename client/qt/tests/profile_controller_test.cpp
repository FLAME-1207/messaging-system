#include "im/qt/profile_controller.h"
#include "im/qt/profile_service.h"

#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeProfileService final : public im::qt::ProfileService {
public:
    enum class Mutation {
        Nickname,
        Description,
        Avatar,
        Phone,
    };

    void fetchCurrentProfile(QString sessionId,
                             im::qt::ProfileCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _profile_callbacks.push_back(std::move(callback));
    } // fetchCurrentProfile：记录每轮 Session 与回调以控制读取和自动重查顺序

    void requestProfilePhoneCode(
        QString phone, im::qt::PhoneCodeCallback callback) override {
        _last_phone = std::move(phone);
        _code_callback = std::move(callback);
        ++_code_request_count;
    } // requestProfilePhoneCode：记录资料页验证码手机号并保留可控回调

    void setNickname(QString sessionId,
                     QString nickname,
                     im::qt::ProfileMutationCallback callback) override {
        saveMutation(Mutation::Nickname, std::move(sessionId),
                     std::move(callback));
        _last_text = std::move(nickname);
    } // setNickname：记录昵称修改的 Session、值和回调

    void setDescription(QString sessionId,
                        QString description,
                        im::qt::ProfileMutationCallback callback) override {
        saveMutation(Mutation::Description, std::move(sessionId),
                     std::move(callback));
        _last_text = std::move(description);
    } // setDescription：记录签名修改的 Session、值和回调

    void setAvatar(QString sessionId,
                   QByteArray avatar,
                   im::qt::ProfileMutationCallback callback) override {
        saveMutation(Mutation::Avatar, std::move(sessionId),
                     std::move(callback));
        _last_avatar = std::move(avatar);
    } // setAvatar：记录头像修改的 Session、原始字节和回调

    void setPhone(QString sessionId,
                  QString phone,
                  QString verifyCodeId,
                  QString verifyCode,
                  im::qt::ProfileMutationCallback callback) override {
        saveMutation(Mutation::Phone, std::move(sessionId),
                     std::move(callback));
        _last_phone = std::move(phone);
        _last_code_id = std::move(verifyCodeId);
        _last_code = std::move(verifyCode);
    } // setPhone：记录换绑手机号、凭证和可控回调

    void completeProfile(std::size_t index, im::qt::ProfileResult result) {
        auto callback = std::move(_profile_callbacks.at(index));
        callback(std::move(result));
    } // completeProfile：按索引完成指定资料读取以模拟迟到和乱序响应

    void completeMutation(im::qt::ProfileMutationResult result = {}) {
        auto callback = std::move(_mutation_callback);
        callback(std::move(result));
    } // completeMutation：完成最近一次资料修改请求

    void completeCode(QString verifyCodeId) {
        auto callback = std::move(_code_callback);
        callback({{}, std::move(verifyCodeId)});
    } // completeCode：用非敏感凭证 ID 完成验证码签发

    [[nodiscard]] int profileRequestCount() const {
        return static_cast<int>(_profile_callbacks.size());
    } // profileRequestCount：返回资料读取和自动重查的总请求数

    [[nodiscard]] int mutationCount() const {
        return _mutation_count;
    } // mutationCount：返回四类资料修改的总请求数

    [[nodiscard]] int codeRequestCount() const {
        return _code_request_count;
    } // codeRequestCount：返回资料页验证码签发请求数

    [[nodiscard]] const QString& sessionAt(std::size_t index) const {
        return _sessions.at(index);
    } // sessionAt：返回指定资料读取请求携带的内存 Session

    [[nodiscard]] const QString& lastSession() const {
        return _last_session;
    } // lastSession：返回最近一次修改携带的 Session

    [[nodiscard]] const QString& lastText() const {
        return _last_text;
    } // lastText：返回最近一次昵称或签名修改值

    [[nodiscard]] const QByteArray& lastAvatar() const {
        return _last_avatar;
    } // lastAvatar：返回最近一次头像修改的原始字节

    [[nodiscard]] const QString& lastPhone() const {
        return _last_phone;
    } // lastPhone：返回最近一次验证码或换绑请求手机号

    [[nodiscard]] const QString& lastCodeId() const {
        return _last_code_id;
    } // lastCodeId：返回最近一次换绑请求携带的凭证 ID

private:
    void saveMutation(Mutation mutation,
                      QString sessionId,
                      im::qt::ProfileMutationCallback callback) {
        _last_mutation = mutation;
        _last_session = std::move(sessionId);
        _mutation_callback = std::move(callback);
        ++_mutation_count;
    } // saveMutation：统一保存最近一次修改类型、Session 和回调

    std::vector<QString> _sessions;
    std::vector<im::qt::ProfileCallback> _profile_callbacks;
    im::qt::ProfileMutationCallback _mutation_callback;
    im::qt::PhoneCodeCallback _code_callback;
    Mutation _last_mutation = Mutation::Nickname;
    QString _last_session;
    QString _last_text;
    QByteArray _last_avatar;
    QString _last_phone;
    QString _last_code_id;
    QString _last_code;
    int _mutation_count = 0;
    int _code_request_count = 0;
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

im::qt::ProfileMutationResult FailureMutation(QString message) {
    im::qt::ProfileMutationResult result;
    result.error.code = im::qt::ClientErrorCode::Business;
    result.error.message = std::move(message);
    return result;
} // FailureMutation：构造不会改变本地资料的修改业务失败

void LoadReady(im::qt::ProfileController* controller,
               FakeProfileService* service) {
    controller->load(QStringLiteral("session-1"));
    service->completeProfile(0, SuccessProfile());
} // LoadReady：把资料控制器推进到可编辑的成功状态

class ProfileControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void loadsProfileAndBlocksDuplicateRequest();
    void rejectsInvalidInputsAndSupportsRetry();
    void ignoresCallbacksFromClearedOrOlderSession();
    void validatesAllEditInputsBeforeServiceCalls();
    void acceptsAvatarMinimumAndMaximumByteBoundaries();
    void appliesSuccessfulMutationThenRefreshesAuthoritativeProfile();
    void keepsLocalSuccessWhenAutomaticRefreshFails();
    void bindsPhoneCredentialAndClearsEverythingAcrossAccounts();
    void ignoresPhoneCodeResponseAfterNumberChanges();
};

void ProfileControllerTest::loadsProfileAndBlocksDuplicateRequest() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QStringLiteral("session-1"));
    controller.load(QStringLiteral("session-1"));
    QCOMPARE(service.profileRequestCount(), 1);
    QCOMPARE(service.sessionAt(0), QStringLiteral("session-1"));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Loading);

    service.completeProfile(0, SuccessProfile());
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().userId, QStringLiteral("user-1"));
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice"));
    QCOMPARE(controller.profile().avatar, QByteArray("A\0B", 3));
    QVERIFY(!controller.canRetry());
} // loadsProfileAndBlocksDuplicateRequest：验证成功映射和同一在途读取去重

void ProfileControllerTest::rejectsInvalidInputsAndSupportsRetry() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QString{});
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QCOMPARE(service.profileRequestCount(), 0);
    QVERIFY(!controller.canRetry());

    controller.load(QStringLiteral("session-2"));
    service.completeProfile(0, FailureProfile(QStringLiteral("头像文件暂不可用")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QVERIFY(controller.canRetry());

    controller.retry();
    QCOMPARE(service.profileRequestCount(), 2);
    service.completeProfile(1, SuccessProfile(QStringLiteral("user-2"), QString{}));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Failed);
    QCOMPARE(controller.statusText(),
             QStringLiteral("个人资料响应缺少必要身份字段"));
} // rejectsInvalidInputsAndSupportsRetry：验证空 Session、业务失败重试和缺字段边界

void ProfileControllerTest::ignoresCallbacksFromClearedOrOlderSession() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);

    controller.load(QStringLiteral("old-session"));
    controller.clear();
    controller.load(QStringLiteral("new-session"));
    service.completeProfile(0, SuccessProfile(QStringLiteral("old-user")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Loading);
    QVERIFY(controller.profile().userId.isEmpty());

    service.completeProfile(1, SuccessProfile(QStringLiteral("new-user")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().userId, QStringLiteral("new-user"));
} // ignoresCallbacksFromClearedOrOlderSession：验证清空和新登录代次隔离旧资料回调

void ProfileControllerTest::validatesAllEditInputsBeforeServiceCalls() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);
    LoadReady(&controller, &service);

    controller.submitNickname(QStringLiteral("中abc"));
    controller.submitDescription(QString(65, QLatin1Char('x')));
    controller.submitAvatar({});
    controller.submitAvatar(QByteArray(2 * 1024 * 1024 + 1, 'x'));
    controller.requestPhoneCode(QStringLiteral("12800138000"));
    controller.submitPhone(QStringLiteral("13800138000"), QStringLiteral("12a4"));

    QCOMPARE(service.mutationCount(), 0);
    QCOMPARE(service.codeRequestCount(), 0);
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice"));
} // validatesAllEditInputsBeforeServiceCalls：验证昵称、签名、头像、手机号和验证码边界均本地拦截

void ProfileControllerTest::acceptsAvatarMinimumAndMaximumByteBoundaries() {
    FakeProfileService minimumService;
    im::qt::ProfileController minimumController(&minimumService);
    LoadReady(&minimumController, &minimumService);
    minimumController.submitAvatar(QByteArray(1, 'x'));
    QCOMPARE(minimumService.mutationCount(), 1);
    QCOMPARE(minimumService.lastAvatar().size(), 1);

    FakeProfileService maximumService;
    im::qt::ProfileController maximumController(&maximumService);
    LoadReady(&maximumController, &maximumService);
    maximumController.submitAvatar(QByteArray(2 * 1024 * 1024, 'x'));
    QCOMPARE(maximumService.mutationCount(), 1);
    QCOMPARE(maximumService.lastAvatar().size(), 2 * 1024 * 1024);
} // acceptsAvatarMinimumAndMaximumByteBoundaries：验证服务端允许的 1 字节与 2 MiB 边界可进入 API

void ProfileControllerTest::appliesSuccessfulMutationThenRefreshesAuthoritativeProfile() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);
    LoadReady(&controller, &service);

    controller.submitDescription(QString{});
    QCOMPARE(service.mutationCount(), 1);
    QCOMPARE(service.lastSession(), QStringLiteral("session-1"));
    QCOMPARE(service.lastText(), QString{});
    QVERIFY(controller.isEditBusy());
    service.completeMutation();

    QCOMPARE(controller.profile().description, QString{});
    QCOMPARE(controller.editState(),
             im::qt::ProfileController::EditState::Succeeded);
    QCOMPARE(service.profileRequestCount(), 2);
    auto authoritative = SuccessProfile();
    authoritative.profile.description = QStringLiteral("服务器签名");
    service.completeProfile(1, std::move(authoritative));
    QCOMPARE(controller.profile().description, QStringLiteral("服务器签名"));
    QCOMPARE(controller.editMessage(), QStringLiteral("修改成功，资料已刷新"));
} // appliesSuccessfulMutationThenRefreshesAuthoritativeProfile：验证 3A 本地应用后由权威重查覆盖

void ProfileControllerTest::keepsLocalSuccessWhenAutomaticRefreshFails() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);
    LoadReady(&controller, &service);

    controller.submitNickname(QStringLiteral("alice_new"));
    service.completeMutation();
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice_new"));
    service.completeProfile(1, FailureProfile(QStringLiteral("资料服务暂不可用")));

    QCOMPARE(controller.state(), im::qt::ProfileController::State::Ready);
    QCOMPARE(controller.profile().nickname, QStringLiteral("alice_new"));
    QVERIFY(controller.canRetry());
    QVERIFY(!controller.editMessageIsError());
    QCOMPARE(controller.editMessage(),
             QStringLiteral("修改成功，资料刷新失败，可重新加载"));
} // keepsLocalSuccessWhenAutomaticRefreshFails：验证写成功读回失败不回滚或误报写失败

void ProfileControllerTest::bindsPhoneCredentialAndClearsEverythingAcrossAccounts() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);
    LoadReady(&controller, &service);

    controller.requestPhoneCode(QStringLiteral("13900139000"));
    service.completeCode(QStringLiteral("profile-code-id"));
    QVERIFY(controller.hasPhoneCredential());
    QCOMPARE(controller.phoneCodeCooldown(), 60);
    controller.submitPhone(QStringLiteral("13900139000"), QStringLiteral("4827"));
    QCOMPARE(service.lastCodeId(), QStringLiteral("profile-code-id"));
    service.completeMutation(FailureMutation(QStringLiteral("手机号或验证码错误")));
    QVERIFY(controller.hasPhoneCredential());

    controller.submitPhone(QStringLiteral("13900139000"), QStringLiteral("4827"));
    service.completeMutation();
    QCOMPARE(controller.profile().phone, QStringLiteral("13900139000"));
    QVERIFY(!controller.hasPhoneCredential());
    QVERIFY(controller.phoneCodeCooldown() > 0);

    controller.clear();
    QVERIFY(!controller.hasPhoneCredential());
    QCOMPARE(controller.phoneCodeCooldown(), 0);
    QCOMPARE(controller.editState(), im::qt::ProfileController::EditState::Idle);
    service.completeProfile(1, SuccessProfile(QStringLiteral("stale-user")));
    QCOMPARE(controller.state(), im::qt::ProfileController::State::Idle);
    QVERIFY(controller.profile().userId.isEmpty());
} // bindsPhoneCredentialAndClearsEverythingAcrossAccounts：验证换绑重试、成功消费和跨账号迟到清理

void ProfileControllerTest::ignoresPhoneCodeResponseAfterNumberChanges() {
    FakeProfileService service;
    im::qt::ProfileController controller(&service);
    LoadReady(&controller, &service);

    controller.requestPhoneCode(QStringLiteral("13900139000"));
    controller.updatePhoneNumber(QStringLiteral("13700137000"));
    QVERIFY(!controller.isEditBusy());
    service.completeCode(QStringLiteral("late-code-id"));

    QVERIFY(!controller.hasPhoneCredential());
    QCOMPARE(controller.phoneCodeCooldown(), 0);
    QCOMPARE(controller.issuedPhone(), QString{});
} // ignoresPhoneCodeResponseAfterNumberChanges：验证手机号变化后迟到凭证不能污染新输入

} // namespace

QTEST_APPLESS_MAIN(ProfileControllerTest)

#include "profile_controller_test.moc"
