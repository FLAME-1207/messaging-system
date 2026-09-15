#include "im/qt/message_controller.h"
#include "im/qt/message_notification_router.h"
#include "im/qt/session_controller.h"

#include "notify.qpb.h"

#include <QProtobufSerializer>
#include <QSignalSpy>
#include <QTest>

namespace {

class InertSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString, im::qt::SessionListCallback) override {
    } // fetchSessions：通知路由测试保留会话请求
    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：通知路由测试不创建群聊
    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：通知路由测试不查询成员
};

class InertMessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString, int,
                     im::qt::RecentMessagesCallback) override {
    } // fetchRecent：通知路由测试不完成最近消息请求
    void fetchHistory(QString, QString, qint64, qint64,
                      im::qt::MessageQueryCallback) override {
    } // fetchHistory：通知路由测试不执行历史查询
    void searchMessages(QString, QString, QString,
                        im::qt::MessageQueryCallback) override {
    } // searchMessages：通知路由测试不执行关键词搜索
    void sendText(QString, QString, QString,
                  im::qt::SendTextCallback) override {
    } // sendText：通知路由测试不发送文字
    void sendImage(QString, QString, QByteArray,
                   im::qt::SendTextCallback) override {
    } // sendImage：通知路由测试不发送图片
    void sendFile(QString, QString, QString, QByteArray,
                  im::qt::SendTextCallback) override {
    } // sendFile：通知路由测试不发送文件
    void sendSpeech(QString, QString, QByteArray,
                    im::qt::SendTextCallback) override {
    } // sendSpeech：通知路由测试不发送语音
};

QByteArray Serialize(bite_im::NotifyMessage notification) {
    QProtobufSerializer serializer;
    return notification.serialize(&serializer);
} // Serialize：把消息通知测试对象序列化为二进制载荷

bite_im::NotifyMessage TextNotification(QString id, QString chat) {
    bite_im::UserInfo sender;
    sender.setUserId(QStringLiteral("peer"));
    sender.setNickname(QStringLiteral("Alice"));
    bite_im::StringMessageInfo text;
    text.setContent(QStringLiteral("你好"));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::STRING);
    content.setStringMessage(std::move(text));
    bite_im::MessageInfo message;
    message.setMessageId(std::move(id));
    message.setChatSessionId(std::move(chat));
    message.setTimestamp(100);
    message.setSender(std::move(sender));
    message.setMessage(std::move(content));
    bite_im::NotifyNewMessage detail;
    detail.setMessageInfo(std::move(message));
    bite_im::NotifyMessage notification;
    notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_MESSAGE_NOTIFY);
    notification.setNewMessageInfo(std::move(detail));
    return notification;
} // TextNotification：构造合法的权威文字消息通知

bite_im::NotifyMessage ImageNotification(QString id, QString chat) {
    bite_im::UserInfo sender;
    sender.setUserId(QStringLiteral("peer"));
    sender.setNickname(QStringLiteral("Alice"));
    bite_im::ImageMessageInfo image;
    image.setFileId(QStringLiteral("image-file"));
    image.setImageContent(QByteArrayLiteral("image-bytes"));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::IMAGE);
    content.setImageMessage(std::move(image));
    bite_im::MessageInfo message;
    message.setMessageId(std::move(id));
    message.setChatSessionId(std::move(chat));
    message.setTimestamp(101);
    message.setSender(std::move(sender));
    message.setMessage(std::move(content));
    bite_im::NotifyNewMessage detail;
    detail.setMessageInfo(std::move(message));
    bite_im::NotifyMessage notification;
    notification.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_MESSAGE_NOTIFY);
    notification.setNewMessageInfo(std::move(detail));
    return notification;
} // ImageNotification：构造带内联正文与文件 ID 的权威图片通知

class MessageNotificationRouterTest final : public QObject {
    Q_OBJECT

private slots:
    void routesAndDeduplicatesText();
    void routesImageNotification();
    void ignoresOtherTypesAndRejectsMalformedPayload();
};

void MessageNotificationRouterTest::routesAndDeduplicatesText() {
    InertSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    sessions.start(QStringLiteral("account"));
    im::qt::ChatSessionSummary chat;
    chat.sessionId = QStringLiteral("chat");
    chat.name = QStringLiteral("会话");
    QVERIFY(sessions.applySessionCreated(chat));
    InertMessageService message_service;
    im::qt::MessageController controller(&message_service, &sessions);
    controller.start(QStringLiteral("sid"));
    im::qt::MessageNotificationRouter router(&controller);

    const QByteArray payload = Serialize(TextNotification(
        QStringLiteral("m1"), QStringLiteral("chat")));
    QVERIFY(router.handlePayload(payload));
    QVERIFY(router.handlePayload(payload));
    QCOMPARE(controller.visibleMessages(QStringLiteral("chat")).size(), 1);
} // routesAndDeduplicatesText：验证合法通知按消息 ID 幂等进入控制器

void MessageNotificationRouterTest::routesImageNotification() {
    InertSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    sessions.start(QStringLiteral("account"));
    im::qt::ChatSessionSummary chat;
    chat.sessionId = QStringLiteral("chat");
    chat.name = QStringLiteral("会话");
    QVERIFY(sessions.applySessionCreated(chat));
    InertMessageService message_service;
    im::qt::MessageController controller(&message_service, &sessions);
    controller.start(QStringLiteral("sid"));
    im::qt::MessageNotificationRouter router(&controller);

    QVERIFY(router.handlePayload(Serialize(ImageNotification(
        QStringLiteral("image-message"), QStringLiteral("chat")))));

    const auto messages = controller.visibleMessages(QStringLiteral("chat"));
    QCOMPARE(messages.size(), 1);
    QCOMPARE(messages.front().kind, im::qt::ChatMessageKind::Image);
    QCOMPARE(messages.front().fileId, QStringLiteral("image-file"));
    QCOMPARE(messages.front().attachmentContent,
             QByteArrayLiteral("image-bytes"));
} // routesImageNotification：验证实时图片通知通过严格映射进入可见消息集合

void MessageNotificationRouterTest::ignoresOtherTypesAndRejectsMalformedPayload() {
    InertSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    InertMessageService message_service;
    im::qt::MessageController controller(&message_service, &sessions);
    controller.start(QStringLiteral("sid"));
    im::qt::MessageNotificationRouter router(&controller);
    QSignalSpy rejected(
        &router, &im::qt::MessageNotificationRouter::notificationRejected);

    bite_im::NotifyFriendRemove removal;
    removal.setUserId(QStringLiteral("peer"));
    bite_im::NotifyMessage unrelated;
    unrelated.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::FRIEND_REMOVE_NOTIFY);
    unrelated.setFriendRemove(std::move(removal));
    QVERIFY(router.handlePayload(Serialize(std::move(unrelated))));
    bite_im::NotifyMessage mismatch;
    mismatch.setNotifyType(
        bite_im::NotifyTypeGadget::NotifyType::CHAT_MESSAGE_NOTIFY);
    QVERIFY(!router.handlePayload(Serialize(std::move(mismatch))));
    QVERIFY(!router.handlePayload(QByteArrayLiteral("broken")));
    QCOMPARE(rejected.count(), 2);
} // ignoresOtherTypesAndRejectsMalformedPayload：验证非消息通知放行且错配与坏载荷拒绝

} // namespace

QTEST_MAIN(MessageNotificationRouterTest)

#include "message_notification_router_test.moc"
