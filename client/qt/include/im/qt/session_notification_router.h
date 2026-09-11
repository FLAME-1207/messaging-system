#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace im::qt {

class SessionController;

class SessionNotificationRouter final : public QObject {
    Q_OBJECT

public:
    explicit SessionNotificationRouter(SessionController* controller,
                                       QObject* parent = nullptr);

public slots:
    bool handlePayload(const QByteArray& payload);

signals:
    void notificationRejected(const QString& reason);

private:
    bool reject(QString reason);

    SessionController* _controller;
};

} // namespace im::qt
