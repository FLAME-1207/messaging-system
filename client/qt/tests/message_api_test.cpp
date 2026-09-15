#include "im/qt/message_api.h"
#include "im/qt/attachment_policy.h"
#include "im/qt/protobuf_http_client.h"
#include "im/qt/message_proto_mapper.h"
#include "im/qt/voice_policy.h"

#include "message_storage.qpb.h"
#include "message_transmit.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setResult(im::qt::HttpResult result) {
        _result = std::move(result);
    } // setResult：设置消息 API 下一次可控 HTTP 响应

    void post(im::qt::HttpRequest request,
              im::qt::HttpCallback callback) override {
        _request = std::move(request);
        callback(std::move(_result));
    } // post：记录消息请求并同步交付预设响应

    im::qt::HttpRequest _request;
    im::qt::HttpResult _result;
};

template <typename Response>
QByteArray Serialize(Response response) {
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // Serialize：序列化固定请求 ID 的消息测试响应

im::qt::ProtobufHttpClient Client(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("message-request"); });
} // Client：创建使用固定关联 ID 的消息协议客户端

bite_im::MessageInfo Text(QString id, QString chat, QString body) {
    bite_im::UserInfo sender;
    sender.setUserId(QStringLiteral("u1"));
    sender.setNickname(QStringLiteral("Alice"));
    bite_im::StringMessageInfo text;
    text.setContent(std::move(body));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::STRING);
    content.setStringMessage(std::move(text));
    bite_im::MessageInfo message;
    message.setMessageId(std::move(id));
    message.setChatSessionId(std::move(chat));
    message.setTimestamp(100);
    message.setSender(std::move(sender));
    message.setMessage(std::move(content));
    return message;
} // Text：构造完整权威文字消息

bite_im::MessageInfo Image(QString id, QString chat) {
    auto message = Text(std::move(id), std::move(chat), QStringLiteral("占位"));
    bite_im::ImageMessageInfo image;
    image.setFileId(QStringLiteral("file-id"));
    image.setImageContent(QByteArrayLiteral("image"));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::IMAGE);
    content.setImageMessage(std::move(image));
    message.setMessage(std::move(content));
    return message;
} // Image：构造协议合法但不应出现在关键词搜索中的图片消息

bite_im::MessageInfo File(QString id, QString chat, QByteArray body,
                          bool inlineBody = true) {
    auto message = Text(std::move(id), std::move(chat), QStringLiteral("占位"));
    bite_im::FileMessageInfo file;
    file.setFileId(QStringLiteral("stored-file"));
    file.setFileName(QStringLiteral("report.bin"));
    file.setFileSize(body.size());
    if (inlineBody) {
        file.setFileContents(std::move(body));
    }
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::FILE);
    content.setFileMessage(std::move(file));
    message.setMessage(std::move(content));
    return message;
} // File：构造可切换内联正文 presence 的权威文件消息

bite_im::MessageInfo Speech(QString id, QString chat, QByteArray body,
                            bool inlineBody = true) {
    auto message = Text(std::move(id), std::move(chat), QStringLiteral("占位"));
    bite_im::SpeechMessageInfo speech;
    speech.setFileId(QStringLiteral("stored-speech"));
    if (inlineBody) {
        speech.setFileContents(std::move(body));
    }
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::SPEECH);
    content.setSpeechMessage(std::move(speech));
    message.setMessage(std::move(content));
    return message;
} // Speech：构造可切换内联正文 presence 的权威语音消息

class MessageApiTest final : public QObject {
    Q_OBJECT

private slots:
    void fetchesRecentAndMapsText();
    void fetchesHistoryWithExactClosedInterval();
    void searchesMessagesAndPreservesResponseOrder();
    void rejectsNonTextKeywordSearchResponse();
    void rejectsDuplicateAndCrossSessionMessages();
    void sendsExactTextOneof();
    void sendsExactImageAndZeroByteFileOneofs();
    void sendsExactSpeechOneofAndRejectsShortPcm();
    void mapsInlineAndRemoteAttachmentPresence();
};

