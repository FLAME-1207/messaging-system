#pragma once

#include "im/qt/message_service.h"

#include <QAbstractListModel>
#include <QHash>
#include <QImage>

namespace im::qt {

class AttachmentController;

class MessageListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        MessageIdRole = Qt::UserRole,
        SenderNameRole,
        TimestampRole,
        OwnMessageRole,
        TextRole,
        KindRole,
        FileIdRole,
        FileNameRole,
        FileSizeRole,
        AttachmentReadyRole,
        AttachmentContentRole,
        AttachmentStateRole,
        AttachmentMessageRole,
        ImagePreviewRole,
    };

    explicit MessageListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index,
                  int role = Qt::DisplayRole) const override;
    void setAttachmentController(AttachmentController* controller);
    void setMessages(QList<ChatMessage> messages, QString currentUserId);
    [[nodiscard]] const ChatMessage* messageAt(int row) const;
    [[nodiscard]] bool resolvedAttachmentAt(int row, QByteArray* content) const;

private:
    void refreshAttachment(const QString& fileId);

    QList<ChatMessage> _messages;
    QString _current_user_id;
    AttachmentController* _attachment_controller = nullptr;
    mutable QHash<QString, QImage> _image_previews;
};

} // namespace im::qt
