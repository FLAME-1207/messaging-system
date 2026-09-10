#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
namespace im::qt {
class FriendController;
class FriendNotificationRouter final : public QObject {
    Q_OBJECT

public:
    explicit FriendNotificationRouter(FriendController* controller,
                                      QObject* parent = nullptr);
    bool handlePayload(const QByteArray& payload);
signals:
    void notificationRejected(const QString& reason);
    void deferredNotificationReceived(int notifyType);
private:
    bool reject(QString reason);
    FriendController* _controller;
};
} // namespace im::qt