void MessageApiTest::fetchesRecentAndMapsText() {
    bite_im::GetRecentMsgRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    response.setMsgList({Text(QStringLiteral("m1"), QStringLiteral("chat"),
                              QStringLiteral("你好"))});
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::RecentMessagesResult received;
    api.fetchRecent(QStringLiteral("sid"), QStringLiteral("chat"), 50,
                    [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.messages.size(), 1);
    QCOMPARE(received.messages.front().text, QStringLiteral("你好"));
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/message_storage/get_recent"));
    bite_im::GetRecentMsgReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.msgCount(), 50);
    QVERIFY(!request.hasUserId());
} // fetchesRecentAndMapsText：验证最近消息路由、数量和严格文字映射

void MessageApiTest::fetchesHistoryWithExactClosedInterval() {
    bite_im::GetHistoryMsgRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    response.setMsgList({Text(QStringLiteral("m1"), QStringLiteral("chat"),
                              QStringLiteral("历史"))});
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::MessageQueryResult received;
    api.fetchHistory(QStringLiteral("sid"), QStringLiteral("chat"),
                     3600, 7199,
                     [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.messages.size(), 1);
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/message_storage/get_history"));
    bite_im::GetHistoryMsgReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.startTime(), 3600);
    QCOMPARE(request.overTime(), 7199);
    QVERIFY(request.hasSessionId());
    QVERIFY(!request.hasUserId());
} // fetchesHistoryWithExactClosedInterval：验证历史路由原样携带客户端规范化后的闭区间秒数

void MessageApiTest::searchesMessagesAndPreservesResponseOrder() {
    bite_im::MsgSearchRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    response.setMsgList({
        Text(QStringLiteral("relevant"), QStringLiteral("chat"),
             QStringLiteral("更相关")),
        Text(QStringLiteral("older"), QStringLiteral("chat"),
             QStringLiteral("较早"))});
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::MessageQueryResult received;
    api.searchMessages(QStringLiteral("sid"), QStringLiteral("chat"),
                       QStringLiteral("  课程  "),
                       [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.messages.size(), 2);
    QCOMPARE(received.messages.at(0).messageId, QStringLiteral("relevant"));
    QCOMPARE(received.messages.at(1).messageId, QStringLiteral("older"));
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/message_storage/search_history"));
    bite_im::MsgSearchReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.searchKey(), QStringLiteral("课程"));
    QVERIFY(request.hasSessionId());
    QVERIFY(!request.hasUserId());
} // searchesMessagesAndPreservesResponseOrder：验证关键词规范化、路由和服务端相关性顺序不被重排

void MessageApiTest::rejectsNonTextKeywordSearchResponse() {
    bite_im::MsgSearchRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    response.setMsgList({Image(QStringLiteral("image"),
                               QStringLiteral("chat"))});
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::MessageQueryResult received;
    api.searchMessages(QStringLiteral("sid"), QStringLiteral("chat"),
                       QStringLiteral("关键词"),
                       [&received](auto result) { received = std::move(result); });

    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);
    QVERIFY(received.messages.isEmpty());
} // rejectsNonTextKeywordSearchResponse：验证关键词响应混入非文字消息时整批安全失败

void MessageApiTest::rejectsDuplicateAndCrossSessionMessages() {
    FakeHttpTransport transport;
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    bite_im::GetRecentMsgRsp duplicate;
    duplicate.setRequestId(QStringLiteral("message-request"));
    duplicate.setSuccess(true);
    duplicate.setMsgList({
        Text(QStringLiteral("same"), QStringLiteral("chat"), QStringLiteral("A")),
        Text(QStringLiteral("same"), QStringLiteral("chat"), QStringLiteral("B"))});
    transport.setResult({{}, Serialize(duplicate), 200});
    im::qt::RecentMessagesResult result;
    api.fetchRecent(QStringLiteral("sid"), QStringLiteral("chat"), 50,
                    [&result](auto value) { result = std::move(value); });
    QCOMPARE(result.error.code, im::qt::ClientErrorCode::MalformedProtobuf);

    bite_im::GetRecentMsgRsp cross;
    cross.setRequestId(QStringLiteral("message-request"));
    cross.setSuccess(true);
    cross.setMsgList({Text(QStringLiteral("m2"), QStringLiteral("other"),
                           QStringLiteral("C"))});
    transport.setResult({{}, Serialize(cross), 200});
    api.fetchRecent(QStringLiteral("sid"), QStringLiteral("chat"), 50,
                    [&result](auto value) { result = std::move(value); });
    QCOMPARE(result.error.code, im::qt::ClientErrorCode::MalformedProtobuf);
} // rejectsDuplicateAndCrossSessionMessages：验证重复 ID 与跨会话成功响应安全失败

