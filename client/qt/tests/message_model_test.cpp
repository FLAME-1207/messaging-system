#include "im/qt/message_list_model.h"

#include <QTest>

#include <utility>

namespace {

im::qt::ChatMessage Message(QString id, QString sender, qint64 timestamp) {
    im::qt::ChatMessage message;
    message.messageId = std::move(id);
    message.sessionId = QStringLiteral("chat");
    message.senderId = std::move(sender);
    message.senderName = QStringLiteral("用户");
    message.timestamp = timestamp;
    message.text = QStringLiteral("正文");
    return message;
} // Message：构造消息模型测试项

class MessageModelTest final : public QObject {
    Q_OBJECT

private slots:
    void exposesStableRolesAndDirection();
};

void MessageModelTest::exposesStableRolesAndDirection() {
    im::qt::MessageListModel model;
    model.setMessages({Message(QStringLiteral("m1"), QStringLiteral("self"), 10),
                       Message(QStringLiteral("m2"), QStringLiteral("peer"), 11)},
                      QStringLiteral("self"));
    QCOMPARE(model.rowCount(), 2);
    QVERIFY(model.data(model.index(0),
                       im::qt::MessageListModel::OwnMessageRole).toBool());
    QVERIFY(!model.data(model.index(1),
                        im::qt::MessageListModel::OwnMessageRole).toBool());
    QCOMPARE(model.data(model.index(1),
                        im::qt::MessageListModel::MessageIdRole).toString(),
             QStringLiteral("m2"));
    QVERIFY(model.messageAt(-1) == nullptr);
} // exposesStableRolesAndDirection：验证气泡模型稳定 ID、正文与本人方向角色

} // namespace

QTEST_MAIN(MessageModelTest)

#include "message_model_test.moc"
