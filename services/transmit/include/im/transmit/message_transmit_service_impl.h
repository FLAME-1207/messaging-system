#pragma once

#include "im/transmit/chat_session_member_repository.h"
#include "im/rabbitmq/message_publisher.h"
#include "im/transmit/user_profile_reader.h"
#include "transmite.pb.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace im::transmit {

using MessageIdGenerator = std::function<std::string()>;
using TimestampProvider = std::function<std::int64_t()>;

// MessageTransmitServiceImpl：组织完整消息、查询通知目标并按课程 2B 发布到消息队列
class MessageTransmitServiceImpl final : public bite_im::MsgTransmitService {
public:
    MessageTransmitServiceImpl(
        std::shared_ptr<UserProfileReader> user_profile_reader,
        std::shared_ptr<ChatSessionMemberRepository> member_repository,
        std::shared_ptr<im::rabbitmq::MessagePublisher> publisher,
        MessageIdGenerator message_id_generator = {},
        TimestampProvider timestamp_provider = {});

    void GetTransmitTarget(
        google::protobuf::RpcController* controller,
        const bite_im::NewMessageReq* request,
        bite_im::GetTransmitTargetRsp* response,
        google::protobuf::Closure* done) override;

private:
    std::shared_ptr<UserProfileReader> _user_profile_reader;
    std::shared_ptr<ChatSessionMemberRepository> _member_repository;
    std::shared_ptr<im::rabbitmq::MessagePublisher> _publisher;
    MessageIdGenerator _message_id_generator;
    TimestampProvider _timestamp_provider;
};

} // namespace im::transmit
