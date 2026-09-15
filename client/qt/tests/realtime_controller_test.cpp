#include "gateway.qpb.h"
#include "im/qt/realtime_controller.h"
#include "im/qt/websocket_transport.h"

#include <QProtobufSerializer>
#include <QSignalSpy>
#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeWebSocketTransport final : public im::qt::WebSocketTransport {
public:
    void open(const QUrl& url, im::qt::WebSocketCallbacks callbacks) override {
        _urls.push_back(url);
        _attempts.push_back(std::move(callbacks));
    } // open：保存每代连接地址与回调以便测试主动制造异步事件

    bool sendBinaryMessage(const QByteArray& message) override {
        _sent_messages.push_back(message);
        return _send_succeeds;
    } // sendBinaryMessage：记录鉴权首帧并返回测试配置的发送结果

    void close() override {
        ++_close_count;
    } // close：记录控制器请求关闭传输的次数

    void setSendSucceeds(bool succeeds) {
        _send_succeeds = succeeds;
    } // setSendSucceeds：配置下一次及后续二进制发送是否成功

    void triggerConnected(int attempt = -1) {
        callback(attempt).connected();
    } // triggerConnected：触发指定连接代次的握手成功事件

    void triggerBinary(QByteArray message, int attempt = -1) {
        callback(attempt).binaryMessageReceived(std::move(message));
    } // triggerBinary：向指定连接代次注入二进制消息

    void triggerText(int attempt = -1) {
        callback(attempt).textMessageReceived(QStringLiteral("unexpected"));
    } // triggerText：向指定连接代次注入协议不允许的文本消息

    void triggerError(QString message, int attempt = -1) {
        callback(attempt).errorOccurred(std::move(message));
    } // triggerError：向指定连接代次注入网络错误

    void triggerDisconnected(int attempt = -1) {
        callback(attempt).disconnected();
    } // triggerDisconnected：触发指定连接代次的断开事件

    [[nodiscard]] int openCount() const {
        return static_cast<int>(_attempts.size());
    } // openCount：返回已经创建的测试连接代次数量

    [[nodiscard]] const QUrl& lastUrl() const {
        return _urls.back();
    } // lastUrl：返回最近一次连接使用的网关地址

    [[nodiscard]] const QByteArray& lastSentMessage() const {
        return _sent_messages.back();
    } // lastSentMessage：返回最近一次提交给传输层的二进制消息

    [[nodiscard]] int closeCount() const {
        return _close_count;
    } // closeCount：返回控制器主动关闭底层传输的次数

private:
    im::qt::WebSocketCallbacks& callback(int attempt) {
        const int index = attempt < 0 ? openCount() - 1 : attempt;
        return _attempts.at(static_cast<std::size_t>(index));
    } // callback：按显式索引或最新代次返回测试回调集合

    std::vector<QUrl> _urls;
    std::vector<im::qt::WebSocketCallbacks> _attempts;
    std::vector<QByteArray> _sent_messages;
    bool _send_succeeds = true;
    int _close_count = 0;
};

QByteArray SerializeAuthResponse(const QString& requestId,
                                 bool success,
                                 const QString& message = {}) {
    bite_im::ClientAuthenticationRsp response;
    response.setRequestId(requestId);
    response.setSuccess(success);
    response.setErrmsg(message);
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // SerializeAuthResponse：构造网关首帧鉴权响应供状态机测试注入

bite_im::ClientAuthenticationReq DecodeAuthRequest(const QByteArray& payload) {
    bite_im::ClientAuthenticationReq request;
    QProtobufSerializer serializer;
    request.deserialize(&serializer, payload);
    return request;
} // DecodeAuthRequest：解析控制器发出的鉴权首帧以核对 Session 与请求号

class RealtimeControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void authenticatesBeforeForwardingNotifications();
    void rejectsInvalidResponsesAndTextFrames();
    void handlesSendFailureTimeoutAndStaleCallbacks();
    void requiresFreshLoginAfterReadyDisconnect();
    void explicitDisconnectRejectsLateCallbacksWithoutAuthenticationLoss();
};

void RealtimeControllerTest::authenticatesBeforeForwardingNotifications() {
    FakeWebSocketTransport transport;
    im::qt::RealtimeController controller(&transport, 1000);
    QSignalSpy notifications(
        &controller, &im::qt::RealtimeController::notificationReceived);

    const QUrl url(QStringLiteral("ws://127.0.0.1:9001/ws"));
    controller.connectToGateway(url, QStringLiteral("session-one"));
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Connecting);
    QCOMPARE(transport.openCount(), 1);
    QCOMPARE(transport.lastUrl(), url);

    transport.triggerConnected();
    QCOMPARE(controller.state(),
             im::qt::RealtimeController::State::Authenticating);
    const auto request = DecodeAuthRequest(transport.lastSentMessage());
    QCOMPARE(request.sessionId(), QStringLiteral("session-one"));
    QVERIFY(!request.requestId().isEmpty());
    QCOMPARE(notifications.count(), 0);

    transport.triggerBinary(
        SerializeAuthResponse(request.requestId(), true));
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Ready);
    const QByteArray notification = QByteArray::fromHex("08011200");
    transport.triggerBinary(notification);
    QCOMPARE(notifications.count(), 1);
    QCOMPARE(notifications.takeFirst().at(0).toByteArray(), notification);
} // authenticatesBeforeForwardingNotifications：验证只有严格鉴权成功后才转交业务二进制帧

