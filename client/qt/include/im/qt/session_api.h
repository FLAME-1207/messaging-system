#pragma once

#include "im/qt/session_service.h"

namespace im::qt {

class ProtobufHttpClient;

class SessionApi final : public SessionService {
public:
    explicit SessionApi(const ProtobufHttpClient* client);

    void fetchSessions(QString sessionId,
                       SessionListCallback callback) override;
    void createGroup(QString sessionId,
                     QString groupName,
                     QList<QString> memberIds,
                     SessionCreateCallback callback) override;
    void fetchMembers(QString sessionId,
                      QString chatSessionId,
                      SessionMemberCallback callback) override;

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
