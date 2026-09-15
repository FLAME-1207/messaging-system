#include "im/qt/message_history_controller.h"
#include "im/qt/message_history_dialog.h"
#include "im/qt/message_list_model.h"

#include <QApplication>
#include <QDateTimeEdit>
#include <QFile>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QRadioButton>
#include <QTest>

#include <utility>

namespace {

class FakeMessageService final : public im::qt::MessageService {
public:
    void fetchRecent(QString, QString, int,
                     im::qt::RecentMessagesCallback) override {
    } // fetchRecent：历史窗口测试不加载最近消息

    void fetchHistory(QString, QString, qint64 startTime, qint64 endTime,
                      im::qt::MessageQueryCallback callback) override {
        _start = startTime;
        _end = endTime;
        _callback = std::move(callback);
    } // fetchHistory：记录窗口提交的自然小时边界并保留回调

    void searchMessages(QString, QString, QString keyword,
                        im::qt::MessageQueryCallback callback) override {
        _keyword = std::move(keyword);
        _callback = std::move(callback);
    } // searchMessages：记录窗口提交的关键词并保留回调

    void sendText(QString, QString, QString,
                  im::qt::SendTextCallback) override {
    } // sendText：历史窗口测试不发送文字消息
    void sendImage(QString, QString, QByteArray,
                   im::qt::SendTextCallback) override {
    } // sendImage：历史窗口测试不发送图片消息
    void sendFile(QString, QString, QString, QByteArray,
                  im::qt::SendTextCallback) override {
    } // sendFile：历史窗口测试不发送文件消息
    void sendSpeech(QString, QString, QByteArray,
                    im::qt::SendTextCallback) override {
    } // sendSpeech：历史窗口测试不发送语音消息

    QString _keyword;
    qint64 _start = 0;
    qint64 _end = 0;
    im::qt::MessageQueryCallback _callback;
};

im::qt::ChatMessage ImageMessage() {
    im::qt::ChatMessage message;
    message.messageId = QStringLiteral("image");
    message.sessionId = QStringLiteral("chat");
    message.timestamp = 100;
    message.senderId = QStringLiteral("peer");
    message.senderName = QStringLiteral("Alice");
    message.kind = im::qt::ChatMessageKind::Image;
    return message;
} // ImageMessage：构造只显示类型占位且不下载正文的历史图片消息

class MessageHistoryUiTest final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void opensNonModalAndSubmitsBothModes();
    void showsIndependentPlaceholderAndFailureState();
    void closesWhenAccountChanges();
};

void MessageHistoryUiTest::initTestCase() {
    QFile style_file(QStringLiteral(":/styles/app.qss"));
    QVERIFY(style_file.open(QIODevice::ReadOnly | QIODevice::Text));
    qApp->setStyleSheet(QString::fromUtf8(style_file.readAll()));
} // initTestCase：加载正式样式以验证历史窗口实际对象树与配色

void MessageHistoryUiTest::opensNonModalAndSubmitsBothModes() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    im::qt::MessageHistoryDialog dialog(
        &controller, QStringLiteral("chat"), QStringLiteral("课程群"));
    dialog.show();
    QCoreApplication::processEvents();

    QVERIFY(!dialog.isModal());
    QCOMPARE(dialog.windowModality(), Qt::NonModal);
    QCOMPARE(dialog.boundChatSessionId(), QStringLiteral("chat"));
    auto* keyword = dialog.findChild<QLineEdit*>(
        QStringLiteral("historyKeywordEdit"));
    auto* query = dialog.findChild<QPushButton*>(
        QStringLiteral("messageHistoryQueryButton"));
    auto* hour_mode = dialog.findChild<QRadioButton*>(
        QStringLiteral("historyHourMode"));
    auto* start = dialog.findChild<QDateTimeEdit*>(
        QStringLiteral("historyStartHourEdit"));
    auto* end = dialog.findChild<QDateTimeEdit*>(
        QStringLiteral("historyEndHourEdit"));
    QVERIFY(keyword != nullptr);
    QVERIFY(query != nullptr);
    QVERIFY(hour_mode != nullptr);
    QVERIFY(start != nullptr);
    QVERIFY(end != nullptr);

    keyword->setText(QStringLiteral("  微服务  "));
    QTest::mouseClick(query, Qt::LeftButton);
    QCOMPARE(service._keyword, QStringLiteral("微服务"));

    im::qt::MessageQueryResult keyword_result;
    service._callback(std::move(keyword_result));
    QTest::mouseClick(hour_mode, Qt::LeftButton);
    const QDateTime same_hour(QDate(2026, 9, 13), QTime(20, 42));
    start->setDateTime(same_hour);
    end->setDateTime(same_hour);
    QTest::mouseClick(query, Qt::LeftButton);
    QCOMPARE(service._end - service._start, 3599);
} // opensNonModalAndSubmitsBothModes：验证非模态窗口、关键词规范化和同一自然小时提交

void MessageHistoryUiTest::showsIndependentPlaceholderAndFailureState() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("sid"));
    controller.setCurrentUserId(QStringLiteral("self"));
    im::qt::MessageHistoryDialog dialog(
        &controller, QStringLiteral("chat"), QStringLiteral("课程群"));
    dialog.show();
    QCoreApplication::processEvents();
    auto* keyword = dialog.findChild<QLineEdit*>(
        QStringLiteral("historyKeywordEdit"));
    auto* query = dialog.findChild<QPushButton*>(
        QStringLiteral("messageHistoryQueryButton"));
    auto* view = dialog.findChild<QListView*>(
        QStringLiteral("messageHistoryResult"));
    auto* retry = dialog.findChild<QPushButton*>(
        QStringLiteral("messageHistoryRetryButton"));
    QVERIFY(keyword != nullptr);
    QVERIFY(query != nullptr);
    QVERIFY(view != nullptr);
    QVERIFY(retry != nullptr);
    auto* model = qobject_cast<im::qt::MessageListModel*>(view->model());
    QVERIFY(model != nullptr);

    keyword->setText(QStringLiteral("图片"));
    query->click();
    im::qt::MessageQueryResult result;
    result.messages.push_back(ImageMessage());
    service._callback(std::move(result));
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->data(model->index(0), im::qt::MessageListModel::TextRole)
                 .toString(),
             QStringLiteral("[图片]"));

    keyword->setText(QStringLiteral("失败"));
    query->click();
    im::qt::MessageQueryResult failed;
    failed.error.code = im::qt::ClientErrorCode::Network;
    failed.error.message = QStringLiteral("服务不可用");
    service._callback(std::move(failed));
    QVERIFY(retry->isVisible());
    QCOMPARE(model->rowCount(), 0);
} // showsIndependentPlaceholderAndFailureState：验证非文字占位、失败清空和独立重试入口

void MessageHistoryUiTest::closesWhenAccountChanges() {
    FakeMessageService service;
    im::qt::MessageHistoryController controller(&service);
    controller.start(QStringLiteral("old-session"));
    im::qt::MessageHistoryDialog dialog(
        &controller, QStringLiteral("chat"), QStringLiteral("旧会话"));
    dialog.show();
    QCoreApplication::processEvents();
    QVERIFY(dialog.isVisible());

    controller.start(QStringLiteral("new-session"));
    QCoreApplication::processEvents();
    QVERIFY(!dialog.isVisible());
} // closesWhenAccountChanges：验证账号代际变化时旧会话历史窗口自动关闭

} // namespace

QTEST_MAIN(MessageHistoryUiTest)

#include "message_history_ui_test.moc"
