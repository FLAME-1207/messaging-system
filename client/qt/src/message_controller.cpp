#include "im/qt/message_controller.h"

#include "im/qt/attachment_policy.h"
#include "im/qt/session_controller.h"
#include "im/qt/voice_policy.h"

#include <QCryptographicHash>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace im::qt {

MessageController::MessageController(MessageService* service,
                                     SessionController* sessionController,
                                     QList<int> syncRetryDelays,
                                     QObject* parent)
    : QObject(parent),
      _service(service),
      _session_controller(sessionController),
      _sync_retry_delays(std::move(syncRetryDelays)) {
} // MessageController：保存消息服务、会话状态入口与有界同步节奏

const QString& MessageController::selectedSessionId() const {
    return _selected_session_id;
} // selectedSessionId：返回当前聊天工作区选中的稳定会话 ID

MessageController::LoadState MessageController::loadState(
    const QString& sessionId) const {
    const auto entry = _entries.constFind(sessionId);
    return entry == _entries.cend() ? LoadState::Idle : entry->loadState;
} // loadState：返回指定会话最近消息的加载状态

QString MessageController::loadMessage(const QString& sessionId) const {
    const auto entry = _entries.constFind(sessionId);
    return entry == _entries.cend() ? QString{} : entry->loadMessage;
} // loadMessage：返回指定会话最近消息的加载反馈

QList<ChatMessage> MessageController::visibleMessages(
    const QString& sessionId) const {
    QList<ChatMessage> visible;
    const auto entry = _entries.constFind(sessionId);
    if (entry == _entries.cend()) {
        return visible;
    }
    for (const auto& message : entry->messages) {
        if (message.isVisible()) {
            visible.push_back(message);
        }
    }
    return visible;
} // visibleMessages：返回 Qt-14 可渲染的四类权威消息

MessageController::SendState MessageController::sendState(
    const QString& sessionId) const {
    const auto entry = _entries.constFind(sessionId);
    return entry == _entries.cend() ? SendState::Idle : entry->sendState;
} // sendState：返回指定会话独立的发送状态

QString MessageController::sendMessage(const QString& sessionId) const {
    const auto entry = _entries.constFind(sessionId);
    return entry == _entries.cend() ? QString{} : entry->sendMessage;
} // sendMessage：返回指定会话的发送与同步反馈

bool MessageController::canSend(const QString& sessionId) const {
    if (_service == nullptr || _session_id.isEmpty()
        || _current_user_id.isEmpty() || sessionId.isEmpty()
        || _session_controller == nullptr
        || !_session_controller->hasSession(sessionId)) {
        return false;
    }
    const auto state = sendState(sessionId);
    return state != SendState::Submitting && state != SendState::Syncing;
} // canSend：按账号、会话和单会话串行状态判断是否可提交消息

bool MessageController::hasPendingSend() const {
    for (auto entry = _entries.cbegin(); entry != _entries.cend(); ++entry) {
        if (entry->sendState == SendState::Submitting
            || entry->sendState == SendState::Syncing
            || entry->sendState == SendState::Waiting) {
            return true;
        }
    }
    return false;
} // hasPendingSend：判断任一会话是否仍在提交或等待权威消息同步

void MessageController::start(const QString& sessionId) {
    clear();
    _session_id = sessionId;
} // start：切换账号代际并保存消息请求所需 Session

void MessageController::setCurrentUserId(QString userId) {
    _current_user_id = std::move(userId);
    if (!_selected_session_id.isEmpty()) {
        emit messagesChanged(_selected_session_id);
        emit sendStateChanged(_selected_session_id);
    }
} // setCurrentUserId：保存权威本人 ID 以识别发送同步结果和气泡方向

void MessageController::clear() {
    ++_generation;
    _session_id.clear();
    _current_user_id.clear();
    _selected_session_id.clear();
    _event_revision = 0;
    _entries.clear();
} // clear：作废旧账号回调与定时任务并清空全部消息状态

void MessageController::selectSession(const QString& sessionId) {
    if (_session_controller == nullptr
        || !_session_controller->hasSession(sessionId)) {
        _selected_session_id.clear();
        return;
    }
    _selected_session_id = sessionId;
    auto& entry = _entries[sessionId];
    if (entry.loadState == LoadState::Idle) {
        requestRecent(sessionId, true);
    } else {
        emit messagesChanged(sessionId);
        emit sendStateChanged(sessionId);
    }
} // selectSession：切换稳定会话并按需首次加载最近消息

void MessageController::refreshRecent(const QString& sessionId) {
    if (_session_id.isEmpty() || sessionId.isEmpty()) {
        return;
    }
    const auto entry = _entries.constFind(sessionId);
    const quint64 send_revision = entry == _entries.cend()
        ? 0 : entry->sendRevision;
    requestRecent(sessionId, true, send_revision, false);
} // refreshRecent：人工刷新指定会话的最近 50 条权威消息

