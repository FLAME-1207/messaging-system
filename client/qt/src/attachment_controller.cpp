#include "im/qt/attachment_controller.h"

#include <QPointer>

#include <utility>

namespace im::qt {

AttachmentController::AttachmentController(AttachmentService* service,
                                           QObject* parent)
    : QObject(parent),
      _service(service) {
} // AttachmentController：保存单文件服务并初始化账号内存缓存

void AttachmentController::start(QString sessionId) {
    ++_generation;
    _session_id = std::move(sessionId);
    _entries.clear();
} // start：切换登录 Session 并清空旧账号附件与回调身份

void AttachmentController::clear() {
    ++_generation;
    _session_id.clear();
    _entries.clear();
} // clear：退出账号时清空正文缓存并作废全部迟到下载

bool AttachmentController::request(QString fileId, qint64 expectedSize) {
    if (_service == nullptr || _session_id.isEmpty() || fileId.isEmpty()
        || expectedSize < -1) {
        return false;
    }
    auto& entry = _entries[fileId];
    if (entry.state == State::Loading) {
        return true;
    }
    if (entry.state == State::Ready
        && (expectedSize < 0 || entry.content.size() == expectedSize)) {
        return true;
    }
    entry.state = State::Loading;
    entry.message = QStringLiteral("正在下载附件…");
    entry.content.clear();
    entry.expectedSize = expectedSize;
    const quint64 generation = _generation;
    const quint64 revision = ++entry.revision;
    QPointer<AttachmentController> guard(this);
    emit attachmentChanged(fileId);
    _service->fetchSingle(
        _session_id, fileId,
        [guard, generation, revision, fileId](FileDownloadResult result) {
            if (guard != nullptr) {
                guard->complete(generation, revision, fileId,
                                std::move(result));
            }
        });
    return true;
} // request：合并同 ID 在途请求并为失败重试建立新的修订号

AttachmentController::State AttachmentController::state(
    const QString& fileId) const {
    const auto entry = _entries.constFind(fileId);
    return entry == _entries.cend() ? State::Idle : entry->state;
} // state：返回指定文件 ID 的当前下载状态

QString AttachmentController::message(const QString& fileId) const {
    const auto entry = _entries.constFind(fileId);
    return entry == _entries.cend() ? QString{} : entry->message;
} // message：返回指定附件的可见下载反馈

bool AttachmentController::hasContent(const QString& fileId) const {
    const auto entry = _entries.constFind(fileId);
    return entry != _entries.cend() && entry->state == State::Ready;
} // hasContent：使用 Ready 状态区分零字节正文和未下载正文

QByteArray AttachmentController::content(const QString& fileId) const {
    const auto entry = _entries.constFind(fileId);
    return entry != _entries.cend() && entry->state == State::Ready
        ? entry->content : QByteArray{};
} // content：返回隐式共享的当前账号附件正文副本

void AttachmentController::complete(quint64 generation,
                                    quint64 revision,
                                    QString fileId,
                                    FileDownloadResult result) {
    auto entry = _entries.find(fileId);
    if (generation != _generation || entry == _entries.end()
        || revision != entry->revision) {
        return;
    }
    if (!result.isOk() || result.fileId != fileId) {
        entry->state = State::Failed;
        entry->message = result.error.message.isEmpty()
            ? QStringLiteral("附件下载失败，请重试") : result.error.message;
        entry->content.clear();
        emit attachmentChanged(fileId);
        return;
    }
    if (entry->expectedSize >= 0
        && result.content.size() != entry->expectedSize) {
        entry->state = State::Failed;
        entry->message = QStringLiteral("附件大小与消息元数据不一致");
        entry->content.clear();
        emit attachmentChanged(fileId);
        return;
    }
    entry->state = State::Ready;
    entry->message = QStringLiteral("附件已下载");
    entry->content = std::move(result.content);
    emit attachmentChanged(fileId);
} // complete：拒绝迟到或错配响应并原子交付已校验正文

} // namespace im::qt
