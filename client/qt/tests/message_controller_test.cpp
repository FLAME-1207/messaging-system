#include "im/qt/message_controller.h"
#include "im/qt/session_controller.h"
#include "im/qt/voice_policy.h"

#include <QSignalSpy>
#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeSessionService final : public im::qt::SessionService {
public:
    void fetchSessions(QString, im::qt::SessionListCallback callback) override {
        _lists.push_back(std::move(callback));
    } // fetchSessions：保留可控会话快照回调
    void createGroup(QString, QString, QList<QString>,
                     im::qt::SessionCreateCallback) override {
    } // createGroup：消息控制器测试不创建群聊
    void fetchMembers(QString, QString,
                      im::qt::SessionMemberCallback) override {
    } // fetchMembers：消息控制器测试不完成成员查询

    std::vector<im::qt::SessionListCallback> _lists;
};

class FakeMessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString chatSessionId, int count,
                     im::qt::RecentMessagesCallback callback) override {
        _recent_chats.push_back(std::move(chatSessionId));
        _counts.push_back(count);
        _recent.push_back(std::move(callback));
    } // fetchRecent：记录会话与数量并保留最近消息回调
    void fetchHistory(QString, QString, qint64, qint64,
                      im::qt::MessageQueryCallback) override {
    } // fetchHistory：实时消息控制器测试不执行历史查询
    void searchMessages(QString, QString, QString,
                        im::qt::MessageQueryCallback) override {
    } // searchMessages：实时消息控制器测试不执行关键词搜索
    void sendText(QString, QString chatSessionId, QString text,
                  im::qt::SendTextCallback callback) override {
        _send_chats.push_back(std::move(chatSessionId));
        _texts.push_back(std::move(text));
        _sends.push_back(std::move(callback));
    } // sendText：记录正文并保留发送回调
    void sendImage(QString, QString chatSessionId, QByteArray content,
                   im::qt::SendTextCallback callback) override {
        _send_chats.push_back(std::move(chatSessionId));
        _attachments.push_back(std::move(content));
        _sends.push_back(std::move(callback));
    } // sendImage：记录图片正文并保留发送回调
    void sendFile(QString, QString chatSessionId, QString fileName,
                  QByteArray content,
                  im::qt::SendTextCallback callback) override {
        _send_chats.push_back(std::move(chatSessionId));
        _file_names.push_back(std::move(fileName));
        _attachments.push_back(std::move(content));
        _sends.push_back(std::move(callback));
    } // sendFile：记录文件名称与正文并保留发送回调
    void sendSpeech(QString, QString chatSessionId, QByteArray content,
                    im::qt::SendTextCallback callback) override {
        _send_chats.push_back(std::move(chatSessionId));
        _attachments.push_back(std::move(content));
        _sends.push_back(std::move(callback));
    } // sendSpeech：记录固定 PCM 正文并保留发送回调

    std::vector<QString> _recent_chats;
    std::vector<int> _counts;
    std::vector<im::qt::RecentMessagesCallback> _recent;
    std::vector<QString> _send_chats;
    std::vector<QString> _texts;
    std::vector<QString> _file_names;
    std::vector<QByteArray> _attachments;
    std::vector<im::qt::SendTextCallback> _sends;
};

im::qt::ChatSessionSummary Chat(QString id) {
    im::qt::ChatSessionSummary session;
    session.sessionId = std::move(id);
    session.name = QStringLiteral("会话");
    session.previewText = QStringLiteral("暂无消息");
    return session;
} // Chat：构造消息控制器测试使用的会话摘要

im::qt::ChatMessage Message(QString id, QString chat, QString sender,
                            QString text, qint64 timestamp) {
    im::qt::ChatMessage message;
    message.messageId = std::move(id);
    message.sessionId = std::move(chat);
    message.senderId = std::move(sender);
    message.senderName = QStringLiteral("用户");
    message.text = std::move(text);
    message.timestamp = timestamp;
    return message;
} // Message：构造完整权威文字消息

