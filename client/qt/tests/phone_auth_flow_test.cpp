#include "im/qt/auth_controller.h"
#include "im/qt/auth_page.h"
#include "im/qt/auth_service.h"

#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include <utility>

namespace {

class FakeAuthService final : public im::qt::AuthService {
public:
    void login(QString, QString, im::qt::AuthCallback callback) override {
        callback({});
    } // login：为手机号状态机测试提供未使用的用户名登录实现

    void registerUser(QString, QString,
                      im::qt::AuthCallback callback) override {
        callback({});
    } // registerUser：为手机号状态机测试提供未使用的用户名注册实现

    void requestPhoneCode(QString phone,
                          im::qt::PhoneCodeCallback callback) override {
        _last_phone = std::move(phone);
        _code_callback = std::move(callback);
        ++_code_request_count;
    } // requestPhoneCode：记录手机号并保留验证码签发回调

    void phoneLogin(QString phone,
                    QString verifyCodeId,
                    QString verifyCode,
                    im::qt::AuthCallback callback) override {
        saveCredential(std::move(phone), std::move(verifyCodeId),
                       std::move(verifyCode));
        _login_callback = std::move(callback);
        ++_phone_login_count;
    } // phoneLogin：记录手机号登录凭证并保留完成回调

    void phoneRegister(QString phone,
                       QString verifyCodeId,
                       QString verifyCode,
                       im::qt::AuthCallback callback) override {
        saveCredential(std::move(phone), std::move(verifyCodeId),
                       std::move(verifyCode));
        _register_callback = std::move(callback);
        ++_phone_register_count;
    } // phoneRegister：记录手机号注册凭证并保留完成回调

    void completeCode(QString verifyCodeId) {
        auto callback = std::move(_code_callback);
        callback({{}, std::move(verifyCodeId)});
    } // completeCode：用指定非敏感凭证 ID 完成验证码签发请求

    void failCode(QString message) {
        im::qt::PhoneCodeResult result;
        result.error.code = im::qt::ClientErrorCode::Business;
        result.error.message = std::move(message);
        auto callback = std::move(_code_callback);
        callback(std::move(result));
    } // failCode：用业务错误完成验证码签发请求

    void completeLogin(QString sessionId) {
        auto callback = std::move(_login_callback);
        callback({{}, std::move(sessionId)});
    } // completeLogin：用指定 Session 成功完成手机号登录

    void failLogin(QString message) {
        im::qt::AuthResult result;
        result.error.code = im::qt::ClientErrorCode::Business;
        result.error.message = std::move(message);
        auto callback = std::move(_login_callback);
        callback(std::move(result));
    } // failLogin：用业务错误完成手机号登录

    void completeRegister() {
        auto callback = std::move(_register_callback);
        callback({});
    } // completeRegister：成功完成不创建 Session 的手机号注册

    [[nodiscard]] int codeRequestCount() const {
        return _code_request_count;
    } // codeRequestCount：返回验证码签发请求次数

    [[nodiscard]] int phoneLoginCount() const {
        return _phone_login_count;
    } // phoneLoginCount：返回手机号登录请求次数

    [[nodiscard]] int phoneRegisterCount() const {
        return _phone_register_count;
    } // phoneRegisterCount：返回手机号注册请求次数

    [[nodiscard]] const QString& lastPhone() const {
        return _last_phone;
    } // lastPhone：返回最近一次请求携带的手机号

    [[nodiscard]] const QString& lastCodeId() const {
        return _last_code_id;
    } // lastCodeId：返回最近一次提交携带的验证码凭证 ID

    [[nodiscard]] const QString& lastCode() const {
        return _last_code;
    } // lastCode：返回最近一次提交携带的用户输入验证码

private:
    void saveCredential(QString phone,
                        QString verifyCodeId,
                        QString verifyCode) {
        _last_phone = std::move(phone);
        _last_code_id = std::move(verifyCodeId);
        _last_code = std::move(verifyCode);
    } // saveCredential：统一保存手机号注册和登录收到的测试凭证

