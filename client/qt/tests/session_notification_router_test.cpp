#include "im/qt/session_controller.h"
#include "im/qt/session_notification_router.h"

#include "notify.qpb.h"

#include <QProtobufSerializer>
#include <QSignalSpy>
#include <QTest>

#include <utility>

namespace {

class InertSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString,
                       im::qt::SessionListCallback) override {
    } // fetchSessions：保留在途会话快照以测试通知先到

    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：通知路由测试不发出群聊创建请求

    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：通知路由测试不完成成员请求
};

QByteArray Serialize(bite_im::NotifyMessage notification) {
    QProtobufSerializer serializer;
    return notification.serialize(&serializer);
} // Serialize：把会话通知测试对象序列化为二进制载荷

bite_im::NotifyMessage Created(QString id, QString name) {
    bite_im::ChatSessionInfo session;
    session.setChatSessionId(std::move(id));
    session.setChatSessionName(std::move(name));
    bite_im::NotifyNewChatSession detail;
    detail.setChatSessionInfo(std::move(session));
    bite_im::NotifyMessage notification;
    notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_SESSION_CREATE_NOTIFY);
    notification.setNewChatSessionInfo(std::move(detail));
    return notification;
} // Created：构造合法的新会话通知

class SessionNotificationRouterTest final : public QObject {
    Q_OBJECT

private slots:
    void routesCreatedSessionIdempotently();
    void ignoresOtherTypesAndRejectsMismatch();
};

void SessionNotificationRouterTest::routesCreatedSessionIdempotently() {
    InertSessionService service;
    im::qt::SessionController controller(&service);
    im::qt::SessionNotificationRouter router(&controller);
    controller.start(QStringLiteral("account"));

    QVERIFY(router.handlePayload(Serialize(
        Created(QStringLiteral("chat"), QStringLiteral("群聊")))));
    QVERIFY(router.handlePayload(Serialize(
        Created(QStringLiteral("chat"), QStringLiteral("群聊新名")))));
    QCOMPARE(controller.sessions().size(), 1);
    QCOMPARE(controller.sessions().front().name, QStringLiteral("群聊新名"));
} // routesCreatedSessionIdempotently：验证新会话通知按会话 ID 幂等更新

void SessionNotificationRouterTest::ignoresOtherTypesAndRejectsMismatch() {
    InertSessionService service;
    im::qt::SessionController controller(&service);
    im::qt::SessionNotificationRouter router(&controller);
    controller.start(QStringLiteral("account"));
    QSignalSpy rejected(
        &router, &im::qt::SessionNotificationRouter::notificationRejected);
    bite_im::NotifyFriendRemove removal;
    removal.setUserId(QStringLiteral("peer"));
    bite_im::NotifyMessage friend_notification;
    friend_notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_REMOVE_NOTIFY);
    friend_notification.setFriendRemove(std::move(removal));
    QVERIFY(router.handlePayload(Serialize(std::move(friend_notification))));

    bite_im::NotifyMessage mismatch;
    mismatch.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_SESSION_CREATE_NOTIFY);
    QVERIFY(!router.handlePayload(Serialize(std::move(mismatch))));
    QVERIFY(!router.handlePayload(QByteArrayLiteral("broken")));
    QCOMPARE(rejected.count(), 2);
    QVERIFY(controller.sessions().isEmpty());
} // ignoresOtherTypesAndRejectsMismatch：验证非会话业务由其他路由器处理且错配和坏载荷被拒绝

} // namespace

QTEST_MAIN(SessionNotificationRouterTest)

#include "session_notification_router_test.moc"
