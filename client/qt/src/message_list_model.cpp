#include "im/qt/message_list_model.h"

#include "im/qt/attachment_controller.h"
#include "im/qt/attachment_utils.h"

#include <QDateTime>

#include <utility>

namespace im::qt {

MessageListModel::MessageListModel(QObject* parent)
    : QAbstractListModel(parent) {
} // MessageListModel：初始化只读权威文字、图片与文件消息模型

int MessageListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : _messages.size();
} // rowCount：返回顶层可见消息行数

QVariant MessageListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0
        || index.row() >= _messages.size()) {
        return {};
    }
    const auto& message = _messages.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TextRole:
        return message.previewText();
    case Qt::ToolTipRole:
        return QStringLiteral("%1 · %2")
            .arg(message.senderName,
                 QDateTime::fromSecsSinceEpoch(message.timestamp)
                     .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    case MessageIdRole:
        return message.messageId;
    case SenderNameRole:
        return message.senderName;
    case TimestampRole:
        return message.timestamp;
    case OwnMessageRole:
        return !_current_user_id.isEmpty()
            && message.senderId == _current_user_id;
    case KindRole:
        return static_cast<int>(message.kind);
    case FileIdRole:
        return message.fileId;
    case FileNameRole:
        return message.fileName;
    case FileSizeRole:
        return message.fileSize;
    case AttachmentReadyRole: {
        QByteArray content;
        return resolvedAttachmentAt(index.row(), &content);
    }
    case AttachmentContentRole: {
        QByteArray content;
        return resolvedAttachmentAt(index.row(), &content)
            ? QVariant::fromValue(content) : QVariant{};
    }
    case AttachmentStateRole:
        return _attachment_controller == nullptr || message.fileId.isEmpty()
            ? static_cast<int>(AttachmentController::State::Idle)
            : static_cast<int>(_attachment_controller->state(message.fileId));
    case AttachmentMessageRole:
        return _attachment_controller == nullptr || message.fileId.isEmpty()
            ? QString{} : _attachment_controller->message(message.fileId);
    case ImagePreviewRole: {
        if (message.kind != ChatMessageKind::Image) {
            return {};
        }
        QByteArray content;
        if (!resolvedAttachmentAt(index.row(), &content)
            || content.isEmpty()) {
            return {};
        }
        auto preview = _image_previews.constFind(message.messageId);
        if (preview == _image_previews.cend()) {
            QImage image;
            const bool decoded = decodeImagePreview(
                content, QSize(260, 180), &image);
            Q_UNUSED(decoded);
            preview = _image_previews.insert(message.messageId,
                                             std::move(image));
        }
        return QVariant::fromValue(*preview);
    }
    default:
        return {};
    }
} // data：向气泡委托提供正文、方向、附件元数据、下载状态与受限图片预览

void MessageListModel::setAttachmentController(
    AttachmentController* controller) {
    if (_attachment_controller == controller) {
        return;
    }
    if (_attachment_controller != nullptr) {
        disconnect(_attachment_controller, nullptr, this, nullptr);
    }
    _attachment_controller = controller;
    if (_attachment_controller != nullptr) {
        connect(_attachment_controller,
                &AttachmentController::attachmentChanged,
                this, &MessageListModel::refreshAttachment);
    }
    _image_previews.clear();
    if (!_messages.isEmpty()) {
        emit dataChanged(index(0, 0), index(_messages.size() - 1, 0));
    }
} // setAttachmentController：切换当前账号附件缓存并刷新全部消息角色

void MessageListModel::setMessages(QList<ChatMessage> messages,
                                   QString currentUserId) {
    beginResetModel();
    _messages = std::move(messages);
    _current_user_id = std::move(currentUserId);
    _image_previews.clear();
    endResetModel();
} // setMessages：原子替换权威富媒体消息、本人身份与图片预览缓存

const ChatMessage* MessageListModel::messageAt(int row) const {
    return row < 0 || row >= _messages.size()
        ? nullptr : &_messages.at(row);
} // messageAt：安全返回指定行的权威消息

bool MessageListModel::resolvedAttachmentAt(int row,
                                            QByteArray* content) const {
    const auto* message = messageAt(row);
    if (message == nullptr || content == nullptr) {
        return false;
    }
    if (message->hasAttachmentContent) {
        *content = message->attachmentContent;
        return true;
    }
    if (_attachment_controller != nullptr && !message->fileId.isEmpty()
        && _attachment_controller->hasContent(message->fileId)) {
        *content = _attachment_controller->content(message->fileId);
        return true;
    }
    return false;
} // resolvedAttachmentAt：优先返回内联正文并以后备缓存支持零字节附件

void MessageListModel::refreshAttachment(const QString& fileId) {
    for (int row = 0; row < _messages.size(); ++row) {
        if (_messages.at(row).fileId != fileId) {
            continue;
        }
        _image_previews.remove(_messages.at(row).messageId);
        emit dataChanged(index(row, 0), index(row, 0));
    }
} // refreshAttachment：只刷新引用已变化文件 ID 的消息行并作废缩略图

} // namespace im::qt
