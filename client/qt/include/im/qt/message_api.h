#pragma once

#include "im/qt/message_service.h"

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

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
