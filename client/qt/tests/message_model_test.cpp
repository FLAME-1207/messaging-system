#include "im/qt/message_list_model.h"

#include <QBuffer>
#include <QImage>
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

QByteArray PngBytes() {
    QImage image(4, 2, QImage::Format_ARGB32);
    image.fill(Qt::green);
    QByteArray content;
    QBuffer buffer(&content);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return {};
    }
    return content;
} // PngBytes：生成模型缩略图角色使用的内存图片

class MessageModelTest final : public QObject {
    Q_OBJECT

private slots:
    void exposesStableRolesAndDirection();
    void exposesImagePreviewAndZeroByteFileMetadata();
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

void MessageModelTest::exposesImagePreviewAndZeroByteFileMetadata() {
    auto image = Message(QStringLiteral("image"), QStringLiteral("self"), 10);
    image.kind = im::qt::ChatMessageKind::Image;
    image.hasAttachmentContent = true;
    image.attachmentContent = PngBytes();
    QVERIFY(!image.attachmentContent.isEmpty());
    auto file = Message(QStringLiteral("file"), QStringLiteral("peer"), 11);
    file.kind = im::qt::ChatMessageKind::File;
    file.fileId = QStringLiteral("file-id");
    file.fileName = QStringLiteral("empty.txt");
    file.fileSize = 0;
    file.hasAttachmentContent = true;
    file.attachmentContent.clear();
    im::qt::MessageListModel model;
    model.setMessages({image, file}, QStringLiteral("self"));

    QCOMPARE(model.data(model.index(0), im::qt::MessageListModel::KindRole)
                 .toInt(),
             static_cast<int>(im::qt::ChatMessageKind::Image));
    const QImage preview = model.data(
        model.index(0), im::qt::MessageListModel::ImagePreviewRole)
                               .value<QImage>();
    QVERIFY(!preview.isNull());
    QCOMPARE(preview.size(), QSize(4, 2));
    QCOMPARE(model.data(model.index(1), im::qt::MessageListModel::FileNameRole)
                 .toString(),
             QStringLiteral("empty.txt"));
    QCOMPARE(model.data(model.index(1), im::qt::MessageListModel::FileSizeRole)
                 .toLongLong(), 0);
    QVERIFY(model.data(model.index(1),
                       im::qt::MessageListModel::AttachmentReadyRole).toBool());
    QByteArray content;
    QVERIFY(model.resolvedAttachmentAt(1, &content));
    QVERIFY(content.isEmpty());
} // exposesImagePreviewAndZeroByteFileMetadata：验证缩略图与零字节附件 presence 角色

} // namespace

QTEST_MAIN(MessageModelTest)

#include "message_model_test.moc"