bool MessageController::sendText(const QString& sessionId, QString text) {
    if (!canSend(sessionId) || text.trimmed().isEmpty()) {
        return false;
    }
    auto& entry = _entries[sessionId];
    beginPending(&entry, ChatMessageKind::Text, text, {}, {});
    const quint64 generation = _generation;
    const quint64 revision = ++entry.sendRevision;
    emit sendStateChanged(sessionId);
    _service->sendText(
        _session_id, sessionId, std::move(text),
        [this, generation, revision, sessionId](SendTextResult result) {
            completeSend(generation, revision, sessionId, std::move(result));
        });
    return true;
} // sendText：按会话串行提交非空文字并保留权威同步基线

bool MessageController::sendImage(const QString& sessionId,
                                  QByteArray content) {
    if (!canSend(sessionId) || content.isEmpty()
        || content.size() > kMaximumImageBytes) {
        return false;
    }
    auto& entry = _entries[sessionId];
    beginPending(&entry, ChatMessageKind::Image, {}, {}, content);
    const quint64 generation = _generation;
    const quint64 revision = ++entry.sendRevision;
    emit sendStateChanged(sessionId);
    _service->sendImage(
        _session_id, sessionId, std::move(content),
        [this, generation, revision, sessionId](SendTextResult result) {
            completeSend(generation, revision, sessionId, std::move(result));
        });
    return true;
} // sendImage：按单会话串行规则提交已预检图片并保存内容摘要基线

bool MessageController::sendFile(const QString& sessionId,
                                 QString fileName,
                                 QByteArray content) {
    if (!canSend(sessionId) || fileName.isEmpty()
        || fileName.size() > kMaximumAttachmentFileNameLength
        || content.size() > kMaximumFileBytes) {
        return false;
    }
    auto& entry = _entries[sessionId];
    beginPending(&entry, ChatMessageKind::File, {}, fileName, content);
    const quint64 generation = _generation;
    const quint64 revision = ++entry.sendRevision;
    emit sendStateChanged(sessionId);
    _service->sendFile(
        _session_id, sessionId, std::move(fileName), std::move(content),
        [this, generation, revision, sessionId](SendTextResult result) {
            completeSend(generation, revision, sessionId, std::move(result));
        });
    return true;
} // sendFile：允许零字节文件并按名称、大小与摘要建立权威同步条件

bool MessageController::sendSpeech(const QString& sessionId,
                                   QByteArray content) {
    if (!canSend(sessionId) || !validateVoiceContent(content)) {
        return false;
    }
    auto& entry = _entries[sessionId];
    beginPending(&entry, ChatMessageKind::Speech, {}, {}, content);
    const quint64 generation = _generation;
    const quint64 revision = ++entry.sendRevision;
    emit sendStateChanged(sessionId);
    _service->sendSpeech(
        _session_id, sessionId, std::move(content),
        [this, generation, revision, sessionId](SendTextResult result) {
            completeSend(generation, revision, sessionId, std::move(result));
        });
    return true;
} // sendSpeech：提交合法固定 PCM 并以正文摘要等待权威语音消息

bool MessageController::applyIncoming(ChatMessage message) {
    if (_session_id.isEmpty() || message.messageId.isEmpty()
        || message.sessionId.isEmpty()) {
        return false;
    }
    const QString session_id = message.sessionId;
    auto& entry = _entries[session_id];
    if (!insertUnique(&entry.messages, message)) {
        return true;
    }
    const quint64 revision = ++_event_revision;
    entry.eventOverlays.insert(
        message.messageId, MessageOverlay{message, revision});
    sortMessages(&entry.messages);
    const bool known = _session_controller != nullptr
        && _session_controller->hasSession(session_id);
    if (!known) {
        ++entry.unknownUnread;
        emit sessionRefreshRequested();
    } else {
        const bool inactive = session_id != _selected_session_id;
        _session_controller->applyMessageActivity(
            session_id, message.messageId, message.previewText(),
            message.timestamp, inactive ? 1 : 0);
    }
    emit messagesChanged(session_id);
    return true;
} // applyIncoming：按消息 ID 去重通知并更新消息、未读和会话活动

void MessageController::markVisible(const QString& sessionId) {
    if (sessionId != _selected_session_id
        || loadState(sessionId) != LoadState::Ready
        || _session_controller == nullptr) {
        return;
    }
    _session_controller->clearUnread(sessionId);
} // markVisible：仅在最近消息成功交付当前界面后清零未读