im::qt::ChatMessage AttachmentMessage(im::qt::ChatMessageKind kind,
                                      QString id,
                                      QString chat,
                                      QByteArray content,
                                      QString fileName = {}) {
    auto message = Message(std::move(id), std::move(chat),
                           QStringLiteral("self"), {}, 30);
    message.kind = kind;
    message.fileName = std::move(fileName);
    message.fileSize = kind == im::qt::ChatMessageKind::File
        ? content.size() : -1;
    message.hasAttachmentContent = true;
    message.attachmentContent = std::move(content);
    return message;
} // AttachmentMessage：构造带内联正文的权威图片或文件消息

void LoadChats(FakeSessionService* service,
               im::qt::SessionController* controller,
               QList<im::qt::ChatSessionSummary> chats) {
    controller->start(QStringLiteral("account"));
    im::qt::SessionListResult result;
    result.sessions = std::move(chats);
    auto callback = std::move(service->_lists.back());
    callback(std::move(result));
} // LoadChats：完成会话控制器的初始权威快照

class MessageControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void mergesSnapshotAndNotificationWithUnread();
    void syncsOnlyAuthoritativeSendAndBoundsPolling();
    void serializesAndSyncsImageAndZeroByteFile();
    void preservesFailedSpeechDraftAndAcceptsHttpSuccess();
    void ignoresLateAccountCallbacksAndReconcilesUnknownSession();
};

void MessageControllerTest::mergesSnapshotAndNotificationWithUnread() {
    FakeSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    LoadChats(&session_service, &sessions,
              {Chat(QStringLiteral("a")), Chat(QStringLiteral("b"))});
    FakeMessageService service;
    im::qt::MessageController controller(&service, &sessions, {0});
    controller.start(QStringLiteral("sid"));
    controller.setCurrentUserId(QStringLiteral("self"));
    controller.selectSession(QStringLiteral("a"));
    QCOMPARE(service._counts.back(), 50);

    QVERIFY(controller.applyIncoming(Message(
        QStringLiteral("m3"), QStringLiteral("a"), QStringLiteral("peer"),
        QStringLiteral("快照后通知"), 30)));
    QVERIFY(controller.applyIncoming(Message(
        QStringLiteral("m2"), QStringLiteral("b"), QStringLiteral("peer"),
        QStringLiteral("新消息"), 20)));
    QVERIFY(controller.applyIncoming(Message(
        QStringLiteral("m2"), QStringLiteral("b"), QStringLiteral("peer"),
        QStringLiteral("重复"), 20)));
    QCOMPARE(sessions.sessions().front().sessionId, QStringLiteral("b"));
    QCOMPARE(sessions.sessions().front().unreadCount, 1);

    im::qt::RecentMessagesResult snapshot;
    snapshot.messages.push_back(Message(
        QStringLiteral("m1"), QStringLiteral("a"), QStringLiteral("peer"),
        QStringLiteral("旧消息"), 10));
    auto recent = std::move(service._recent.front());
    recent(std::move(snapshot));
    QCOMPARE(controller.visibleMessages(QStringLiteral("a")).size(), 2);
    QCOMPARE(controller.visibleMessages(QStringLiteral("a")).back().messageId,
             QStringLiteral("m3"));
    controller.selectSession(QStringLiteral("b"));
    QVERIFY(sessions.sessions().front().unreadCount == 1);
    im::qt::RecentMessagesResult b_failure;
    b_failure.error.code = im::qt::ClientErrorCode::Business;
    b_failure.error.message = QStringLiteral("存储暂不可用");
    auto failed = std::move(service._recent.at(1));
    failed(std::move(b_failure));
    QCOMPARE(sessions.sessions().front().unreadCount, 1);
    controller.refreshRecent(QStringLiteral("b"));
    im::qt::RecentMessagesResult b_snapshot;
    b_snapshot.messages.push_back(Message(
        QStringLiteral("m2"), QStringLiteral("b"), QStringLiteral("peer"),
        QStringLiteral("新消息"), 20));
    auto b_recent = std::move(service._recent.at(2));
    b_recent(std::move(b_snapshot));
    controller.markVisible(QStringLiteral("b"));
    QCOMPARE(sessions.sessions().front().unreadCount, 0);
} // mergesSnapshotAndNotificationWithUnread：验证通知去重、置顶及内容可见后清未读

