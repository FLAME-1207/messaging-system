#pragma once

#include "im/qt/client_error.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

namespace im::qt {

enum class ChatMessageKind {
    Text,
    Image,
    File,
    Speech,
};

struct ChatMessage {
    QString messageId;
    QString sessionId;
    qint64 timestamp = 0;
    QString senderId;
    QString senderName;
    ChatMessageKind kind = ChatMessageKind::Text;
    QString text;
    QString fileId;
    QString fileName;
    qint64 fileSize = -1;
    QByteArray attachmentContent;
    bool hasAttachmentContent = false;

    [[nodiscard]] QString previewText() const;
    [[nodiscard]] bool isVisible() const;
};

struct RecentMessagesResult {
    ClientError error;
    QList<ChatMessage> messages;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断最近消息请求是否成功
};

struct MessageQueryResult {
    ClientError error;
    QList<ChatMessage> messages;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断历史或关键词消息查询是否成功
};

struct SendTextResult {
    ClientError error;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断文字消息提交请求是否成功
};

using RecentMessagesCallback = std::function<void(RecentMessagesResult)>;
using MessageQueryCallback = std::function<void(MessageQueryResult)>;
using SendTextCallback = std::function<void(SendTextResult)>;

class MessageService {
public:
    virtual ~MessageService() = default; // ~MessageService：允许通过消息服务抽象安全销毁具体 API

    virtual void fetchRecent(QString sessionId,
                             QString chatSessionId,
                             int count,
                             RecentMessagesCallback callback) = 0;
    virtual void fetchHistory(QString sessionId,
                              QString chatSessionId,
                              qint64 startTime,
                              qint64 endTime,
                              MessageQueryCallback callback) = 0;
    virtual void searchMessages(QString sessionId,
                                QString chatSessionId,
                                QString keyword,
                                MessageQueryCallback callback) = 0;
    virtual void sendText(QString sessionId,
                          QString chatSessionId,
                          QString text,
                          SendTextCallback callback) = 0;
    virtual void sendImage(QString sessionId,
                           QString chatSessionId,
                           QByteArray content,
                           SendTextCallback callback) = 0;
    virtual void sendFile(QString sessionId,
                          QString chatSessionId,
                          QString fileName,
                          QByteArray content,
                          SendTextCallback callback) = 0;
    virtual void sendSpeech(QString sessionId,
                            QString chatSessionId,
                            QByteArray content,
                            SendTextCallback callback) = 0;
};

} // namespace im::qt
