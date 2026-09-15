#include "im/qt/message_list_model.h"
#include "im/qt/audio_device_service.h"
#include "im/qt/voice_controller.h"
#include "im/qt/voice_policy.h"

#include <QBuffer>
#include <QImage>
#include <QTest>

#include <utility>

namespace {

class FakeAudioDeviceService final : public im::qt::AudioDeviceService {
public:
    bool startRecording(QString*) override {
        return true;
    } // startRecording：模型测试不实际访问麦克风
    im::qt::AudioCaptureResult stopRecording() override {
        return {};
    } // stopRecording：模型测试不交付录音草稿
    void cancelRecording() override {
    } // cancelRecording：模型测试无需取消真实录音
    bool play(QByteArray content, QString*) override {
        _played = std::move(content);
        return true;
    } // play：记录模型状态测试触发的语音正文
    void stopPlayback() override {
    } // stopPlayback：模型测试无需停止真实设备

    QByteArray _played;
};

class FakeSpeechService final : public im::qt::SpeechService {
public:
    void recognize(QString, QByteArray,
                   im::qt::SpeechRecognitionCallback callback) override {
        _callback = std::move(callback);
    } // recognize：保留模型识别角色使用的可控回调

    im::qt::SpeechRecognitionCallback _callback;
};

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
    void exposesVoiceDurationPlaybackAndRecognitionRoles();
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

void MessageModelTest::exposesVoiceDurationPlaybackAndRecognitionRoles() {
    const QByteArray pcm(im::qt::kVoiceBytesPerSecond * 2, '\0');
    auto speech = Message(QStringLiteral("speech"), QStringLiteral("peer"), 12);
    speech.kind = im::qt::ChatMessageKind::Speech;
    speech.hasAttachmentContent = true;
    speech.attachmentContent = pcm;
    FakeAudioDeviceService audio;
    FakeSpeechService recognition;
    im::qt::VoiceController voice(&audio, &recognition);
    voice.start(QStringLiteral("sid"));
    im::qt::MessageListModel model;
    model.setVoiceController(&voice);
    model.setMessages({speech}, QStringLiteral("self"));
    const QModelIndex index = model.index(0, 0);

    QCOMPARE(model.data(index, im::qt::MessageListModel::VoiceDurationRole)
                 .toString(), QStringLiteral("2.0 秒"));
    QVERIFY(voice.togglePlayback(QStringLiteral("speech"), pcm));
    QCOMPARE(model.data(index,
                        im::qt::MessageListModel::VoicePlaybackStateRole)
                 .toInt(),
             static_cast<int>(im::qt::VoiceController::PlaybackState::Playing));
    QCOMPARE(audio._played, pcm);
    QVERIFY(voice.recognize(QStringLiteral("speech"), pcm));
    QCOMPARE(model.data(index,
                        im::qt::MessageListModel::VoiceRecognitionStateRole)
                 .toInt(),
             static_cast<int>(
                 im::qt::VoiceController::RecognitionState::Loading));
    im::qt::SpeechRecognitionResult result;
    result.text = QStringLiteral("模拟识别结果");
    recognition._callback(std::move(result));
    QCOMPARE(model.data(index,
                        im::qt::MessageListModel::VoiceRecognitionTextRole)
                 .toString(), QStringLiteral("模拟识别结果"));
} // exposesVoiceDurationPlaybackAndRecognitionRoles：验证语音时长、单路播放与账号内识别缓存角色

} // namespace

QTEST_MAIN(MessageModelTest)

#include "message_model_test.moc"
