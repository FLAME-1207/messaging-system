#include "im/qt/qt_websocket_transport.h"

#include <QAbstractSocket>
#include <QWebSocket>

#include <utility>

namespace im::qt {

QtWebSocketTransport::QtWebSocketTransport(QObject* parent)
    : QObject(parent) {
} // QtWebSocketTransport：初始化由 Qt 事件循环驱动的 WebSocket 传输适配器

QtWebSocketTransport::~QtWebSocketTransport() {
    if (_socket != nullptr) {
        _socket->abort();
    }
} // ~QtWebSocketTransport：析构时立即终止仍由当前适配器持有的连接

void QtWebSocketTransport::open(const QUrl& url,
                                WebSocketCallbacks callbacks) {
    resetSocket();
    _callbacks = std::move(callbacks);
    _socket = new QWebSocket(QString{}, QWebSocketProtocol::VersionLatest, this);
    QWebSocket* const socket = _socket;

    connect(socket, &QWebSocket::connected, this, [this, socket]() {
        if (socket == _socket && _callbacks.connected) {
            _callbacks.connected();
        }
    });
    connect(socket, &QWebSocket::binaryMessageReceived, this,
            [this, socket](const QByteArray& message) {
                if (socket == _socket && _callbacks.binaryMessageReceived) {
                    _callbacks.binaryMessageReceived(message);
                }
            });
    connect(socket, &QWebSocket::textMessageReceived, this,
            [this, socket](const QString& message) {
                if (socket == _socket && _callbacks.textMessageReceived) {
                    _callbacks.textMessageReceived(message);
                }
            });
    connect(socket, &QWebSocket::errorOccurred, this,
            [this, socket](QAbstractSocket::SocketError) {
                if (socket == _socket && _callbacks.errorOccurred) {
                    _callbacks.errorOccurred(socket->errorString());
                }
            });
    connect(socket, &QWebSocket::disconnected, this, [this, socket]() {
        if (socket == _socket && _callbacks.disconnected) {
            _callbacks.disconnected();
        }
    });
    socket->open(url);
} // open：替换旧连接并把当前 QWebSocket 的异步信号转换为传输回调

bool QtWebSocketTransport::sendBinaryMessage(const QByteArray& message) {
    return _socket != nullptr
        && _socket->state() == QAbstractSocket::ConnectedState
        && _socket->sendBinaryMessage(message) == message.size();
} // sendBinaryMessage：仅在套接字已连接且完整接收待发送字节时报告成功

void QtWebSocketTransport::close() {
    if (_socket != nullptr) {
        _socket->close();
    }
} // close：请求当前 WebSocket 执行正常关闭握手

void QtWebSocketTransport::resetSocket() {
    if (_socket == nullptr) {
        return;
    }
    QWebSocket* const old_socket = _socket;
    _socket = nullptr;
    disconnect(old_socket, nullptr, this, nullptr);
    old_socket->abort();
    old_socket->deleteLater();
} // resetSocket：隔离并释放上一条连接以阻止旧信号进入新的回调集合

} // namespace im::qt