void MessageControllerTest::syncsOnlyAuthoritativeSendAndBoundsPolling() {
    FakeSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    LoadChats(&session_service, &sessions, {Chat(QStringLiteral("chat"))});
    FakeMessageService service;
    im::qt::MessageController controller(&service, &sessions, {0});
    controller.start(QStringLiteral("sid"));
    controller.setCurrentUserId(QStringLiteral("self"));
    controller.selectSession(QStringLiteral("chat"));
    im::qt::RecentMessagesResult empty;
    auto initial = std::move(service._recent.front());
    initial(std::move(empty));

    QVERIFY(controller.sendText(QStringLiteral("chat"), QStringLiteral("正文")));
    QVERIFY(!controller.sendText(QStringLiteral("chat"), QStringLiteral("重复提交")));
    im::qt::SendTextResult success;
    auto send = std::move(service._sends.front());
    send(std::move(success));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Syncing);
    QTRY_COMPARE(service._recent.size(), 2U);
    im::qt::RecentMessagesResult authoritative;
    authoritative.messages.push_back(Message(
        QStringLiteral("server-id"), QStringLiteral("chat"),
        QStringLiteral("self"), QStringLiteral("正文"), 30));
    auto sync = std::move(service._recent.at(1));
    sync(std::move(authoritative));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Synced);
    QCOMPARE(controller.visibleMessages(QStringLiteral("chat")).size(), 1);

    QVERIFY(controller.sendText(QStringLiteral("chat"), QStringLiteral("等待")));
    auto second_send = std::move(service._sends.at(1));
    second_send(im::qt::SendTextResult{});
    QTRY_COMPARE(service._recent.size(), 3U);
    auto missing = std::move(service._recent.at(2));
    im::qt::RecentMessagesResult unchanged;
    unchanged.messages.push_back(Message(
        QStringLiteral("server-id"), QStringLiteral("chat"),
        QStringLiteral("self"), QStringLiteral("正文"), 30));
    missing(std::move(unchanged));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Waiting);
} // syncsOnlyAuthoritativeSendAndBoundsPolling：验证单会话串行、权威气泡和有界同步超时

void MessageControllerTest::serializesAndSyncsImageAndZeroByteFile() {
    FakeSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    LoadChats(&session_service, &sessions, {Chat(QStringLiteral("chat"))});
    FakeMessageService service;
    im::qt::MessageController controller(&service, &sessions, {0});
    controller.start(QStringLiteral("sid"));
    controller.setCurrentUserId(QStringLiteral("self"));
    controller.selectSession(QStringLiteral("chat"));
    auto initial = std::move(service._recent.front());
    initial(im::qt::RecentMessagesResult{});

    const QByteArray image("I\0M", 3);
    QVERIFY(controller.sendImage(QStringLiteral("chat"), image));
    QVERIFY(!controller.sendFile(QStringLiteral("chat"),
                                 QStringLiteral("blocked.txt"), {}));
    QCOMPARE(service._attachments.front(), image);
    service._sends.front()(im::qt::SendTextResult{});
    QTRY_COMPARE(service._recent.size(), 2U);
    im::qt::RecentMessagesResult image_snapshot;
    image_snapshot.messages.push_back(AttachmentMessage(
        im::qt::ChatMessageKind::Image, QStringLiteral("image-id"),
        QStringLiteral("chat"), image));
    service._recent.at(1)(std::move(image_snapshot));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Synced);

    QVERIFY(controller.sendFile(QStringLiteral("chat"),
                                QStringLiteral("empty.txt"), {}));
    QCOMPARE(service._file_names.back(), QStringLiteral("empty.txt"));
    QVERIFY(service._attachments.back().isEmpty());
    service._sends.at(1)(im::qt::SendTextResult{});
    QTRY_COMPARE(service._recent.size(), 3U);
    im::qt::RecentMessagesResult file_snapshot;
    file_snapshot.messages.push_back(AttachmentMessage(
        im::qt::ChatMessageKind::Image, QStringLiteral("image-id"),
        QStringLiteral("chat"), image));
    file_snapshot.messages.push_back(AttachmentMessage(
        im::qt::ChatMessageKind::File, QStringLiteral("file-id"),
        QStringLiteral("chat"), {}, QStringLiteral("empty.txt")));
    service._recent.at(2)(std::move(file_snapshot));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Synced);
    QCOMPARE(controller.visibleMessages(QStringLiteral("chat")).size(), 2);
} // serializesAndSyncsImageAndZeroByteFile：验证三类消息共用串行状态并按摘要与元数据权威收敛