void MessageController::reconcileSessions() {
    if (_session_controller == nullptr) {
        return;
    }
    for (auto iterator = _entries.begin(); iterator != _entries.end(); ++iterator) {
        if (iterator->unknownUnread <= 0
            || !_session_controller->hasSession(iterator.key())) {
            continue;
        }
        const auto* latest = latestMessage(iterator->messages);
        const int unread = iterator->unknownUnread;
        iterator->unknownUnread = 0;
        if (latest != nullptr) {
            const bool inactive = iterator.key() != _selected_session_id;
            _session_controller->applyMessageActivity(
                iterator.key(), latest->messageId, latest->previewText(),
                latest->timestamp, inactive ? unread : 0);
        }
    }
} // reconcileSessions：会话快照补齐后把未知会话通知落入摘要与未读状态

void MessageController::requestRecent(const QString& sessionId,
                                      bool showLoading,
                                      quint64 sendRevision,
                                      bool continueSync) {
    if (_service == nullptr || _session_id.isEmpty() || sessionId.isEmpty()) {
        return;
    }
    auto& entry = _entries[sessionId];
    if (showLoading) {
        entry.loadState = LoadState::Loading;
        entry.loadMessage = QStringLiteral("正在加载最近消息…");
        emit messagesChanged(sessionId);
    }
    const quint64 generation = _generation;
    const quint64 revision = ++entry.fetchRevision;
    const quint64 baseline_revision = _event_revision;
    _service->fetchRecent(
        _session_id, sessionId, 50,
        [this, generation, revision, baseline_revision, sessionId,
         sendRevision, continueSync](RecentMessagesResult result) {
            completeRecent(generation, revision, baseline_revision, sessionId,
                           sendRevision, continueSync, std::move(result));
        });
} // requestRecent：发出带账号、请求和事件基线的最近消息请求

void MessageController::completeRecent(
    quint64 generation,
    quint64 fetchRevision,
    quint64 baselineRevision,
    QString sessionId,
    quint64 sendRevision,
    bool continueSync,
    RecentMessagesResult result) {
    auto iterator = _entries.find(sessionId);
    if (generation != _generation || iterator == _entries.end()
        || fetchRevision != iterator->fetchRevision) {
        return;
    }
    if (!result.isOk()) {
        iterator->loadState = LoadState::Failed;
        iterator->loadMessage = result.error.message.isEmpty()
            ? QStringLiteral("最近消息加载失败") : result.error.message;
        emit messagesChanged(sessionId);
        if (continueSync && sendRevision == iterator->sendRevision) {
            scheduleNextSync(sessionId, sendRevision);
        }
        return;
    }
    QList<ChatMessage> merged = std::move(result.messages);
    for (auto overlay = iterator->eventOverlays.begin();
         overlay != iterator->eventOverlays.end();) {
        const bool present = std::any_of(
            merged.cbegin(), merged.cend(), [&overlay](const auto& message) {
                return message.messageId == overlay.key();
            });
        if (present || overlay->revision <= baselineRevision) {
            overlay = iterator->eventOverlays.erase(overlay);
        } else {
            const bool inserted = insertUnique(&merged, overlay->message);
            Q_UNUSED(inserted);
            ++overlay;
        }
    }
    sortMessages(&merged);
    iterator->messages = std::move(merged);
    iterator->loadState = LoadState::Ready;
    iterator->loadMessage = iterator->messages.isEmpty()
        ? QStringLiteral("暂无消息")
        : QStringLiteral("最近 %1 条消息").arg(iterator->messages.size());
    emit messagesChanged(sessionId);

    if (sendRevision != 0 && sendRevision == iterator->sendRevision
        && (iterator->sendState == SendState::Syncing
            || iterator->sendState == SendState::Waiting)) {
        if (containsPendingAuthoritative(*iterator)) {
            iterator->sendState = SendState::Synced;
            iterator->sendMessage = QStringLiteral("消息已同步");
            iterator->pendingText.clear();
            iterator->pendingFileName.clear();
            iterator->pendingFileSize = -1;
            iterator->pendingDigest.clear();
            iterator->pendingBaselineIds.clear();
            emit sendStateChanged(sessionId);
        } else if (continueSync) {
            scheduleNextSync(sessionId, sendRevision);
        }
    }
} // completeRecent：忽略迟到快照，以快照为基底合并新通知并推进发送同步

void MessageController::completeSend(quint64 generation,
                                     quint64 sendRevision,
                                     QString sessionId,
                                     SendTextResult result) {
    auto iterator = _entries.find(sessionId);
    if (generation != _generation || iterator == _entries.end()
        || sendRevision != iterator->sendRevision) {
        return;
    }
    if (!result.isOk()) {
        iterator->sendState = SendState::Failed;
        iterator->sendMessage = result.error.message.isEmpty()
            ? QStringLiteral("消息发送失败，草稿已保留")
            : result.error.message;
        emit sendStateChanged(sessionId);
        return;
    }
    iterator->sendState = SendState::Syncing;
    iterator->sendMessage = QStringLiteral("已提交，正在同步…");
    if (iterator->pendingKind == ChatMessageKind::Text) {
        emit draftAccepted(sessionId, iterator->pendingText);
    } else if (iterator->pendingKind == ChatMessageKind::Speech) {
        emit speechDraftAccepted(sessionId);
    }
    emit sendStateChanged(sessionId);
    scheduleNextSync(sessionId, sendRevision);
} // completeSend：HTTP 成功后进入有界权威同步，失败时保留草稿

