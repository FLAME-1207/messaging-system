#include "im/qt/app_config.h"
#include "im/qt/app_window.h"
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
    void login(QString nickname,
               QString password,
               im::qt::AuthCallback callback) override {
        _nickname = std::move(nickname);
        _password = std::move(password);
        _login_callback = std::move(callback);
        ++_login_count;
    } // login：记录登录参数并保留回调以模拟未完成请求

    void registerUser(QString nickname,
                      QString password,
                      im::qt::AuthCallback callback) override {
        _nickname = std::move(nickname);
        _password = std::move(password);
        _register_callback = std::move(callback);
        ++_register_count;
    } // registerUser：记录注册参数并保留回调以控制完成时机

    void completeLogin(QString sessionId) {
        auto callback = std::move(_login_callback);
        callback({{}, std::move(sessionId)});
    } // completeLogin：用指定 Session 完成当前登录请求

    void failLogin(QString message) {
        im::qt::AuthResult result;
        result.error.code = im::qt::ClientErrorCode::Business;
        result.error.message = std::move(message);
        auto callback = std::move(_login_callback);
        callback(std::move(result));
    } // failLogin：用业务错误完成当前登录请求

    void completeRegister() {
        auto callback = std::move(_register_callback);
        callback({});
    } // completeRegister：成功完成当前注册请求且不生成 Session

    [[nodiscard]] int loginCount() const {
        return _login_count;
    } // loginCount：返回收到的登录请求数量

    [[nodiscard]] int registerCount() const {
        return _register_count;
    } // registerCount：返回收到的注册请求数量

private:
    QString _nickname;
    QString _password;
    im::qt::AuthCallback _login_callback;
    im::qt::AuthCallback _register_callback;
    int _login_count = 0;
    int _register_count = 0;
};

class AuthFlowTest final : public QObject {
    Q_OBJECT

private slots:
    void rejectsInvalidInputWithoutCallingService();
    void acceptsLengthBoundaries();
    void blocksDuplicateLoginAndPreservesSessionOnFailure();
    void registrationReturnsToLoginWithoutSession();
    void pageReflectsModeBusyAndRegistrationCompletion();
    void windowShowsOverviewAfterLogin();
};

void AuthFlowTest::rejectsInvalidInputWithoutCallingService() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);

    controller.submit(QString{}, QString{});
    QVERIFY(controller.messageIsError());
    QCOMPARE(service.loginCount(), 0);

    controller.submit(QStringLiteral("ab"), QStringLiteral("abc123"));
    QVERIFY(controller.messageIsError());
    QCOMPARE(service.loginCount(), 0);

    controller.submit(QStringLiteral("valid_user"), QStringLiteral("含中文123"));
    QVERIFY(controller.messageIsError());
    QCOMPARE(service.loginCount(), 0);

    controller.submit(QStringLiteral("abcdefghijklmnop"),
                      QStringLiteral("abc123"));
    QVERIFY(controller.messageIsError());
    QCOMPARE(service.loginCount(), 0);

    controller.toggleMode();
    controller.submit(QStringLiteral("valid_user"), QStringLiteral("abc123"),
                      QStringLiteral("different"));
    QVERIFY(controller.messageIsError());
    QCOMPARE(service.registerCount(), 0);
} // rejectsInvalidInputWithoutCallingService：验证非法和不一致输入不会到达 API

void AuthFlowTest::acceptsLengthBoundaries() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);

    controller.submit(QStringLiteral("abc"), QStringLiteral("abc123"));
    QCOMPARE(service.loginCount(), 1);
    service.completeLogin(QStringLiteral("minimum-session"));

    controller.submit(QStringLiteral("abcdefghijklmno"),
                      QStringLiteral("abcdefghijkl123"));
    QCOMPARE(service.loginCount(), 2);
    service.completeLogin(QStringLiteral("maximum-session"));
    QCOMPARE(controller.sessionId(), QStringLiteral("maximum-session"));
} // acceptsLengthBoundaries：验证服务器允许的用户名和密码最小最大长度都可提交

