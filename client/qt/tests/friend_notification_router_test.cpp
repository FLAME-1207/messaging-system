#include "im/qt/friend_controller.h"
#include "im/qt/friend_notification_router.h"

#include "notify.qpb.h"

#include <QProtobufSerializer>
#include <QSignalSpy>
#include <QTest>

namespace {

class InertFriendService final : public im::qt::FriendService {
public:
    void fetchFriends(QString, im::qt::FriendListCallback) override {
    } // fetchFriends：保留在途好友快照以测试通知先到场景

    void searchUsers(QString, QString,
                     im::qt::FriendListCallback) override {
    } // searchUsers：通知测试不需要完成搜索请求

    void sendFriendApplication(
        QString, QString, im::qt::FriendMutationCallback) override {
    } // sendFriendApplication：通知测试不需要完成发送申请请求

    void fetchPendingApplications(
        QString, im::qt::PendingFriendListCallback) override {
    } // fetchPendingApplications：保留在途申请快照以测试通知先到场景

    void processFriendApplication(
        QString, QString, QString, bool,
        im::qt::FriendMutationCallback) override {
    } // processFriendApplication：通知测试不需要完成处理请求

    void removeFriend(QString, QString,
                      im::qt::FriendMutationCallback) override {
    } // removeFriend：通知测试不需要完成删除请求
};

bite_im::UserInfo ProtocolUser(QString id, QString nickname) {
    bite_im::UserInfo user;
    user.setUserId(std::move(id));
    user.setNickname(std::move(nickname));
    return user;
} // ProtocolUser：构造实时通知测试所需的最小完整用户资料

QByteArray Serialize(bite_im::NotifyMessage notification) {
    QProtobufSerializer serializer;
    return notification.serialize(&serializer);
} // Serialize：把通知测试对象序列化为 WebSocket 二进制载荷

bite_im::NotifyMessage Incoming(QString eventId,
                                QString userId,
                                QString nickname) {
    bite_im::NotifyFriendAddApply detail;
    detail.setUserInfo(ProtocolUser(std::move(userId), std::move(nickname)));
    bite_im::NotifyMessage notification;
    notification.setNotifyEventId(std::move(eventId));
    notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_ADD_APPLY_NOTIFY);
    notification.setFriendAddApply(std::move(detail));
    return notification;
} // Incoming：构造好友申请通知

class FriendNotificationRouterTest final : public QObject {
    Q_OBJECT

private slots:
    void routesFriendEventsIdempotently();
    void rejectsMalformedAndMismatchedPayloads();
    void defersValidChatNotifications();
};

void FriendNotificationRouterTest::routesFriendEventsIdempotently() {
    InertFriendService service;
    im::qt::FriendController controller(&service);
    im::qt::FriendNotificationRouter router(&controller);
    controller.start(QStringLiteral("session-notify"));

    QVERIFY(router.handlePayload(Serialize(Incoming(
        QStringLiteral("event-1"), QStringLiteral("applicant-1"),
        QStringLiteral("Alice")))));
    QVERIFY(router.handlePayload(Serialize(Incoming(
        QStringLiteral("event-1"), QStringLiteral("applicant-1"),
        QStringLiteral("Alice 新资料")))));
    QCOMPARE(controller.pendingApplications().size(), 1);
    QCOMPARE(controller.pendingApplications().front().sender.nickname,
             QStringLiteral("Alice 新资料"));

    bite_im::NotifyFriendAddProcess process;
    process.setAgree(true);
    process.setUserInfo(ProtocolUser(QStringLiteral("processor-1"),
                                     QStringLiteral("Bob")));
    bite_im::NotifyMessage processed;
    processed.setNotifyEventId(QStringLiteral("event-out"));
    processed.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_ADD_PROCESS_NOTIFY);
    processed.setFriendProcessResult(std::move(process));
    QVERIFY(router.handlePayload(Serialize(std::move(processed))));
    QVERIFY(controller.isFriend(QStringLiteral("processor-1")));

    bite_im::NotifyFriendRemove remove;
    remove.setUserId(QStringLiteral("processor-1"));
    bite_im::NotifyMessage removed;
    removed.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_REMOVE_NOTIFY);
    removed.setFriendRemove(std::move(remove));
    QVERIFY(router.handlePayload(Serialize(std::move(removed))));
    QVERIFY(!controller.isFriend(QStringLiteral("processor-1")));
} // routesFriendEventsIdempotently：验证申请、处理和删除通知按稳定键幂等落地

void FriendNotificationRouterTest::rejectsMalformedAndMismatchedPayloads() {
    InertFriendService service;
    im::qt::FriendController controller(&service);
    im::qt::FriendNotificationRouter router(&controller);
    controller.start(QStringLiteral("session-invalid"));
    QSignalSpy rejected(&router,
                        &im::qt::FriendNotificationRouter::notificationRejected);

    QVERIFY(!router.handlePayload(QByteArrayLiteral("not-protobuf")));
    bite_im::NotifyFriendRemove remove;
    remove.setUserId(QStringLiteral("user-1"));
    bite_im::NotifyMessage mismatch;
    mismatch.setNotifyEventId(QStringLiteral("event-1"));
    mismatch.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_ADD_APPLY_NOTIFY);
    mismatch.setFriendRemove(std::move(remove));
    QVERIFY(!router.handlePayload(Serialize(std::move(mismatch))));
    QCOMPARE(rejected.count(), 2);
    QVERIFY(controller.pendingApplications().isEmpty());
} // rejectsMalformedAndMismatchedPayloads：验证坏载荷和类型 oneof 错配只被拒绝不污染状态

void FriendNotificationRouterTest::defersValidChatNotifications() {
    InertFriendService service;
    im::qt::FriendController controller(&service);
    im::qt::FriendNotificationRouter router(&controller);
    controller.start(QStringLiteral("session-chat"));
    QSignalSpy deferred(
        &router,
        &im::qt::FriendNotificationRouter::deferredNotificationReceived);
    bite_im::NotifyNewChatSession detail;
    bite_im::ChatSessionInfo session;
    session.setChatSessionId(QStringLiteral("chat-1"));
    session.setChatSessionName(QStringLiteral("课程群"));
    detail.setChatSessionInfo(std::move(session));
    bite_im::NotifyMessage notification;
    notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_SESSION_CREATE_NOTIFY);
    notification.setNewChatSessionInfo(std::move(detail));

    QVERIFY(router.handlePayload(Serialize(std::move(notification))));
    QCOMPARE(deferred.count(), 1);
} // defersValidChatNotifications：验证会话通知被识别但留给后续阶段处理

} // namespace

QTEST_MAIN(FriendNotificationRouterTest)

#include "friend_notification_router_test.moc"
