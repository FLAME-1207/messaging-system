#include "im/qt/message_history_controller.h"

#include <QDateTime>
#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeMessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString, int,
                     im::qt::RecentMessagesCallback) override {
    } // fetchRecent：历史控制器测试不读取最近消息

    void fetchHistory(QString sessionId, QString chatSessionId,
                      qint64 startTime, qint64 endTime,
                      im::qt::MessageQueryCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _chats.push_back(std::move(chatSessionId));
        _starts.push_back(startTime);
        _ends.push_back(endTime);
        _callbacks.push_back(std::move(callback));
    } // fetchHistory：记录自然小时转换后的边界并保留可乱序完成的回调

    void searchMessages(QString sessionId, QString chatSessionId,
                        QString keyword,
                        im::qt::MessageQueryCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _chats.push_back(std::move(chatSessionId));
        _keywords.push_back(std::move(keyword));
        _callbacks.push_back(std::move(callback));
    } // searchMessages：记录关键词并保留可乱序完成的回调

    void sendText(QString, QString, QString,
                  im::qt::SendTextCallback) override {
    } // sendText：历史控制器测试不发送文字消息
    void sendImage(QString, QString, QByteArray,
                   im::qt::SendTextCallback) override {
    } // sendImage：历史控制器测试不发送图片消息
    void sendFile(QString, QString, QString, QByteArray,
                  im::qt::SendTextCallback) override {
    } // sendFile：历史控制器测试不发送文件消息
    void sendSpeech(QString, QString, QByteArray,
                    im::qt::SendTextCallback) override {
    } // sendSpeech：历史控制器测试不发送语音消息

    void complete(std::size_t index, im::qt::MessageQueryResult result) {
        auto callback = std::move(_callbacks.at(index));
        callback(std::move(result));
    } // complete：按索引完成查询以模拟响应乱序

    std::vector<QString> _sessions;
    std::vector<QString> _chats;
    std::vector<QString> _keywords;
    std::vector<qint64> _starts;
    std::vector<qint64> _ends;
    std::vector<im::qt::MessageQueryCallback> _callbacks;
};

im::qt::ChatMessage Message(QString id, QString chat,
                            im::qt::ChatMessageKind kind =
                                im::qt::ChatMessageKind::Text) {
    im::qt::ChatMessage message;
    message.messageId = std::move(id);
    message.sessionId = std::move(chat);
    message.timestamp = 100;
    message.senderId = QStringLiteral("peer");
    message.senderName = QStringLiteral("Alice");
    message.kind = kind;
    message.text = QStringLiteral("正文");
    return message;
} // Message：构造历史控制器使用的完整消息快照

class MessageHistoryControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void normalizesNaturalHourClosedInterval();
    void rejectsInvalidInputsAndShowsEmptyFailure();
    void latestQueryWinsAndReleaseRejectsLateResponse();
    void clearsAcrossAccountSwitch();
    void keepsLargeHistorySnapshotWithoutReordering();
};

void MessageHistoryControllerTest::normalizesNaturalHourClosedInterval() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    QVERIFY(controller.bindSession(QStringLiteral("chat"),
                                   QStringLiteral("会话")));
    const QDateTime selected(QDate(2026, 9, 13), QTime(15, 37, 42),
                             QTimeZone::UTC);
    QVERIFY(controller.searchHours(selected, selected));

    QCOMPARE(service._starts.size(), 1U);
    QCOMPARE(service._ends.size(), 1U);
    QCOMPARE(service._ends.front() - service._starts.front(), 3599);
    QCOMPARE(QDateTime::fromSecsSinceEpoch(
                 service._starts.front(), QTimeZone::UTC).time(),
             QTime(15, 0, 0));
    QCOMPARE(QDateTime::fromSecsSinceEpoch(
                 service._ends.front(), QTimeZone::UTC).time(),
             QTime(15, 59, 59));
} // normalizesNaturalHourClosedInterval：验证同一小时被转换成首秒到末秒的合法闭区间

