#include "gateway.qpb.h"
#include "im/qt/app_config.h"
#include "im/qt/app_window.h"
#include "im/qt/auth_controller.h"
#include "im/qt/auth_page.h"
#include "im/qt/auth_service.h"
#include "im/qt/profile_controller.h"
#include "im/qt/profile_service.h"
#include "im/qt/realtime_controller.h"
#include "im/qt/websocket_transport.h"

#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QProtobufSerializer>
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

    void requestPhoneCode(QString,
                          im::qt::PhoneCodeCallback callback) override {
        im::qt::PhoneCodeResult result;
        result.error.code = im::qt::ClientErrorCode::InvalidRequest;
        result.error.message = QStringLiteral("当前测试未配置手机号认证");
        callback(std::move(result));
    } // requestPhoneCode：为用户名认证测试提供不会悬空的手机号签发实现

    void phoneLogin(QString,
                    QString,
                    QString,
                    im::qt::AuthCallback callback) override {
        im::qt::AuthResult result;
        result.error.code = im::qt::ClientErrorCode::InvalidRequest;
        result.error.message = QStringLiteral("当前测试未配置手机号认证");
        callback(std::move(result));
    } // phoneLogin：为用户名认证测试提供明确失败的手机号登录实现

    void phoneRegister(QString,
                       QString,
                       QString,
                       im::qt::AuthCallback callback) override {
        im::qt::AuthResult result;
        result.error.code = im::qt::ClientErrorCode::InvalidRequest;
        result.error.message = QStringLiteral("当前测试未配置手机号认证");
        callback(std::move(result));
    } // phoneRegister：为用户名认证测试提供明确失败的手机号注册实现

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

class FakeWebSocketTransport final : public im::qt::WebSocketTransport {
public:
    void open(const QUrl&, im::qt::WebSocketCallbacks callbacks) override {
        _callbacks = std::move(callbacks);
        ++_open_count;
    } // open：保存窗口联调测试所需的当前连接回调

    bool sendBinaryMessage(const QByteArray& message) override {
        _message = message;
        return true;
    } // sendBinaryMessage：记录窗口触发的鉴权首帧并模拟发送成功

    void close() override {
    } // close：窗口联调 fake 无需真实关闭套接字

    void authenticateSuccessfully() {
        _callbacks.connected();
        bite_im::ClientAuthenticationReq request;
        QProtobufSerializer serializer;
        request.deserialize(&serializer, _message);
        bite_im::ClientAuthenticationRsp response;
        response.setRequestId(request.requestId());
        response.setSuccess(true);
        _callbacks.binaryMessageReceived(response.serialize(&serializer));
    } // authenticateSuccessfully：根据客户端请求号构造匹配的成功鉴权响应

    void disconnect() {
        _callbacks.disconnected();
    } // disconnect：模拟已经 Ready 的网关连接断开

    void failConnection() {
        _callbacks.errorOccurred(QStringLiteral("连接被拒绝"));
    } // failConnection：模拟鉴权前的网络连接失败

    [[nodiscard]] int openCount() const {
        return _open_count;
    } // openCount：返回窗口登录后实际发起的 WebSocket 连接次数

private:
    im::qt::WebSocketCallbacks _callbacks;
    QByteArray _message;
    int _open_count = 0;
};

class FakeProfileService final : public im::qt::ProfileService {
public:
    void fetchCurrentProfile(QString sessionId,
                             im::qt::ProfileCallback callback) override {
        _session_id = std::move(sessionId);
        _callback = std::move(callback);
        ++_request_count;
    } // fetchCurrentProfile：记录窗口触发资料加载的时机和 Session

    void requestProfilePhoneCode(
        QString, im::qt::PhoneCodeCallback callback) override {
        callback({});
    } // requestProfilePhoneCode：为窗口旧流程测试提供未使用的验证码实现

    void setNickname(QString, QString,
                     im::qt::ProfileMutationCallback callback) override {
        callback({});
    } // setNickname：为窗口旧流程测试提供未使用的昵称修改实现

    void setDescription(QString, QString,
                        im::qt::ProfileMutationCallback callback) override {
        callback({});
    } // setDescription：为窗口旧流程测试提供未使用的签名修改实现

    void setAvatar(QString, QByteArray,
                   im::qt::ProfileMutationCallback callback) override {
        callback({});
    } // setAvatar：为窗口旧流程测试提供未使用的头像修改实现

    void setPhone(QString, QString, QString, QString,
                  im::qt::ProfileMutationCallback callback) override {
        callback({});
    } // setPhone：为窗口旧流程测试提供未使用的手机号换绑实现