void AuthFlowTest::blocksDuplicateLoginAndPreservesSessionOnFailure() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    QSignalSpy authenticated(&controller, &im::qt::AuthController::authenticated);

    controller.submit(QStringLiteral("alice"), QStringLiteral("abc123"));
    QVERIFY(controller.isBusy());
    controller.submit(QStringLiteral("alice"), QStringLiteral("abc123"));
    QCOMPARE(service.loginCount(), 1);
    service.completeLogin(QStringLiteral("session-one"));

    QVERIFY(!controller.isBusy());
    QCOMPARE(controller.sessionId(), QStringLiteral("session-one"));
    QCOMPARE(authenticated.count(), 1);

    controller.submit(QStringLiteral("alice"), QStringLiteral("wrong1"));
    service.failLogin(QStringLiteral("用户名或密码错误"));
    QCOMPARE(controller.sessionId(), QStringLiteral("session-one"));
    QVERIFY(controller.messageIsError());
} // blocksDuplicateLoginAndPreservesSessionOnFailure：验证 busy 去重且失败不污染已有 Session

void AuthFlowTest::registrationReturnsToLoginWithoutSession() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    QSignalSpy registered(
        &controller, &im::qt::AuthController::registrationSucceeded);

    controller.toggleMode();
    controller.submit(QStringLiteral("new-user"), QStringLiteral("abc123"),
                      QStringLiteral("abc123"));
    QVERIFY(controller.isBusy());
    service.completeRegister();

    QCOMPARE(registered.count(), 1);
    QCOMPARE(controller.mode(), im::qt::AuthController::Mode::Login);
    QVERIFY(controller.sessionId().isEmpty());
    QVERIFY(!controller.messageIsError());
} // registrationReturnsToLoginWithoutSession：验证注册成功只返回登录模式且不创建 Session

void AuthFlowTest::pageReflectsModeBusyAndRegistrationCompletion() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    im::qt::AuthPage page(&controller);
    auto* nickname = page.findChild<QLineEdit*>(QStringLiteral("nicknameEdit"));
    auto* password = page.findChild<QLineEdit*>(QStringLiteral("passwordEdit"));
    auto* confirmation =
        page.findChild<QLineEdit*>(QStringLiteral("confirmationEdit"));
    auto* submit =
        page.findChild<QPushButton*>(QStringLiteral("authSubmitButton"));
    auto* switchButton =
        page.findChild<QPushButton*>(QStringLiteral("authSwitchButton"));
    QVERIFY(nickname && password && confirmation && submit && switchButton);
    QVERIFY(confirmation->isHidden());

    QTest::mouseClick(switchButton, Qt::LeftButton);
    QVERIFY(!confirmation->isHidden());
    nickname->setText(QStringLiteral("new-user"));
    password->setText(QStringLiteral("abc123"));
    confirmation->setText(QStringLiteral("abc123"));
    QTest::mouseClick(submit, Qt::LeftButton);
    QVERIFY(!submit->isEnabled());
    QCOMPARE(service.registerCount(), 1);

    service.completeRegister();
    QVERIFY(confirmation->isHidden());
    QVERIFY(password->text().isEmpty());
    QVERIFY(confirmation->text().isEmpty());
    QVERIFY(submit->isEnabled());
} // pageReflectsModeBusyAndRegistrationCompletion：验证页面切换、busy 禁用和注册后清密

void AuthFlowTest::windowShowsOverviewAfterLogin() {
    FakeAuthService service;
    im::qt::AuthController controller(&service);
    im::qt::AppWindow window(im::qt::AppConfig::defaults(), &controller);
    QCOMPARE(window.currentPageIndex(), 0);

    controller.submit(QStringLiteral("alice"), QStringLiteral("abc123"));
    service.completeLogin(QStringLiteral("session-id"));

    QCOMPARE(window.currentPageIndex(), 1);
    QCOMPARE(controller.sessionId(), QStringLiteral("session-id"));
} // windowShowsOverviewAfterLogin：验证登录成功信号驱动主窗口进入概览页

} // namespace

QTEST_MAIN(AuthFlowTest)

#include "auth_flow_test.moc"