void MessageHistoryControllerTest::rejectsInvalidInputsAndShowsEmptyFailure() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    QVERIFY(controller.bindSession(QStringLiteral("chat"),
                                   QStringLiteral("会话")));
    QVERIFY(!controller.searchKeyword(QStringLiteral("   ")));
    QCOMPARE(controller.state(),
             im::qt::MessageHistoryController::State::Failed);
    QVERIFY(service._callbacks.empty());
    QVERIFY(!controller.canRetry());

    const QDateTime later(QDate(2026, 9, 13), QTime(16, 0), QTimeZone::UTC);
    const QDateTime earlier(QDate(2026, 9, 13), QTime(15, 0), QTimeZone::UTC);
    QVERIFY(!controller.searchHours(later, earlier));
    QVERIFY(service._callbacks.empty());

    QVERIFY(controller.searchKeyword(QStringLiteral("none")));
    service.complete(0, {});
    QCOMPARE(controller.state(),
             im::qt::MessageHistoryController::State::Empty);
    QCOMPARE(controller.stateMessage(), QStringLiteral("没有找到消息"));

    QVERIFY(controller.retry());
    im::qt::MessageQueryResult failed;
    failed.error.code = im::qt::ClientErrorCode::Network;
    failed.error.message = QStringLiteral("搜索服务不可用");
    service.complete(1, std::move(failed));
    QCOMPARE(controller.state(),
             im::qt::MessageHistoryController::State::Failed);
    QCOMPARE(controller.stateMessage(), QStringLiteral("搜索服务不可用"));
    QVERIFY(controller.canRetry());
} // rejectsInvalidInputsAndShowsEmptyFailure：验证空词、反转、空结果、重试和服务失败状态

void MessageHistoryControllerTest::latestQueryWinsAndReleaseRejectsLateResponse() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    QVERIFY(controller.bindSession(QStringLiteral("chat"),
                                   QStringLiteral("会话")));
    QVERIFY(controller.searchKeyword(QStringLiteral("old")));
    QVERIFY(controller.searchKeyword(QStringLiteral("new")));
    im::qt::MessageQueryResult newest;
    newest.messages.push_back(Message(QStringLiteral("new"),
                                      QStringLiteral("chat")));
    service.complete(1, std::move(newest));
    im::qt::MessageQueryResult oldest;
    oldest.messages.push_back(Message(QStringLiteral("old"),
                                      QStringLiteral("chat")));
    service.complete(0, std::move(oldest));
    QCOMPARE(controller.messages().size(), 1);
    QCOMPARE(controller.messages().front().messageId, QStringLiteral("new"));

    QVERIFY(controller.searchKeyword(QStringLiteral("late")));
    controller.releaseSession(QStringLiteral("chat"));
    im::qt::MessageQueryResult late;
    late.messages.push_back(Message(QStringLiteral("late"),
                                    QStringLiteral("chat")));
    service.complete(2, std::move(late));
    QVERIFY(controller.messages().isEmpty());
    QVERIFY(controller.chatSessionId().isEmpty());
} // latestQueryWinsAndReleaseRejectsLateResponse：验证旧搜索和窗口关闭后的回调都不能污染结果

void MessageHistoryControllerTest::clearsAcrossAccountSwitch() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("old-account"));
    controller.setCurrentUserId(QStringLiteral("old-user"));
    QVERIFY(controller.bindSession(QStringLiteral("chat"),
                                   QStringLiteral("会话")));
    QVERIFY(controller.searchKeyword(QStringLiteral("old")));
    controller.start(QStringLiteral("new-account"));
    controller.setCurrentUserId(QStringLiteral("new-user"));
    im::qt::MessageQueryResult late;
    late.messages.push_back(Message(QStringLiteral("old"),
                                    QStringLiteral("chat")));
    service.complete(0, std::move(late));
    QVERIFY(controller.messages().isEmpty());
    QVERIFY(controller.chatSessionId().isEmpty());
    QCOMPARE(controller.currentUserId(), QStringLiteral("new-user"));
} // clearsAcrossAccountSwitch：验证账号切换清空绑定且拒绝旧账号迟到结果

void MessageHistoryControllerTest::keepsLargeHistorySnapshotWithoutReordering() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    QVERIFY(controller.bindSession(QStringLiteral("chat"),
                                   QStringLiteral("会话")));
    const QDateTime start(QDate(2026, 9, 1), QTime(0, 0), QTimeZone::UTC);
    QVERIFY(controller.searchHours(start, start.addDays(7)));
    im::qt::MessageQueryResult result;
    result.messages.reserve(1000);
    for (int index = 0; index < 1000; ++index) {
        auto message = Message(QString::number(index),
                               QStringLiteral("chat"));
        message.timestamp = index + 1;
        result.messages.push_back(std::move(message));
    }
    service.complete(0, std::move(result));

    QCOMPARE(controller.state(),
             im::qt::MessageHistoryController::State::Ready);
    QCOMPARE(controller.messages().size(), 1000);
    QCOMPARE(controller.messages().front().messageId, QStringLiteral("0"));
    QCOMPARE(controller.messages().back().messageId, QStringLiteral("999"));
} // keepsLargeHistorySnapshotWithoutReordering：验证千条历史结果完整保留服务端顺序且不伪造分页

} // namespace

QTEST_MAIN(MessageHistoryControllerTest)

#include "message_history_controller_test.moc"
