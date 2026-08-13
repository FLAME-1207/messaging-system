#include "im/transmit/message_transmit_service_impl.h"

#include "im/id/uuid.h"
#include "im/logging/logger.h"

#include <brpc/closure_guard.h>

#include <ctime>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

namespace im::transmit {
namespace {

void SetFailure(
    const std::string& request_id,
    const std::string& error_message,
    bite_im::GetTransmitTargetRsp* response) {
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message);
} // SetFailure：清空不完整结果并写入消息转发失败响应

bool HasValidMessageContent(const bite_im::MessageContent& content) {
    switch (content.message_type()) {
        case bite_im::STRING:
            return content.has_string_message() &&
                !content.string_message().content().empty();
        case bite_im::IMAGE:
            return content.has_image_message() &&
                !content.image_message().has_file_id() &&
                content.image_message().has_image_content() &&
                !content.image_message().image_content().empty();
        case bite_im::FILE:
            return content.has_file_message() &&
                !content.file_message().has_file_id() &&
                content.file_message().has_file_name() &&
                !content.file_message().file_name().empty() &&
                content.file_message().has_file_size() &&
                content.file_message().file_size() >= 0 &&
                content.file_message().has_file_contents() &&
                content.file_message().file_size() ==
                    static_cast<std::int64_t>(
                        content.file_message().file_contents().size());
        case bite_im::SPEECH:
            return content.has_speech_message() &&
                !content.speech_message().has_file_id() &&
                content.speech_message().has_file_contents() &&
                !content.speech_message().file_contents().empty();
        default:
            return false;
    }
} // HasValidMessageContent：校验消息类型、oneof 分支和客户端正文元数据是否一致

std::vector<std::string> DeduplicateMembers(
    const std::vector<std::string>& members) {
    std::vector<std::string> result;
    result.reserve(members.size());
    std::unordered_set<std::string> seen;
    for (const auto& member : members) {
        if (!member.empty() && seen.insert(member).second) {
            result.push_back(member);
        }
    }
    return result;
} // DeduplicateMembers：保留首次出现顺序并移除空 ID 与重复会话成员

} // namespace

MessageTransmitServiceImpl::MessageTransmitServiceImpl(
    std::shared_ptr<UserProfileReader> user_profile_reader,
    std::shared_ptr<ChatSessionMemberRepository> member_repository,
    std::shared_ptr<im::rabbitmq::MessagePublisher> publisher,
    MessageIdGenerator message_id_generator,
    TimestampProvider timestamp_provider)
    : _user_profile_reader(std::move(user_profile_reader)),
      _member_repository(std::move(member_repository)),
      _publisher(std::move(publisher)),
      _message_id_generator(std::move(message_id_generator)),
      _timestamp_provider(std::move(timestamp_provider)) {
    if (_user_profile_reader == nullptr || _member_repository == nullptr ||
        _publisher == nullptr) {
        throw std::invalid_argument("message transmit dependency must not be null");
    }
    if (!_message_id_generator) {
        _message_id_generator = []() { return im::id::Uuid(); };
    }
    if (!_timestamp_provider) {
        _timestamp_provider = []() {
            return static_cast<std::int64_t>(std::time(nullptr));
        };
    }
} // MessageTransmitServiceImpl：保存可替换依赖并补齐默认消息 ID 与服务端时钟

void MessageTransmitServiceImpl::GetTransmitTarget(
    google::protobuf::RpcController* controller,
    const bite_im::NewMessageReq* request,
    bite_im::GetTransmitTargetRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);

    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (request_id.empty() || !request->has_user_id() ||
        request->user_id().empty() || request->chat_session_id().empty() ||
        !request->has_message() || !HasValidMessageContent(request->message())) {
        SetFailure(request_id, "消息请求不合法", response);
        return;
    }

    bite_im::UserInfo sender;
    if (!_user_profile_reader->Read(request_id, request->user_id(), &sender)) {
        SetFailure(request_id, "用户资料暂不可用", response);
        return;
    }

    const std::string message_id = _message_id_generator();
    const std::int64_t timestamp = _timestamp_provider();
    if (message_id.empty() || timestamp < 0) {
        SetFailure(request_id, "消息标识生成失败", response);
        return;
    }

    std::vector<std::string> members;
    if (_member_repository->LoadMembers(
            request->chat_session_id(), &members) !=
        LoadMembersResult::loaded) {
        SetFailure(request_id, "会话成员服务暂不可用", response);
        return;
    }
    members = DeduplicateMembers(members);

    bite_im::MessageInfo message;
    message.set_message_id(message_id);
    message.set_chat_session_id(request->chat_session_id());
    message.set_timestamp(timestamp);
    message.mutable_sender()->CopyFrom(sender);
    message.mutable_message()->CopyFrom(request->message());
    if (!_publisher->Publish(message.SerializeAsString())) {
        SetFailure(request_id, "消息队列发布失败", response);
        return;
    }

    response->Clear();
    response->set_request_id(request_id);
    response->set_success(true);
    response->mutable_message()->CopyFrom(message);
    for (const auto& member : members) {
        response->add_target_id_list(member);
    }
} // GetTransmitTarget：校验请求、补全发送者与服务端字段、查询成员并按 2B 本地发布结果响应

} // namespace im::transmit
