#include "im/qt/attachment_controller.h"

#include <QSignalSpy>
#include <QTest>

#include <utility>
#include <vector>

namespace {

class FakeAttachmentService final : public im::qt::AttachmentService {
public:
    void fetchSingle(QString sessionId, QString fileId,
                     im::qt::FileDownloadCallback callback) override {
        _sessions.push_back(std::move(sessionId));
        _file_ids.push_back(std::move(fileId));
        _callbacks.push_back(std::move(callback));
    } // fetchSingle：记录附件请求并保留可控完成回调

    std::vector<QString> _sessions;
    std::vector<QString> _file_ids;
    std::vector<im::qt::FileDownloadCallback> _callbacks;
};

im::qt::FileDownloadResult Success(QString fileId, QByteArray content) {
    im::qt::FileDownloadResult result;
    result.fileId = std::move(fileId);
    result.content = std::move(content);
    return result;
} // Success：构造附件控制器测试使用的成功结果

im::qt::FileDownloadResult Failure(QString message) {
    im::qt::FileDownloadResult result;
    result.error.code = im::qt::ClientErrorCode::Network;
    result.error.message = std::move(message);
    return result;
} // Failure：构造附件控制器测试使用的网络失败结果

class AttachmentControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void deduplicatesInFlightAndCachesZeroByteContent();
    void retriesFailureAndRejectsSizeMismatch();
    void ignoresLateCallbackAfterAccountSwitch();
};

void AttachmentControllerTest::deduplicatesInFlightAndCachesZeroByteContent() {
    FakeAttachmentService service;
    im::qt::AttachmentController controller(&service);
    QSignalSpy changed(&controller,
                       &im::qt::AttachmentController::attachmentChanged);
    controller.start(QStringLiteral("sid"));

    QVERIFY(controller.request(QStringLiteral("empty"), 0));
    QVERIFY(controller.request(QStringLiteral("empty"), 0));
    QCOMPARE(service._callbacks.size(), 1U);
    QCOMPARE(controller.state(QStringLiteral("empty")),
             im::qt::AttachmentController::State::Loading);
    auto callback = std::move(service._callbacks.front());
    callback(Success(QStringLiteral("empty"), {}));

    QCOMPARE(controller.state(QStringLiteral("empty")),
             im::qt::AttachmentController::State::Ready);
    QVERIFY(controller.hasContent(QStringLiteral("empty")));
    QVERIFY(controller.content(QStringLiteral("empty")).isEmpty());
    QVERIFY(controller.request(QStringLiteral("empty"), 0));
    QCOMPARE(service._callbacks.size(), 1U);
    QCOMPARE(changed.count(), 2);
} // deduplicatesInFlightAndCachesZeroByteContent：验证同 ID 在途去重及零字节 Ready 缓存

void AttachmentControllerTest::retriesFailureAndRejectsSizeMismatch() {
    FakeAttachmentService service;
    im::qt::AttachmentController controller(&service);
    controller.start(QStringLiteral("sid"));

    QVERIFY(controller.request(QStringLiteral("file"), 3));
    service._callbacks.at(0)(Failure(QStringLiteral("暂时不可用")));
    QCOMPARE(controller.state(QStringLiteral("file")),
             im::qt::AttachmentController::State::Failed);
    QCOMPARE(controller.message(QStringLiteral("file")),
             QStringLiteral("暂时不可用"));

    QVERIFY(controller.request(QStringLiteral("file"), 3));
    QCOMPARE(service._callbacks.size(), 2U);
    service._callbacks.at(1)(
        Success(QStringLiteral("file"), QByteArrayLiteral("xx")));
    QCOMPARE(controller.state(QStringLiteral("file")),
             im::qt::AttachmentController::State::Failed);
    QVERIFY(controller.message(QStringLiteral("file")).contains(
        QStringLiteral("大小")));

    QVERIFY(controller.request(QStringLiteral("file"), 3));
    service._callbacks.at(2)(
        Success(QStringLiteral("file"), QByteArrayLiteral("abc")));
    QCOMPARE(controller.state(QStringLiteral("file")),
             im::qt::AttachmentController::State::Ready);
    QCOMPARE(controller.content(QStringLiteral("file")),
             QByteArrayLiteral("abc"));
} // retriesFailureAndRejectsSizeMismatch：验证失败可重试、大小校验及最终缓存成功

void AttachmentControllerTest::ignoresLateCallbackAfterAccountSwitch() {
    FakeAttachmentService service;
    im::qt::AttachmentController controller(&service);
    controller.start(QStringLiteral("old"));
    QVERIFY(controller.request(QStringLiteral("file")));
    auto late = std::move(service._callbacks.front());

    controller.start(QStringLiteral("new"));
    late(Success(QStringLiteral("file"), QByteArrayLiteral("old-data")));

    QCOMPARE(controller.state(QStringLiteral("file")),
             im::qt::AttachmentController::State::Idle);
    QVERIFY(!controller.hasContent(QStringLiteral("file")));
} // ignoresLateCallbackAfterAccountSwitch：验证旧账号迟到下载不能污染新账号缓存

} // namespace

QTEST_APPLESS_MAIN(AttachmentControllerTest)

#include "attachment_controller_test.moc"