void MessageApiTest::sendsExactTextOneof() {
    bite_im::NewMessageRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::SendTextResult received;
    api.sendText(QStringLiteral("sid"), QStringLiteral("chat"),
                 QStringLiteral("正文"),
                 [&received](auto result) { received = std::move(result); });
    QVERIFY(received.isOk());
    QCOMPARE(transport._request.url.path(),
             QStringLiteral("/service/message_transmit/new_message"));
    bite_im::NewMessageReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QVERIFY(request.hasSessionId());
    QVERIFY(!request.hasUserId());
    QVERIFY(request.hasMessage());
    QCOMPARE(request.message().stringMessage().content(), QStringLiteral("正文"));
} // sendsExactTextOneof：验证发送请求只包含可信 Session、会话 ID 和文字 oneof

void MessageApiTest::sendsExactImageAndZeroByteFileOneofs() {
    bite_im::NewMessageRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::SendTextResult received;

    const QByteArray image_bytes("I\0M", 3);
    api.sendImage(QStringLiteral("sid"), QStringLiteral("chat"), image_bytes,
                  [&received](auto result) {
                      received = std::move(result);
                  });
    QVERIFY(received.isOk());
    QCOMPARE(transport._request.timeout,
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 im::qt::kAttachmentRequestTimeout));
    bite_im::NewMessageReq image_request;
    QProtobufSerializer serializer;
    QVERIFY(image_request.deserialize(&serializer, transport._request.body));
    QCOMPARE(image_request.message().messageType(),
             bite_im::MessageTypeGadget::MessageType::IMAGE);
    QVERIFY(image_request.message().hasImageMessage());
    QVERIFY(!image_request.message().imageMessage().hasFileId());
    QCOMPARE(image_request.message().imageMessage().imageContent(),
             image_bytes);

    transport.setResult({{}, Serialize(response), 200});
    api.sendFile(QStringLiteral("sid"), QStringLiteral("chat"),
                 QStringLiteral("empty.txt"), {},
                 [&received](auto result) {
                     received = std::move(result);
                 });
    QVERIFY(received.isOk());
    bite_im::NewMessageReq file_request;
    QVERIFY(file_request.deserialize(&serializer, transport._request.body));
    QCOMPARE(file_request.message().messageType(),
             bite_im::MessageTypeGadget::MessageType::FILE);
    QVERIFY(file_request.message().hasFileMessage());
    const auto& file = file_request.message().fileMessage();
    QVERIFY(!file.hasFileId());
    QVERIFY(file.hasFileName());
    QCOMPARE(file.fileName(), QStringLiteral("empty.txt"));
    QVERIFY(file.hasFileSize());
    QCOMPARE(file.fileSize(), 0);
    QVERIFY(file.hasFileContents());
    QVERIFY(file.fileContents().isEmpty());
} // sendsExactImageAndZeroByteFileOneofs：验证附件发送无文件 ID、30 秒期限及零字节 presence

