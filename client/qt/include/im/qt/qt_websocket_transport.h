#pragma once

#include "im/qt/websocket_transport.h"

#include <QObject>

class QWebSocket;

namespace im::qt {

class QtWebSocketTransport final : public QObject,
                                   public WebSocketTransport {
public:
    explicit QtWebSocketTransport(QObject* parent = nullptr);
    ~QtWebSocketTransport() override;

    void open(const QUrl& url, WebSocketCallbacks callbacks) override;
    bool sendBinaryMessage(const QByteArray& message) override;
    void close() override;

private:
    void resetSocket();

    QWebSocket* _socket{};
    WebSocketCallbacks _callbacks;
};

} // namespace im::qt
