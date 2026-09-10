#include "im/qt/friend_api.h"
#include "im/qt/protobuf_http_client.h"

#include "friend.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

#include <utility>

namespace {

class FakeHttpTransport final : public im::qt::HttpTransport {
public:
    void setNextResult(im::qt::HttpResult result) {
        _next_result = std::move(result);
    } // setNextResult：设置好友 API 下一次请求的可控响应

    void post(im::qt::HttpRequest request,
              im::qt::HttpCallback callback) override {
        _last_request = std::move(request);
        callback(std::move(_next_result));
    } // post：记录好友请求并同步交付预设响应

    [[nodiscard]] const im::qt::HttpRequest& lastRequest() const {
        return _last_request;
    } // lastRequest：返回最近一次好友 HTTP 请求

private:
    im::qt::HttpResult _next_result;
    im::qt::HttpRequest _last_request;
};

bite_im::UserInfo User(QString id, QString nickname) {
    bite_im::UserInfo user;
    user.setUserId(std::move(id));
    user.setNickname(std::move(nickname));
    user.setDescription(QStringLiteral("保持好奇"));
    user.setPhone(QStringLiteral("13800138000"));
    user.setAvatar(QByteArray("A\0B", 3));
    return user;
} // User：构造好友 API 测试使用的完整协议用户

template <typename Response>
QByteArray Serialize(Response response) {
    QProtobufSerializer serializer;
    return response.serialize(&serializer);
} // Serialize：序列化固定请求 ID 的好友测试响应

im::qt::ProtobufHttpClient MakeClient(FakeHttpTransport* transport) {
    return im::qt::ProtobufHttpClient(
        QUrl(QStringLiteral("http://127.0.0.1:9000")), transport,
        std::chrono::milliseconds{500},
        []() { return QStringLiteral("friend-request"); });
} // MakeClient：创建使用固定请求 ID 的好友协议客户端

class FriendApiTest final : public QObject {
    Q_OBJECT

private slots:
    void mapsFriendListRouteAndUsers();
    void mapsSearchAndKeepsSuccessfulEmptyList();
    void mapsApplicationAndRequiresEventId();
    void mapsPendingProcessAndRemoveRoutes();
};

void FriendApiTest::mapsFriendListRouteAndUsers() {
    bite_im::GetFriendListRsp response;
    response.setRequestId(QStringLiteral("friend-request"));
    response.setSuccess(true);
    response.setFriendList({User(QStringLiteral("user-1"),
                                 QStringLiteral("alice"))});
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(response), 200});
    auto client = MakeClient(&transport);
    im::qt::FriendApi api(&client);
    im::qt::FriendListResult received;

    api.fetchFriends(QStringLiteral("session-1"),
                     [&received](auto result) {
                         received = std::move(result);
                     });

    QVERIFY(received.isOk());
    QCOMPARE(received.users.size(), 1);
    QCOMPARE(received.users.front().nickname, QStringLiteral("alice"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/get_friend_list"));
    bite_im::GetFriendListReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.sessionId(), QStringLiteral("session-1"));
    QVERIFY(!request.hasUserId());
} // mapsFriendListRouteAndUsers：验证列表路由、可信身份边界和五字段映射

void FriendApiTest::mapsSearchAndKeepsSuccessfulEmptyList() {
    bite_im::FriendSearchRsp response;
    response.setRequestId(QStringLiteral("friend-request"));
    response.setSuccess(true);
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(response), 200});
    auto client = MakeClient(&transport);
    im::qt::FriendApi api(&client);
    im::qt::FriendListResult received;

    api.searchUsers(QStringLiteral("session-2"), QStringLiteral("bob"),
                    [&received](auto result) {
                        received = std::move(result);
                    });

    QVERIFY(received.isOk());
    QVERIFY(received.users.isEmpty());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/search_friend"));
    bite_im::FriendSearchReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.sessionId(), QStringLiteral("session-2"));
    QCOMPARE(request.searchKey(), QStringLiteral("bob"));
} // mapsSearchAndKeepsSuccessfulEmptyList：验证搜索字段且空结果不被误判为故障

