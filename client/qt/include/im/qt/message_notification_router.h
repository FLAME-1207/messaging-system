#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace im::qt {

class MessageController;

class MessageNotificationRouter final : public QObject {
    Q_OBJECT

public:
    explicit MessageNotificationRouter(MessageController* controller,
                                       QObject* parent = nullptr);

    bool handlePayload(const QByteArray& payload);

signals:
    void notificationRejected(const QString& reason);

private:
    bool reject(QString reason);

    MessageController* _controller;
};

} // namespace im::qt
