#pragma once

#include "im/qt/client_error.h"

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

    [[nodiscard]] QString previewText() const;
    [[nodiscard]] bool isVisibleText() const;
};

struct RecentMessagesResult {
    ClientError error;
    QList<ChatMessage> messages;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断最近消息请求是否成功
};

struct SendTextResult {
    ClientError error;

    [[nodiscard]] bool isOk() const {
        return error.isOk();
    } // isOk：判断文字消息提交请求是否成功
};

using RecentMessagesCallback = std::function<void(RecentMessagesResult)>;
using SendTextCallback = std::function<void(SendTextResult)>;

class MessageService {
public:
    virtual ~MessageService() = default; // ~MessageService：允许通过消息服务抽象安全销毁具体 API

    virtual void fetchRecent(QString sessionId,
                             QString chatSessionId,
                             int count,
                             RecentMessagesCallback callback) = 0;
    virtual void sendText(QString sessionId,
                          QString chatSessionId,
                          QString text,
                          SendTextCallback callback) = 0;
};

} // namespace im::qt
