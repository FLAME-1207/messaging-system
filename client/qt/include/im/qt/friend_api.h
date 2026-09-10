#pragma once

#include "im/qt/friend_service.h"

namespace im::qt {

class ProtobufHttpClient;

class FriendApi final : public FriendService {
public:
    explicit FriendApi(const ProtobufHttpClient* client);

    void fetchFriends(QString sessionId,
                      FriendListCallback callback) override;
    void searchUsers(QString sessionId,
                     QString searchKey,
                     FriendListCallback callback) override;
    void sendFriendApplication(
        QString sessionId,
        QString respondentId,
        FriendMutationCallback callback) override;
    void fetchPendingApplications(
        QString sessionId,
        PendingFriendListCallback callback) override;
    void processFriendApplication(
        QString sessionId,
        QString eventId,
        QString applicantId,
        bool agree,
        FriendMutationCallback callback) override;
    void removeFriend(QString sessionId,
                      QString peerId,
                      FriendMutationCallback callback) override;

private:
    const ProtobufHttpClient* _client;
};

} // namespace im::qt
