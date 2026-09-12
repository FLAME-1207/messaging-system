#pragma once

#include "im/qt/message_service.h"

#include <QAbstractListModel>

namespace im::qt {

class MessageListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        MessageIdRole = Qt::UserRole,
        SenderNameRole,
        TimestampRole,
        OwnMessageRole,
        TextRole,
    };

    explicit MessageListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index,
                  int role = Qt::DisplayRole) const override;
    void setMessages(QList<ChatMessage> messages, QString currentUserId);
    [[nodiscard]] const ChatMessage* messageAt(int row) const;

private:
    QList<ChatMessage> _messages;
    QString _current_user_id;
};

} // namespace im::qt
