#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

namespace im::qt {

class WebSocketTransport;

class RealtimeController final : public QObject {
    Q_OBJECT

public:
    enum class State {
        Disconnected,
        Connecting,
        Authenticating,
        Ready,
        Failed,
    };

    explicit RealtimeController(WebSocketTransport* transport,
                                int authenticationTimeoutMs = 5000,
                                QObject* parent = nullptr);

    [[nodiscard]] State state() const;
    [[nodiscard]] const QString& statusText() const;
    [[nodiscard]] bool canRetry() const;

    void connectToGateway(const QUrl& url, const QString& sessionId);
    void retry();
    void disconnectFromGateway();

signals:
    void stateChanged();
    void notificationReceived(const QByteArray& payload);
    void authenticationLost(const QString& reason);

private:
    void handleConnected(quint64 generation);
    void handleBinaryMessage(quint64 generation, QByteArray message);
    void handleTextMessage(quint64 generation);
    void handleError(quint64 generation, QString message);
    void handleDisconnected(quint64 generation);
    void fail(QString message);
    void setState(State state, QString statusText);

    WebSocketTransport* _transport;
    QTimer _authentication_timer;
    QUrl _url;
    QString _session_id;
    QString _request_id;
    QString _status_text;
    State _state = State::Disconnected;
    quint64 _generation = 0;
};

} // namespace im::qt