    QString _last_phone;
    QString _last_code_id;
    QString _last_code;
    im::qt::PhoneCodeCallback _code_callback;
    im::qt::AuthCallback _login_callback;
    im::qt::AuthCallback _register_callback;
    int _code_request_count = 0;
    int _phone_login_count = 0;
    int _phone_register_count = 0;
};

class PhoneAuthFlowTest final : public QObject {
    Q_OBJECT

private slots:
    void rejectsInvalidPhoneAndCodeWithoutServiceCalls();
    void bindsSuccessfulCodeAndInvalidatesItWhenPhoneChanges();
    void codeFailureAndEmptyIdDoNotStartCooldown();
    void ignoresResponseAfterPhoneChangesDuringRequest();
    void loginFailurePreservesCredentialAndSuccessCreatesSession();
    void registrationClearsCredentialAndReturnsToPhoneLogin();
    void pageSwitchesMethodAndReflectsPhoneRequestState();
};

void PhoneAuthFlowTest::rejectsInvalidPhoneAndCodeWithoutServiceCalls() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    controller.toggleMethod();

    controller.requestPhoneCode(QStringLiteral("12800138000"));
    QCOMPARE(service.codeRequestCount(), 0);
    QVERIFY(controller.messageIsError());
    controller.requestPhoneCode(QStringLiteral("1380013800a"));
    QCOMPARE(service.codeRequestCount(), 0);

    controller.submitPhone(QStringLiteral("13800138000"),
                           QStringLiteral("123"));
    QCOMPARE(service.phoneLoginCount(), 0);
    controller.submitPhone(QStringLiteral("13800138000"),
                           QStringLiteral("12a4"));
    QCOMPARE(service.phoneLoginCount(), 0);
} // rejectsInvalidPhoneAndCodeWithoutServiceCalls：验证手机号和验证码边界在本地拦截

void PhoneAuthFlowTest::bindsSuccessfulCodeAndInvalidatesItWhenPhoneChanges() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    controller.toggleMethod();

    controller.requestPhoneCode(QStringLiteral("13800138000"));
    QVERIFY(controller.isRequestingPhoneCode());
    controller.requestPhoneCode(QStringLiteral("13800138000"));
    QCOMPARE(service.codeRequestCount(), 1);
    service.completeCode(QStringLiteral("credential-one"));

    QVERIFY(controller.hasPhoneCredential());
    QCOMPARE(controller.issuedPhone(), QStringLiteral("13800138000"));
    QCOMPARE(controller.phoneCodeCooldown(), 60);
    controller.toggleMode();
    controller.toggleMethod();
    controller.toggleMethod();
    QVERIFY(controller.hasPhoneCredential());

    controller.updatePhoneNumber(QStringLiteral("13900139000"));
    QVERIFY(!controller.hasPhoneCredential());
    QCOMPARE(controller.phoneCodeCooldown(), 0);
} // bindsSuccessfulCodeAndInvalidatesItWhenPhoneChanges：验证绑定、模式保留和改号作废语义

void PhoneAuthFlowTest::codeFailureAndEmptyIdDoNotStartCooldown() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    controller.requestPhoneCode(QStringLiteral("13800138000"));
    service.failCode(QStringLiteral("请求过于频繁"));
    QCOMPARE(controller.phoneCodeCooldown(), 0);
    QVERIFY(!controller.hasPhoneCredential());

    controller.requestPhoneCode(QStringLiteral("13800138000"));
    service.completeCode({});
    QCOMPARE(controller.phoneCodeCooldown(), 0);
    QVERIFY(controller.messageIsError());
} // codeFailureAndEmptyIdDoNotStartCooldown：验证失败或空 ID 不产生虚假冷却

void PhoneAuthFlowTest::ignoresResponseAfterPhoneChangesDuringRequest() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    controller.requestPhoneCode(QStringLiteral("13800138000"));
    controller.updatePhoneNumber(QStringLiteral("13900139000"));
    QVERIFY(!controller.isBusy());
    service.completeCode(QStringLiteral("late-credential"));

    QVERIFY(!controller.hasPhoneCredential());
    QCOMPARE(controller.phoneCodeCooldown(), 0);
    QCOMPARE(controller.issuedPhone(), QString{});
} // ignoresResponseAfterPhoneChangesDuringRequest：验证迟到响应不能覆盖新手机号状态

