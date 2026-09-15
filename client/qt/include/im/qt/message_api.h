#pragma once

#include "im/qt/message_service.h"

namespace bite_im {
class MessageContent;
}

namespace im::qt {

class ProtobufHttpClient;

class MessageApi final : public MessageService {
public:
    explicit MessageApi(const ProtobufHttpClient* client);

    void fetchRecent(QString sessionId,
                     QString chatSessionId,
                     int count,
                     RecentMessagesCallback callback) override;
    void fetchHistory(QString sessionId,
                      QString chatSessionId,
                      qint64 startTime,
                      qint64 endTime,
                      MessageQueryCallback callback) override;
    void searchMessages(QString sessionId,
                        QString chatSessionId,
                        QString keyword,
                        MessageQueryCallback callback) override;
    void sendText(QString sessionId,
                  QString chatSessionId,
                  QString text,
                  SendTextCallback callback) override;
    void sendImage(QString sessionId,
                   QString chatSessionId,
                   QByteArray content,
                   SendTextCallback callback) override;
    void sendFile(QString sessionId,
                  QString chatSessionId,
                  QString fileName,
                  QByteArray content,
                  SendTextCallback callback) override;
    void sendSpeech(QString sessionId,
                    QString chatSessionId,
                    QByteArray content,
                    SendTextCallback callback) override;

private:
    void sendContent(QString sessionId,
                     QString chatSessionId,
                     bite_im::MessageContent content,
                     bool attachment,
                     SendTextCallback callback);

    const ProtobufHttpClient* _client;
};

} // namespace im::qt