void MessageController::scheduleNextSync(const QString& sessionId,
                                         quint64 sendRevision) {
    auto iterator = _entries.find(sessionId);
    if (iterator == _entries.end() || sendRevision != iterator->sendRevision) {
        return;
    }
    if (iterator->nextSyncAttempt >= _sync_retry_delays.size()) {
        iterator->sendState = SendState::Waiting;
        iterator->sendMessage = QStringLiteral("已提交，等待同步；可手动刷新");
        emit sendStateChanged(sessionId);
        return;
    }
    const int delay = std::max(0, _sync_retry_delays.at(
        iterator->nextSyncAttempt++));
    const quint64 generation = _generation;
    QTimer::singleShot(delay, this, [this, generation, sessionId, sendRevision]() {
        const auto current = _entries.constFind(sessionId);
        if (generation == _generation && current != _entries.cend()
            && current->sendRevision == sendRevision
            && current->sendState == SendState::Syncing) {
            requestRecent(sessionId, false, sendRevision, true);
        }
    });
} // scheduleNextSync：按有限退避次数安排服务端权威消息轮询

bool MessageController::containsPendingAuthoritative(
    const SessionEntry& entry) const {
    return std::any_of(
        entry.messages.cbegin(), entry.messages.cend(),
        [this, &entry](const auto& message) {
            if (entry.pendingBaselineIds.contains(message.messageId)
                || message.senderId != _current_user_id
                || message.kind != entry.pendingKind) {
                return false;
            }
            if (entry.pendingKind == ChatMessageKind::Text) {
                return message.text == entry.pendingText;
            }
            if (!message.hasAttachmentContent
                || digest(message.attachmentContent) != entry.pendingDigest) {
                return false;
            }
            return entry.pendingKind != ChatMessageKind::File
                || (message.fileName == entry.pendingFileName
                    && message.fileSize == entry.pendingFileSize);
        });
} // containsPendingAuthoritative：按新 ID、本人、类型、摘要和文件元数据匹配权威结果

void MessageController::beginPending(SessionEntry* entry,
                                     ChatMessageKind kind,
                                     QString text,
                                     QString fileName,
                                     const QByteArray& content) {
    if (entry == nullptr) {
        return;
    }
    entry->sendState = SendState::Submitting;
    entry->sendMessage = QStringLiteral("正在提交…");
    entry->pendingKind = kind;
    entry->pendingText = std::move(text);
    entry->pendingFileName = std::move(fileName);
    entry->pendingFileSize = kind == ChatMessageKind::File
        ? content.size() : -1;
    entry->pendingDigest = kind == ChatMessageKind::Text
        ? QByteArray{} : digest(content);
    entry->pendingBaselineIds.clear();
    for (const auto& message : entry->messages) {
        entry->pendingBaselineIds.insert(message.messageId);
    }
    entry->nextSyncAttempt = 0;
} // beginPending：统一初始化文字、图片、文件或语音的提交与回查描述

QByteArray MessageController::digest(const QByteArray& content) {
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256);
} // digest：计算附件正文 SHA-256 以匹配异步持久化后的权威消息

bool MessageController::insertUnique(QList<ChatMessage>* messages,
                                     ChatMessage message) {
    if (messages == nullptr || std::any_of(
            messages->cbegin(), messages->cend(), [&message](const auto& item) {
                return item.messageId == message.messageId;
            })) {
        return false;
    }
    messages->push_back(std::move(message));
    return true;
} // insertUnique：仅按稳定消息 ID 插入尚未见过的权威消息

void MessageController::sortMessages(QList<ChatMessage>* messages) {
    if (messages == nullptr) {
        return;
    }
    std::sort(messages->begin(), messages->end(),
              [](const auto& left, const auto& right) {
                  return left.timestamp != right.timestamp
                      ? left.timestamp < right.timestamp
                      : left.messageId < right.messageId;
              });
} // sortMessages：按时间戳和消息 ID 稳定排列消息

const ChatMessage* MessageController::latestMessage(
    const QList<ChatMessage>& messages) {
    return messages.isEmpty() ? nullptr : &messages.constLast();
} // latestMessage：返回已稳定排序集合中的最后一条消息

} // namespace im::qt
