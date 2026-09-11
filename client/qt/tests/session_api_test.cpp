#include "im/qt/protobuf_http_client.h"
#include "im/qt/session_api.h"

#include "friend.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setNextResult(im::qt::HttpResult result) {
        _next_result = std::move(result);
    } // setNextResult：设置会话 API 下一次请求的可控响应

    void post(im::qt::HttpRequest request,
              im::qt::HttpCallback callback) override {
        _last_request = std::move(request);
        callback(std::move(_next_result));
    } // post：记录会话请求并同步交付预设响应

    [[nodiscard]] const im::qt::HttpRequest& lastRequest() const {
        return _last_request;
    } // lastRequest：返回最近一次会话 HTTP 请求

private:
    im::qt::HttpResult _next_result;
    im::qt::HttpRequest _last_request;
};

template <typename Response>
QByteArray Serialize(Response response) {
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // Serialize：序列化固定请求 ID 的会话测试响应

im::qt::ProtobufHttpClient MakeClient(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("session-request"); });
} // MakeClient：创建使用固定请求 ID 的会话协议客户端

bite_im::ChatSessionInfo Session(QString id, QString name, bool single) {
    bite_im::ChatSessionInfo session;
    session.setChatSessionId(std::move(id));
    session.setChatSessionName(std::move(name));
    if (single) {
        session.setSingleChatFriendId(QStringLiteral("peer-1"));
    }
    return session;
} // Session：构造 API 测试使用的最小完整会话

bite_im::UserInfo User(QString id, QString name) {
    bite_im::UserInfo user;
    user.setUserId(std::move(id));
    user.setNickname(std::move(name));
    return user;
} // User：构造成员 API 测试使用的完整用户

class SessionApiTest final : public QObject {
    Q_OBJECT

private slots:
    void mapsListAndPreview();
    void createsNamedGroupWithExactMembers();
    void mapsMembersAndRejectsMalformedSession();
};

void SessionApiTest::mapsListAndPreview() {
    auto single = Session(QStringLiteral("chat-1"),
                          QStringLiteral("Alice"), true);
    bite_im::StringMessageInfo text;
    text.setContent(QStringLiteral("你好"));
    bite_im::MessageContent content;
    content.setMessageType(bite_im::MessageTypeGadget::MessageType::STRING);
    content.setStringMessage(std::move(text));
    bite_im::MessageInfo message;
    message.setMessage(std::move(content));
    single.setPrevMessage(std::move(message));
    bite_im::GetChatSessionListRsp response;
    response.setRequestId(QStringLiteral("session-request"));
    response.setSuccess(true);
    response.setChatSessionInfoList({single});
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(response), 200});
    auto client = MakeClient(&transport);
    im::qt::SessionApi api(&client);
    im::qt::SessionListResult received;

    api.fetchSessions(QStringLiteral("sid"), [&received](auto result) {
        received = std::move(result);
    });

    QVERIFY(received.isOk());
    QCOMPARE(received.sessions.size(), 1);
    QCOMPARE(received.sessions.front().previewText, QStringLiteral("你好"));
    QCOMPARE(received.sessions.front().kind, im::qt::ChatSessionKind::Single);
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/get_chat_session_list"));
} // mapsListAndPreview：验证会话列表路由、单聊身份和文本摘要映射

void SessionApiTest::createsNamedGroupWithExactMembers() {
    bite_im::ChatSessionCreateRsp response;
    response.setRequestId(QStringLiteral("session-request"));
    response.setSuccess(true);
    response.setChatSessionInfo(Session(QStringLiteral("group-1"),
                                        QStringLiteral("学习群"), false));
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(response), 200});
    auto client = MakeClient(&transport);
    im::qt::SessionApi api(&client);
    im::qt::SessionCreateResult received;

    api.createGroup(QStringLiteral("sid"), QStringLiteral("学习群"),
                    {QStringLiteral("friend-1"), QStringLiteral("friend-2"),
                     QStringLiteral("self")},
                    [&received](auto result) { received = std::move(result); });

    QVERIFY(received.isOk());
    QCOMPARE(received.session.sessionId, QStringLiteral("group-1"));
    bite_im::ChatSessionCreateReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.chatSessionName(), QStringLiteral("学习群"));
    QCOMPARE(request.memberIdList().size(), 3);
    QVERIFY(!request.hasUserId());
} // createsNamedGroupWithExactMembers：验证群名、成员列表、受保护身份和成功会话响应

void SessionApiTest::mapsMembersAndRejectsMalformedSession() {
    bite_im::GetChatSessionMemberRsp member_response;
    member_response.setRequestId(QStringLiteral("session-request"));
    member_response.setSuccess(true);
    member_response.setMemberInfoList({
        User(QStringLiteral("u1"), QStringLiteral("A")),
        User(QStringLiteral("u1"), QStringLiteral("A")),
        User(QStringLiteral("u2"), QStringLiteral("B"))});
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(member_response), 200});
    auto client = MakeClient(&transport);
    im::qt::SessionApi api(&client);
    im::qt::SessionMemberResult members;
    api.fetchMembers(QStringLiteral("sid"), QStringLiteral("chat"),
                     [&members](auto result) { members = std::move(result); });
    QVERIFY(members.isOk());
    QCOMPARE(members.members.size(), 2);

    bite_im::GetChatSessionListRsp bad_response;
    bad_response.setRequestId(QStringLiteral("session-request"));
    bad_response.setSuccess(true);
    bite_im::ChatSessionInfo incomplete;
    incomplete.setChatSessionName(QStringLiteral("无 ID"));
    bad_response.setChatSessionInfoList({incomplete});
    transport.setNextResult({{}, Serialize(bad_response), 200});
    im::qt::SessionListResult bad;
    api.fetchSessions(QStringLiteral("sid"), [&bad](auto result) {
        bad = std::move(result);
    });
    QCOMPARE(bad.error.code, im::qt::ClientErrorCode::MalformedProtobuf);
} // mapsMembersAndRejectsMalformedSession：验证成员去重与缺少会话 ID 的成功响应被拒绝

} // namespace

QTEST_MAIN(SessionApiTest)

#include "session_api_test.moc"
