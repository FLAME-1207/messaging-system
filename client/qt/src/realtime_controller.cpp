#include "im/qt/realtime_controller.h"

#include "gateway.qpb.h"
#include "im/qt/websocket_transport.h"

#include <QAbstractProtobufSerializer>
#include <QPointer>
#include <QProtobufSerializer>
#include <QUuid>

#include <utility>

namespace im::qt {

RealtimeController::RealtimeController(WebSocketTransport* transport,
                                       int authenticationTimeoutMs,
                                       QObject* parent)
    : QObject(parent),
      _transport(transport),
      _status_text(QStringLiteral("实时服务尚未连接")) {
    _authentication_timer.setSingleShot(true);
    _authentication_timer.setInterval(authenticationTimeoutMs);
    connect(&_authentication_timer, &QTimer::timeout, this, [this]() {
        if (_state == State::Authenticating) {
            fail(QStringLiteral("实时鉴权超时，请重试"));
        }
    });
} // RealtimeController：初始化可替换传输和单次首帧鉴权超时器

RealtimeController::State RealtimeController::state() const {
    return _state;
} // state：返回当前 WebSocket 建连与鉴权状态

const QString& RealtimeController::statusText() const {
    return _status_text;
} // statusText：返回适合直接展示给用户的实时连接状态说明

bool RealtimeController::canRetry() const {
    return _state == State::Failed && !_url.isEmpty() && !_session_id.isEmpty();
} // canRetry：判断失败状态是否仍保存了人工重试所需的地址与 Session

void RealtimeController::connectToGateway(const QUrl& url,
                                          const QString& sessionId) {
    ++_generation;
    _authentication_timer.stop();
    _url = url;
    _session_id = sessionId;
    _request_id.clear();

    if (_transport == nullptr || !_url.isValid() || _session_id.isEmpty()) {
        fail(QStringLiteral("实时连接参数不完整"));
        return;
    }

    _transport->close();
    setState(State::Connecting, QStringLiteral("正在连接实时服务……"));
    const quint64 generation = _generation;
    QPointer<RealtimeController> self(this);
    WebSocketCallbacks callbacks;
    callbacks.connected = [self, generation]() {
        if (self != nullptr) {
            self->handleConnected(generation);
        }
    };
    callbacks.binaryMessageReceived = [self, generation](QByteArray message) {
        if (self != nullptr) {
            self->handleBinaryMessage(generation, std::move(message));
        }
    };
    callbacks.textMessageReceived = [self, generation](QString) {
        if (self != nullptr) {
            self->handleTextMessage(generation);
        }
    };
    callbacks.errorOccurred = [self, generation](QString message) {
        if (self != nullptr) {
            self->handleError(generation, std::move(message));
        }
    };
    callbacks.disconnected = [self, generation]() {
        if (self != nullptr) {
            self->handleDisconnected(generation);
        }
    };
    _transport->open(_url, std::move(callbacks));
} // connectToGateway：保存登录上下文并以新连接代次启动 WebSocket 握手

void RealtimeController::retry() {
    if (canRetry()) {
        connectToGateway(_url, _session_id);
    }
} // retry：仅在失败且上下文完整时使用同一地址和 Session 发起人工重试

void RealtimeController::disconnectFromGateway() {
    ++_generation;
    _authentication_timer.stop();
    _url.clear();
    _session_id.clear();
    _request_id.clear();
    if (_transport != nullptr) {
        _transport->close();
    }
    setState(State::Disconnected, QStringLiteral("实时连接已关闭"));
} // disconnectFromGateway：主动作废旧连接回调并关闭传输且不触发认证丢失通知

void RealtimeController::handleConnected(quint64 generation) {
    if (generation != _generation || _state != State::Connecting) {
        return;
    }

    bite_im::ClientAuthenticationReq request;
    _request_id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    request.setRequestId(_request_id);
    request.setSessionId(_session_id);
    QProtobufSerializer serializer;
    const QByteArray payload = request.serialize(&serializer);
    if (serializer.lastError() != QAbstractProtobufSerializer::Error::None) {
        fail(QStringLiteral("实时鉴权请求序列化失败"));
        return;
    }

    setState(State::Authenticating, QStringLiteral("正在验证登录身份……"));
    if (!_transport->sendBinaryMessage(payload)) {
        fail(QStringLiteral("实时鉴权请求发送失败"));
        return;
    }
    _authentication_timer.start();
} // handleConnected：握手成功后序列化并发送带唯一请求号的 Session 鉴权首帧

void RealtimeController::handleBinaryMessage(quint64 generation,
                                             QByteArray message) {
    if (generation != _generation) {
        return;
    }
    if (_state == State::Ready) {
        emit notificationReceived(message);
        return;
    }
    if (_state != State::Authenticating) {
        return;
    }

    bite_im::ClientAuthenticationRsp response;
    QProtobufSerializer serializer;
    if (!response.deserialize(&serializer, message)
        || serializer.lastError() != QAbstractProtobufSerializer::Error::None) {
        fail(QStringLiteral("实时鉴权响应无法解析"));
        return;
    }
    if (response.requestId().isEmpty() || response.requestId() != _request_id) {
        fail(QStringLiteral("实时鉴权响应与本次请求不匹配"));
        return;
    }
    if (!response.success()) {
        fail(response.errmsg().isEmpty()
            ? QStringLiteral("实时鉴权失败") : response.errmsg());
        return;
    }

    _authentication_timer.stop();
    setState(State::Ready, QStringLiteral("实时连接已就绪"));
} // handleBinaryMessage：鉴权前严格核对响应并在 Ready 后只转交原始业务帧

void RealtimeController::handleTextMessage(quint64 generation) {
    if (generation == _generation
        && (_state == State::Authenticating || _state == State::Ready)) {
        handleError(generation,
                    QStringLiteral("实时服务返回了不支持的文本消息"));
    }
} // handleTextMessage：把当前二进制协议不允许的文本帧标记为连接失败

void RealtimeController::handleError(quint64 generation, QString message) {
    if (generation != _generation
        || _state == State::Disconnected || _state == State::Failed) {
        return;
    }
    if (message.isEmpty()) {
        message = QStringLiteral("实时连接发生网络错误");
    }
    if (_state == State::Ready) {
        _authentication_timer.stop();
        _session_id.clear();
        setState(State::Disconnected,
                 QStringLiteral("实时连接已断开，请重新登录"));
        emit authenticationLost(_status_text);
        return;
    }
    fail(std::move(message));
} // handleError：区分鉴权前可重试错误与 Ready 后必须重新登录的连接丢失

void RealtimeController::handleDisconnected(quint64 generation) {
    if (generation != _generation
        || _state == State::Disconnected || _state == State::Failed) {
        return;
    }
    if (_state == State::Ready) {
        _authentication_timer.stop();
        _session_id.clear();
        setState(State::Disconnected,
                 QStringLiteral("实时连接已断开，请重新登录"));
        emit authenticationLost(_status_text);
        return;
    }
    fail(QStringLiteral("实时连接在鉴权完成前断开，请重试"));
} // handleDisconnected：按是否曾 Ready 决定返回登录或保留上下文人工重试

void RealtimeController::fail(QString message) {
    if (_state == State::Failed) {
        return;
    }
    _authentication_timer.stop();
    setState(State::Failed, std::move(message));
    if (_transport != nullptr) {
        _transport->close();
    }
} // fail：单次收敛失败状态、停止超时并关闭当前传输以避免重复完成

void RealtimeController::setState(State state, QString statusText) {
    _state = state;
    _status_text = std::move(statusText);
    emit stateChanged();
} // setState：原子更新连接状态及展示文本并通知界面刷新

} // namespace im::qt
