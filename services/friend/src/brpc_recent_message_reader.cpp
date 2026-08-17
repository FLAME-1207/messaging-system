#include "im/friend/brpc_recent_message_reader.h"

#include "im/rpc/channel.h"
#include "message.pb.h"

#include <brpc/controller.h>

#include <stdexcept>
#include <utility>

namespace im::friend_service {

BrpcRecentMessageReader::BrpcRecentMessageReader(
    std::shared_ptr<im::rpc::ServiceManager> service_manager,
    std::string message_service_name)
    : _service_manager(std::move(service_manager)),
      _message_service_name(std::move(message_service_name)) {
    if (_service_manager == nullptr || _message_service_name.empty()) {
        throw std::invalid_argument("recent message dependency is invalid");
    }
} // BrpcRecentMessageReader：绑定服务信道管理器与消息存储服务发现名称

RecentMessageResult BrpcRecentMessageReader::ReadOne(
    const std::string& request_id,
    const std::string& session_id,
    bite_im::MessageInfo* message) {
    if (request_id.empty() || session_id.empty() || message == nullptr) {
        return RecentMessageResult::unavailable;
    }
    message->Clear();
    const auto channel = _service_manager->choose(_message_service_name);
    if (channel == nullptr) {
        return RecentMessageResult::unavailable;
    }
    bite_im::GetRecentMsgReq request;
    request.set_request_id(request_id);
    request.set_chat_session_id(session_id);
    request.set_msg_count(1);
    bite_im::GetRecentMsgRsp response;
    brpc::Controller controller;
    bite_im::MsgStorageService_Stub stub(channel.get());
    stub.GetRecentMsg(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success()) {
        return RecentMessageResult::unavailable;
    }
    if (response.msg_list().empty()) {
        return RecentMessageResult::empty;
    }
    message->CopyFrom(response.msg_list(response.msg_list_size() - 1));
    return RecentMessageResult::found;
} // ReadOne：读取最近一条消息并区分成功空结果与依赖不可用

} // namespace im::friend_service
