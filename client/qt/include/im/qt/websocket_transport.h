#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <functional>

namespace im::qt {

struct WebSocketCallbacks {
    std::function<void()> connected;
    std::function<void(QByteArray)> binaryMessageReceived;
    std::function<void(QString)> textMessageReceived;
    std::function<void(QString)> errorOccurred;
    std::function<void()> disconnected;
};

class WebSocketTransport {
public:
    virtual ~WebSocketTransport() = default; // ~WebSocketTransport：支持通过抽象传输指针安全析构实现对象

    virtual void open(const QUrl& url, WebSocketCallbacks callbacks) = 0;
    virtual bool sendBinaryMessage(const QByteArray& message) = 0;
    virtual void close() = 0;
};

} // namespace im::qt
