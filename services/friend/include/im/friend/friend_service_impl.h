#pragma once

#include "friend.pb.h"
#include "im/friend/friend_repository.h"
#include "im/friend/friend_user_reader.h"
#include "im/friend/friend_user_search.h"
#include "im/friend/recent_message_reader.h"

#include <functional>
#include <memory>
#include <string>

namespace im::friend_service {

// FriendServiceImpl：实现课程 1B + 2B 的九个好友管理 RPC
class FriendServiceImpl final : public bite_im::FriendService {
public:
    using IdGenerator = std::function<std::string()>;

    FriendServiceImpl(
        std::shared_ptr<FriendRepository> repository,
        std::shared_ptr<FriendUserReader> user_reader,
        std::shared_ptr<FriendUserSearch> user_search,
        std::shared_ptr<RecentMessageReader> recent_message_reader,
        IdGenerator event_id_generator,
        IdGenerator session_id_generator);

    void GetFriendList(
        google::protobuf::RpcController* controller,
        const bite_im::GetFriendListReq* request,
        bite_im::GetFriendListRsp* response,
        google::protobuf::Closure* done) override;
    void FriendRemove(
        google::protobuf::RpcController* controller,
        const bite_im::FriendRemoveReq* request,
        bite_im::FriendRemoveRsp* response,
        google::protobuf::Closure* done) override;
    void FriendAdd(
        google::protobuf::RpcController* controller,
        const bite_im::FriendAddReq* request,
        bite_im::FriendAddRsp* response,
        google::protobuf::Closure* done) override;
    void FriendAddProcess(
        google::protobuf::RpcController* controller,
        const bite_im::FriendAddProcessReq* request,
        bite_im::FriendAddProcessRsp* response,
        google::protobuf::Closure* done) override;
    void FriendSearch(
        google::protobuf::RpcController* controller,
        const bite_im::FriendSearchReq* request,
        bite_im::FriendSearchRsp* response,
        google::protobuf::Closure* done) override;
    void GetChatSessionList(
        google::protobuf::RpcController* controller,
        const bite_im::GetChatSessionListReq* request,
        bite_im::GetChatSessionListRsp* response,
        google::protobuf::Closure* done) override;
    void ChatSessionCreate(
        google::protobuf::RpcController* controller,
        const bite_im::ChatSessionCreateReq* request,
        bite_im::ChatSessionCreateRsp* response,
        google::protobuf::Closure* done) override;
    void GetChatSessionMember(
        google::protobuf::RpcController* controller,
        const bite_im::GetChatSessionMemberReq* request,
        bite_im::GetChatSessionMemberRsp* response,
        google::protobuf::Closure* done) override;
    void GetPendingFriendEventList(
        google::protobuf::RpcController* controller,
        const bite_im::GetPendingFriendEventListReq* request,
        bite_im::GetPendingFriendEventListRsp* response,
        google::protobuf::Closure* done) override;

private:
    std::shared_ptr<FriendRepository> _repository;
    std::shared_ptr<FriendUserReader> _user_reader;
    std::shared_ptr<FriendUserSearch> _user_search;
    std::shared_ptr<RecentMessageReader> _recent_message_reader;
    IdGenerator _event_id_generator;
    IdGenerator _session_id_generator;
};

} // namespace im::friend_service
