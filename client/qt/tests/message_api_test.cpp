#include "im/qt/message_api.h"
#include "im/qt/protobuf_http_client.h"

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

class MessageApiTest final : public QObject {
    Q_OBJECT

private slots:
    void fetchesRecentAndMapsText();
    void fetchesHistoryWithExactClosedInterval();
    void searchesMessagesAndPreservesResponseOrder();
    void rejectsNonTextKeywordSearchResponse();
    void rejectsDuplicateAndCrossSessionMessages();
    void sendsExactTextOneof();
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

} // namespace

QTEST_MAIN(MessageApiTest)

#include "message_api_test.moc"