void MessageApiTest::mapsInlineAndRemoteAttachmentPresence() {
    im::qt::ChatMessage image;
    im::qt::ChatMessage inline_file;
    im::qt::ChatMessage remote_file;
    im::qt::ChatMessage inline_speech;
    im::qt::ChatMessage remote_speech;
    QString error;
    QVERIFY(im::qt::mapMessageInfo(
        Image(QStringLiteral("image"), QStringLiteral("chat")),
        &image, &error));
    const auto inline_info = File(
        QStringLiteral("inline"), QStringLiteral("chat"),
        QByteArrayLiteral("abc"));
    QVERIFY(inline_info.hasMessage());
    QVERIFY(inline_info.message().hasFileMessage());
    const auto& inline_proto = inline_info.message().fileMessage();
    QVERIFY(inline_proto.hasFileId());
    QVERIFY(inline_proto.hasFileName());
    QVERIFY(inline_proto.hasFileSize());
    QVERIFY(inline_proto.hasFileContents());
    QCOMPARE(inline_proto.fileId(), QStringLiteral("stored-file"));
    QCOMPARE(inline_proto.fileName(), QStringLiteral("report.bin"));
    QCOMPARE(inline_proto.fileSize(), 3);
    QCOMPARE(inline_proto.fileContents(), QByteArrayLiteral("abc"));
    QVERIFY(im::qt::mapMessageInfo(inline_info, &inline_file, &error));
    QVERIFY(im::qt::mapMessageInfo(
        File(QStringLiteral("remote"), QStringLiteral("chat"),
             QByteArray{}, false),
        &remote_file, &error));
    QVERIFY(im::qt::mapMessageInfo(
        Speech(QStringLiteral("inline-speech"), QStringLiteral("chat"),
               QByteArray(im::qt::kMinimumVoiceBytes, '\0')),
        &inline_speech, &error));
    QVERIFY(im::qt::mapMessageInfo(
        Speech(QStringLiteral("remote-speech"), QStringLiteral("chat"),
               QByteArray{}, false),
        &remote_speech, &error));

    QCOMPARE(image.kind, im::qt::ChatMessageKind::Image);
    QVERIFY(image.hasAttachmentContent);
    QCOMPARE(inline_file.fileName, QStringLiteral("report.bin"));
    QVERIFY(inline_file.hasAttachmentContent);
    QCOMPARE(inline_file.attachmentContent,
             QByteArrayLiteral("abc"));
    QVERIFY(!remote_file.hasAttachmentContent);
    QCOMPARE(remote_file.fileId, QStringLiteral("stored-file"));
    QCOMPARE(inline_speech.kind, im::qt::ChatMessageKind::Speech);
    QVERIFY(inline_speech.hasAttachmentContent);
    QCOMPARE(inline_speech.fileSize, im::qt::kMinimumVoiceBytes);
    QVERIFY(!remote_speech.hasAttachmentContent);
    QCOMPARE(remote_speech.fileId, QStringLiteral("stored-speech"));
    QCOMPARE(remote_speech.fileSize, -1);
} // mapsInlineAndRemoteAttachmentPresence：验证图片、文件与语音的内联或仅文件 ID 权威形态

void MessageApiTest::sendsExactSpeechOneofAndRejectsShortPcm() {
    bite_im::NewMessageRsp response;
    response.setRequestId(QStringLiteral("message-request"));
    response.setSuccess(true);
    FakeHttpTransport transport;
    transport.setResult({{}, Serialize(response), 200});
    auto client = Client(&transport);
    im::qt::MessageApi api(&client);
    im::qt::SendTextResult received;
    const QByteArray pcm(im::qt::kMinimumVoiceBytes, '\0');

    api.sendSpeech(QStringLiteral("sid"), QStringLiteral("chat"), pcm,
                   [&received](auto result) { received = std::move(result); });
    QVERIFY(received.isOk());
    QCOMPARE(transport._request.timeout,
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 im::qt::kAttachmentRequestTimeout));
    bite_im::NewMessageReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport._request.body));
    QCOMPARE(request.message().messageType(),
             bite_im::MessageTypeGadget::MessageType::SPEECH);
    QVERIFY(request.message().hasSpeechMessage());
    QVERIFY(!request.message().speechMessage().hasFileId());
    QVERIFY(request.message().speechMessage().hasFileContents());
    QCOMPARE(request.message().speechMessage().fileContents(), pcm);

    api.sendSpeech(QStringLiteral("sid"), QStringLiteral("chat"),
                   QByteArrayLiteral("short"),
                   [&received](auto result) { received = std::move(result); });
    QCOMPARE(received.error.code, im::qt::ClientErrorCode::InvalidRequest);
} // sendsExactSpeechOneofAndRejectsShortPcm：验证语音 oneof、附件期限与最短时长边界

} // namespace

QTEST_MAIN(MessageApiTest)

#include "message_api_test.moc"