void RealtimeControllerTest::rejectsInvalidResponsesAndTextFrames() {
    FakeWebSocketTransport transport;
    im::qt::RealtimeController controller(&transport, 1000);
    const QUrl url(QStringLiteral("ws://127.0.0.1:9001/ws"));

    controller.connectToGateway(url, QString{});
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Failed);
    QCOMPARE(transport.openCount(), 0);
    QVERIFY(!controller.canRetry());

    controller.connectToGateway(url, QStringLiteral("session-two"));
    transport.triggerConnected();
    transport.triggerBinary(QByteArray::fromHex("0aff"));
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Failed);
    QVERIFY(controller.canRetry());

    controller.retry();
    transport.triggerConnected();
    transport.triggerBinary(SerializeAuthResponse(
        QStringLiteral("wrong-request"), true));
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Failed);

    controller.retry();
    transport.triggerConnected();
    const auto request = DecodeAuthRequest(transport.lastSentMessage());
    transport.triggerBinary(SerializeAuthResponse(
        request.requestId(), false, QStringLiteral("Session 已失效")));
    QCOMPARE(controller.statusText(), QStringLiteral("Session 已失效"));

    controller.retry();
    transport.triggerConnected();
    transport.triggerText();
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Failed);
} // rejectsInvalidResponsesAndTextFrames：覆盖畸形、错请求号、业务失败和文本帧拒绝路径

void RealtimeControllerTest::handlesSendFailureTimeoutAndStaleCallbacks() {
    FakeWebSocketTransport transport;
    im::qt::RealtimeController controller(&transport, 20);
    QSignalSpy state_changes(
        &controller, &im::qt::RealtimeController::stateChanged);
    const QUrl url(QStringLiteral("ws://127.0.0.1:9001/ws"));

    transport.setSendSucceeds(false);
    controller.connectToGateway(url, QStringLiteral("session-three"));
    transport.triggerConnected();
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Failed);

    transport.setSendSucceeds(true);
    controller.retry();
    QCOMPARE(transport.openCount(), 2);
    transport.triggerConnected(0);
    QCOMPARE(controller.state(), im::qt::RealtimeController::State::Connecting);
    transport.triggerConnected(1);
    QCOMPARE(controller.state(),
             im::qt::RealtimeController::State::Authenticating);
    QTRY_COMPARE_WITH_TIMEOUT(
        controller.state(), im::qt::RealtimeController::State::Failed, 250);

    const int count_after_timeout = state_changes.count();
    transport.triggerError(QStringLiteral("late error"), 1);
    transport.triggerDisconnected(1);
    QCOMPARE(state_changes.count(), count_after_timeout);
} // handlesSendFailureTimeoutAndStaleCallbacks：验证发送失败、超时、旧代次与重复终止事件不会污染状态

void RealtimeControllerTest::requiresFreshLoginAfterReadyDisconnect() {
    FakeWebSocketTransport transport;
    im::qt::RealtimeController controller(&transport, 1000);
    QSignalSpy lost(&controller,
                    &im::qt::RealtimeController::authenticationLost);

    controller.connectToGateway(
        QUrl(QStringLiteral("ws://127.0.0.1:9001/ws")),
        QStringLiteral("session-four"));
    transport.triggerConnected();
    const auto request = DecodeAuthRequest(transport.lastSentMessage());
    transport.triggerBinary(SerializeAuthResponse(request.requestId(), true));
    transport.triggerDisconnected();

    QCOMPARE(controller.state(),
             im::qt::RealtimeController::State::Disconnected);
    QVERIFY(!controller.canRetry());
    QCOMPARE(lost.count(), 1);
    transport.triggerError(QStringLiteral("duplicate"));
    QCOMPARE(lost.count(), 1);
} // requiresFreshLoginAfterReadyDisconnect：验证 Ready 连接断开后清除重试上下文并只通知一次重新登录

void RealtimeControllerTest::explicitDisconnectRejectsLateCallbacksWithoutAuthenticationLoss() {
    FakeWebSocketTransport transport;
    im::qt::RealtimeController controller(&transport, 1000);
    QSignalSpy lost(&controller,
                    &im::qt::RealtimeController::authenticationLost);

    controller.connectToGateway(
        QUrl(QStringLiteral("ws://127.0.0.1:9001/ws")),
        QStringLiteral("session-five"));
    const int closes_before_disconnect = transport.closeCount();
    controller.disconnectFromGateway();
    QCOMPARE(controller.state(),
             im::qt::RealtimeController::State::Disconnected);
    QCOMPARE(transport.closeCount(), closes_before_disconnect + 1);
    QVERIFY(!controller.canRetry());

    transport.triggerConnected();
    transport.triggerError(QStringLiteral("late"));
    transport.triggerDisconnected();
    QCOMPARE(controller.state(),
             im::qt::RealtimeController::State::Disconnected);
    QCOMPARE(lost.count(), 0);
} // explicitDisconnectRejectsLateCallbacksWithoutAuthenticationLoss：验证正常注销作废旧连接事件且不误报 Session 丢失

} // namespace

QTEST_MAIN(RealtimeControllerTest)

#include "realtime_controller_test.moc"