void FriendApiTest::mapsApplicationAndRequiresEventId() {
    bite_im::FriendAddRsp response;
    response.setRequestId(QStringLiteral("friend-request"));
    response.setSuccess(true);
    FakeHttpTransport transport;
    transport.setNextResult({{}, Serialize(response), 200});
    auto client = MakeClient(&transport);
    im::qt::FriendApi api(&client);
    im::qt::FriendMutationResult received;

    api.sendFriendApplication(
        QStringLiteral("session-3"), QStringLiteral("user-3"),
        [&received](auto result) { received = std::move(result); });
    QCOMPARE(received.error.code,
             im::qt::ClientErrorCode::MalformedProtobuf);

    response.setNotifyEventId(QStringLiteral("event-3"));
    transport.setNextResult({{}, Serialize(response), 200});
    api.sendFriendApplication(
        QStringLiteral("session-3"), QStringLiteral("user-3"),
        [&received](auto result) { received = std::move(result); });
    QVERIFY(received.isOk());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/add_friend_apply"));
    bite_im::FriendAddReq request;
    QProtobufSerializer serializer;
    QVERIFY(request.deserialize(&serializer, transport.lastRequest().body));
    QCOMPARE(request.respondentId(), QStringLiteral("user-3"));
    QVERIFY(!request.hasUserId());
} // mapsApplicationAndRequiresEventId：验证申请目标与成功事件 ID 闭环

void FriendApiTest::mapsPendingProcessAndRemoveRoutes() {
    FakeHttpTransport transport;
    auto client = MakeClient(&transport);
    im::qt::FriendApi api(&client);

    bite_im::FriendEvent event;
    event.setEventId(QStringLiteral("event-9"));
    event.setSender(User(QStringLiteral("applicant-9"),
                         QStringLiteral("Carol")));
    bite_im::GetPendingFriendEventListRsp pending_response;
    pending_response.setRequestId(QStringLiteral("friend-request"));
    pending_response.setSuccess(true);
    pending_response.setEvent({event});
    transport.setNextResult({{}, Serialize(pending_response), 200});
    im::qt::PendingFriendListResult pending;
    api.fetchPendingApplications(
        QStringLiteral("session-9"),
        [&pending](auto result) { pending = std::move(result); });
    QVERIFY(pending.isOk());
    QCOMPARE(pending.applications.front().eventId,
             QStringLiteral("event-9"));
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/get_pending_friend_events"));

    bite_im::FriendAddProcessRsp process_response;
    process_response.setRequestId(QStringLiteral("friend-request"));
    process_response.setSuccess(true);
    transport.setNextResult({{}, Serialize(process_response), 200});
    im::qt::FriendMutationResult mutation;
    api.processFriendApplication(
        QStringLiteral("session-9"), QStringLiteral("event-9"),
        QStringLiteral("applicant-9"), true,
        [&mutation](auto result) { mutation = std::move(result); });
    QVERIFY(mutation.isOk());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/add_friend_process"));
    bite_im::FriendAddProcessReq process_request;
    QProtobufSerializer serializer;
    QVERIFY(process_request.deserialize(
        &serializer, transport.lastRequest().body));
    QCOMPARE(process_request.notifyEventId(), QStringLiteral("event-9"));
    QCOMPARE(process_request.applyUserId(), QStringLiteral("applicant-9"));
    QVERIFY(process_request.agree());
    QVERIFY(!process_request.hasUserId());

    bite_im::FriendRemoveRsp remove_response;
    remove_response.setRequestId(QStringLiteral("friend-request"));
    remove_response.setSuccess(true);
    transport.setNextResult({{}, Serialize(remove_response), 200});
    api.removeFriend(
        QStringLiteral("session-9"), QStringLiteral("friend-9"),
        [&mutation](auto result) { mutation = std::move(result); });
    QVERIFY(mutation.isOk());
    QCOMPARE(transport.lastRequest().url.path(),
             QStringLiteral("/service/friend/remove_friend"));
    bite_im::FriendRemoveReq remove_request;
    QVERIFY(remove_request.deserialize(
        &serializer, transport.lastRequest().body));
    QCOMPARE(remove_request.peerId(), QStringLiteral("friend-9"));
    QVERIFY(!remove_request.hasUserId());
} // mapsPendingProcessAndRemoveRoutes：验证三条 Qt-9 路由、字段和正确处理响应类型

} // namespace

QTEST_MAIN(FriendApiTest)

#include "friend_api_test.moc"