    void complete(im::qt::UserProfile profile) {
        auto callback = std::move(_callback);
        callback({{}, std::move(profile)});
    } // complete：使用指定资料成功完成窗口当前请求

    void fail(QString message) {
        im::qt::ProfileResult result;
        result.error.code = im::qt::ClientErrorCode::Business;
        result.error.message = std::move(message);
        auto callback = std::move(_callback);
        callback(std::move(result));
    } // fail：使用业务错误完成窗口当前资料请求

    [[nodiscard]] int requestCount() const {
        return _request_count;
    } // requestCount：返回窗口实际触发的资料请求数量

    [[nodiscard]] const QString& sessionId() const {
        return _session_id;
    } // sessionId：返回窗口交给资料服务的内存 Session

private:
    QString _session_id;
    im::qt::ProfileCallback _callback;
    int _request_count = 0;
};

class AuthFlowTest final : public QObject {
    Q_OBJECT

private slots:
    void rejectsInvalidInputWithoutCallingService();
    void acceptsLengthBoundaries();
    void blocksDuplicateLoginAndPreservesSessionOnFailure();
    void registrationReturnsToLoginWithoutSession();
    void pageReflectsModeBusyAndRegistrationCompletion();
    void loginFormRemainsReadableWithDarkSystemPalette();
    void windowShowsOverviewAfterLogin();
    void windowAuthenticatesRealtimeAndReturnsAfterDisconnect();
    void windowKeepsSessionWhenProfileFailsAndAllowsRetry();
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

void AuthFlowTest::loginFormRemainsReadableWithDarkSystemPalette() {
    const QPalette originalPalette = QApplication::palette();
    const QString originalStyleSheet = qApp->styleSheet();
    QPalette darkPalette = originalPalette;
    darkPalette.setColor(QPalette::WindowText, QColor(QStringLiteral("#f5f7fa")));
    darkPalette.setColor(QPalette::Text, QColor(QStringLiteral("#f5f7fa")));
    QApplication::setPalette(darkPalette);

    QFile styleFile(QStringLiteral(":/styles/app.qss"));
    QVERIFY(styleFile.open(QIODevice::ReadOnly | QIODevice::Text));
    qApp->setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    FakeAuthService service;
    im::qt::AuthController controller(&service);
    im::qt::AuthPage page(&controller);
    page.show();
    QCoreApplication::processEvents();

    const auto labels = page.findChildren<QLabel*>();
    auto* nickname = page.findChild<QLineEdit*>(QStringLiteral("nicknameEdit"));
    auto* password = page.findChild<QLineEdit*>(QStringLiteral("passwordEdit"));
    QVERIFY(nickname != nullptr);
    QVERIFY(password != nullptr);
    QLabel* accountLabel = nullptr;
    QLabel* passwordLabel = nullptr;
    for (QLabel* label : labels) {
        if (label->text() == QStringLiteral("账号")) {
            accountLabel = label;
        } else if (label->text() == QStringLiteral("密码")) {
            passwordLabel = label;
        }
    }
    QVERIFY(accountLabel != nullptr);
    QVERIFY(passwordLabel != nullptr);
    QCOMPARE(nickname->palette().color(QPalette::Text),
             QColor(QStringLiteral("#18212f")));
    QCOMPARE(password->palette().color(QPalette::Text),
             QColor(QStringLiteral("#18212f")));
    QCOMPARE(accountLabel->palette().color(QPalette::WindowText),
             QColor(QStringLiteral("#344054")));
    QCOMPARE(passwordLabel->palette().color(QPalette::WindowText),
             QColor(QStringLiteral("#344054")));

    nickname->setText(QStringLiteral("alice"));
    password->setText(QStringLiteral("abc123"));
    QCOMPARE(nickname->displayText(), QStringLiteral("alice"));
    QVERIFY(!password->displayText().isEmpty());
    QVERIFY(password->displayText() != QStringLiteral("abc123"));

    qApp->setStyleSheet(originalStyleSheet);
    QApplication::setPalette(originalPalette);
} // loginFormRemainsReadableWithDarkSystemPalette：验证深色系统调色板下标签、账号文字和密码掩码仍清晰可见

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

void AuthFlowTest::windowAuthenticatesRealtimeAndReturnsAfterDisconnect() {
    FakeAuthService service;
    FakeWebSocketTransport transport;
    im::qt::AuthController auth_controller(&service);
    im::qt::RealtimeController realtime_controller(&transport, 1000);
    FakeProfileService profile_service;
    im::qt::ProfileController profile_controller(&profile_service);
    im::qt::AppWindow window(
        im::qt::AppConfig::defaults(), &auth_controller, &realtime_controller,
        &profile_controller);
    auto* status =
        window.findChild<QLabel*>(QStringLiteral("realtimeStatusLabel"));
    auto* retry =
        window.findChild<QPushButton*>(QStringLiteral("realtimeRetryButton"));
    QVERIFY(status != nullptr);
    QVERIFY(retry != nullptr);

    auth_controller.submit(QStringLiteral("alice"), QStringLiteral("abc123"));
    service.completeLogin(QStringLiteral("session-id"));
    QCOMPARE(window.currentPageIndex(), 1);
    QCOMPARE(transport.openCount(), 1);
    QCOMPARE(status->text(), QStringLiteral("正在连接实时服务……"));
    QCOMPARE(profile_service.requestCount(), 0);

    transport.failConnection();
    QVERIFY(!retry->isHidden());
    retry->click();
    QCOMPARE(transport.openCount(), 2);

    transport.authenticateSuccessfully();
    QCOMPARE(realtime_controller.state(),
             im::qt::RealtimeController::State::Ready);
    QCOMPARE(status->text(), QStringLiteral("实时连接已就绪"));
    QCOMPARE(profile_service.requestCount(), 1);
    QCOMPARE(profile_service.sessionId(), QStringLiteral("session-id"));

    im::qt::UserProfile profile;
    profile.userId = QStringLiteral("user-42");
    profile.nickname = QStringLiteral("alice_42");
    profile.avatar = QByteArrayLiteral("not-an-image");
    profile_service.complete(std::move(profile));
    QCOMPARE(window.findChild<QLabel*>(
                 QStringLiteral("profileNicknameLabel"))->text(),
             QStringLiteral("alice_42"));
    QCOMPARE(window.findChild<QLabel*>(
                 QStringLiteral("profileDescriptionLabel"))->text(),
             QStringLiteral("暂无个性签名"));
    QVERIFY(window.findChild<QLabel*>(
                QStringLiteral("profileAvatarLabel"))
                ->property("defaultAvatar").toBool());
    auto* edit = window.findChild<QPushButton*>(
        QStringLiteral("profileEditButton"));
    QVERIFY(edit != nullptr);
    QVERIFY(edit->isEnabled());
    QTest::mouseClick(edit, Qt::LeftButton);
    auto* dialog = window.findChild<QDialog*>(
        QStringLiteral("profileEditDialog"));
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    dialog->close();

    transport.disconnect();
    QCOMPARE(window.currentPageIndex(), 0);
    QVERIFY(auth_controller.sessionId().isEmpty());
    QVERIFY(auth_controller.messageIsError());
    QCOMPARE(profile_controller.state(), im::qt::ProfileController::State::Idle);
} // windowAuthenticatesRealtimeAndReturnsAfterDisconnect：验证登录接线、Ready 展示和断线返回登录闭环

void AuthFlowTest::windowKeepsSessionWhenProfileFailsAndAllowsRetry() {
    FakeAuthService auth_service;
    FakeWebSocketTransport transport;
    FakeProfileService profile_service;
    im::qt::AuthController auth_controller(&auth_service);
    im::qt::RealtimeController realtime_controller(&transport, 1000);
    im::qt::ProfileController profile_controller(&profile_service);
    im::qt::AppWindow window(
        im::qt::AppConfig::defaults(), &auth_controller, &realtime_controller,
        &profile_controller);

    auth_controller.submit(QStringLiteral("alice"), QStringLiteral("abc123"));
    auth_service.completeLogin(QStringLiteral("session-kept"));
    transport.authenticateSuccessfully();
    profile_service.fail(QStringLiteral("资料服务暂不可用"));

    QCOMPARE(window.currentPageIndex(), 1);
    QCOMPARE(auth_controller.sessionId(), QStringLiteral("session-kept"));
    QCOMPARE(profile_controller.state(), im::qt::ProfileController::State::Failed);
    auto* retry = window.findChild<QPushButton*>(
        QStringLiteral("profileRetryButton"));
    QVERIFY(retry != nullptr);
    QVERIFY(!retry->isHidden());
    retry->click();
    QCOMPARE(profile_service.requestCount(), 2);
} // windowKeepsSessionWhenProfileFailsAndAllowsRetry：验证资料故障不退出登录且页面重试有效

} // namespace

QTEST_MAIN(AuthFlowTest)

#include "auth_flow_test.moc"