void MessageControllerTest::preservesFailedSpeechDraftAndAcceptsHttpSuccess() {
    FakeSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    LoadChats(&session_service, &sessions, {Chat(QStringLiteral("chat"))});
    FakeMessageService service;
    im::qt::MessageController controller(&service, &sessions, {0});
    controller.start(QStringLiteral("sid"));
    controller.setCurrentUserId(QStringLiteral("self"));
    controller.selectSession(QStringLiteral("chat"));
    service._recent.front()(im::qt::RecentMessagesResult{});
    QSignalSpy accepted(&controller,
                        &im::qt::MessageController::speechDraftAccepted);
    const QByteArray pcm(im::qt::kMinimumVoiceBytes, '\0');

    QVERIFY(!controller.sendSpeech(QStringLiteral("chat"),
                                   QByteArrayLiteral("short")));
    QVERIFY(controller.sendSpeech(QStringLiteral("chat"), pcm));
    QCOMPARE(service._attachments.front(), pcm);
    im::qt::SendTextResult failed;
    failed.error.code = im::qt::ClientErrorCode::Network;
    failed.error.message = QStringLiteral("发送失败");
    service._sends.front()(std::move(failed));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Failed);
    QCOMPARE(accepted.count(), 0);

    QVERIFY(controller.sendSpeech(QStringLiteral("chat"), pcm));
    service._sends.at(1)(im::qt::SendTextResult{});
    QCOMPARE(accepted.count(), 1);
    QCOMPARE(accepted.front().front().toString(), QStringLiteral("chat"));
    QTRY_COMPARE(service._recent.size(), 2U);
    im::qt::RecentMessagesResult authoritative;
    authoritative.messages.push_back(AttachmentMessage(
        im::qt::ChatMessageKind::Speech, QStringLiteral("speech-id"),
        QStringLiteral("chat"), pcm));
    service._recent.at(1)(std::move(authoritative));
    QCOMPARE(controller.sendState(QStringLiteral("chat")),
             im::qt::MessageController::SendState::Synced);
    QCOMPARE(controller.visibleMessages(QStringLiteral("chat")).size(), 1);
} // preservesFailedSpeechDraftAndAcceptsHttpSuccess：验证非法 PCM 拒绝、失败保留及 HTTP 接受后权威语音收敛

void MessageControllerTest::ignoresLateAccountCallbacksAndReconcilesUnknownSession() {
    FakeSessionService session_service;
    im::qt::SessionController sessions(&session_service);
    LoadChats(&session_service, &sessions, {Chat(QStringLiteral("known"))});
    FakeMessageService service;
    im::qt::MessageController controller(&service, &sessions, {0});
    controller.start(QStringLiteral("old"));
    controller.selectSession(QStringLiteral("known"));
    auto late = std::move(service._recent.front());
    controller.start(QStringLiteral("new"));
    im::qt::RecentMessagesResult old_result;
    old_result.messages.push_back(Message(
        QStringLiteral("old"), QStringLiteral("known"), QStringLiteral("peer"),
        QStringLiteral("旧账号"), 1));
    late(std::move(old_result));
    QVERIFY(controller.visibleMessages(QStringLiteral("known")).isEmpty());

    QSignalSpy refresh(&controller,
                       &im::qt::MessageController::sessionRefreshRequested);
    QVERIFY(controller.applyIncoming(Message(
        QStringLiteral("new"), QStringLiteral("unknown"),
        QStringLiteral("peer"), QStringLiteral("未知会话"), 40)));
    QCOMPARE(refresh.count(), 1);
    QVERIFY(sessions.applySessionCreated(Chat(QStringLiteral("unknown"))));
    controller.reconcileSessions();
    QCOMPARE(sessions.sessions().front().sessionId, QStringLiteral("unknown"));
    QCOMPARE(sessions.sessions().front().unreadCount, 1);
} // ignoresLateAccountCallbacksAndReconcilesUnknownSession：验证跨账号迟到隔离与未知会话补偿

} // namespace

QTEST_MAIN(MessageControllerTest)

#include "message_controller_test.moc"