void PhoneAuthFlowTest::loginFailurePreservesCredentialAndSuccessCreatesSession() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    QSignalSpy authenticated(&controller, &im::qt::AuthController::authenticated);
    controller.toggleMethod();
    controller.requestPhoneCode(QStringLiteral("13800138000"));
    service.completeCode(QStringLiteral("credential-one"));

    controller.submitPhone(QStringLiteral("13800138000"),
                           QStringLiteral("4827"));
    QCOMPARE(service.lastCodeId(), QStringLiteral("credential-one"));
    service.failLogin(QStringLiteral("手机号或验证码错误"));
    QVERIFY(controller.hasPhoneCredential());
    QVERIFY(controller.sessionId().isEmpty());

    controller.submitPhone(QStringLiteral("13800138000"),
                           QStringLiteral("4827"));
    QCOMPARE(service.phoneLoginCount(), 2);
    service.completeLogin(QStringLiteral("phone-session"));
    QCOMPARE(controller.sessionId(), QStringLiteral("phone-session"));
    QCOMPARE(authenticated.count(), 1);
    QVERIFY(!controller.hasPhoneCredential());
} // loginFailurePreservesCredentialAndSuccessCreatesSession：验证失败可重试且成功复用统一 Session

void PhoneAuthFlowTest::registrationClearsCredentialAndReturnsToPhoneLogin() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    QSignalSpy registered(
        &controller, &im::qt::AuthController::registrationSucceeded);
    controller.toggleMethod();
    controller.toggleMode();
    controller.requestPhoneCode(QStringLiteral("13900139000"));
    service.completeCode(QStringLiteral("register-credential"));

    controller.submitPhone(QStringLiteral("13900139000"),
                           QStringLiteral("1936"));
    QCOMPARE(service.phoneRegisterCount(), 1);
    service.completeRegister();

    QCOMPARE(controller.mode(), im::qt::AuthController::Mode::Login);
    QCOMPARE(controller.method(), im::qt::AuthController::Method::Phone);
    QVERIFY(!controller.hasPhoneCredential());
    QVERIFY(controller.phoneCodeCooldown() > 0);
    QVERIFY(controller.sessionId().isEmpty());
    QCOMPARE(registered.count(), 1);
} // registrationClearsCredentialAndReturnsToPhoneLogin：验证手机号注册成功不创建 Session 并要求新凭证

void PhoneAuthFlowTest::pageSwitchesMethodAndReflectsPhoneRequestState() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    im::qt::AuthPage page(&controller);
    page.show();
    auto* method = page.findChild<QPushButton*>(
        QStringLiteral("authMethodButton"));
    auto* phone = page.findChild<QLineEdit*>(QStringLiteral("phoneEdit"));
    auto* code = page.findChild<QLineEdit*>(QStringLiteral("verifyCodeEdit"));
    auto* send = page.findChild<QPushButton*>(
        QStringLiteral("phoneCodeButton"));
    QVERIFY(method && phone && code && send);

    QTest::mouseClick(method, Qt::LeftButton);
    QVERIFY(phone->isVisible());
    QVERIFY(code->isVisible());
    phone->setText(QStringLiteral("13800138000"));
    QTest::mouseClick(send, Qt::LeftButton);
    QVERIFY(!send->isEnabled());
    service.completeCode(QStringLiteral("page-credential"));
    QCOMPARE(send->text(), QStringLiteral("60 秒"));
    QVERIFY(!send->isEnabled());

    code->setText(QStringLiteral("4827"));
    QTest::mouseClick(method, Qt::LeftButton);
    QVERIFY(code->text().isEmpty());
    QVERIFY(phone->isHidden());
} // pageSwitchesMethodAndReflectsPhoneRequestState：验证页面方式切换、发送状态和明文码清理

} // namespace

QTEST_MAIN(PhoneAuthFlowTest)

#include "phone_auth_flow_test.moc"
