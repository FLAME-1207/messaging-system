#include "im/qt/message_list_model.h"

#include <QDateTime>

#include <utility>

namespace im::qt {

MessageListModel::MessageListModel(QObject* parent)
    : QAbstractListModel(parent) {
} // MessageListModel：初始化只读权威文字消息模型

int MessageListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : _messages.size();
} // rowCount：返回顶层文字消息行数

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
    default:
        return {};
    }
} // data：向气泡委托提供正文、发送者、时间、方向和稳定 ID

void MessageListModel::setMessages(QList<ChatMessage> messages,
                                   QString currentUserId) {
    beginResetModel();
    _messages = std::move(messages);
    _current_user_id = std::move(currentUserId);
    endResetModel();
} // setMessages：原子替换权威文字消息与本人身份快照

const ChatMessage* MessageListModel::messageAt(int row) const {
    return row < 0 || row >= _messages.size()
        ? nullptr : &_messages.at(row);
} // messageAt：安全返回指定行的权威文字消息

} // namespace im::qt
