#pragma once

#include "im/friend/recent_message_reader.h"

#include <memory>
#include <string>

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::friend_service {

// BrpcRecentMessageReader：通过服务发现信道读取指定会话最近一条消息
class BrpcRecentMessageReader final : public RecentMessageReader {
public:
    BrpcRecentMessageReader(
        std::shared_ptr<im::rpc::ServiceManager> service_manager,
        std::string message_service_name);

    RecentMessageResult ReadOne(
        const std::string& request_id,
        const std::string& session_id,
        bite_im::MessageInfo* message) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    std::string _message_service_name;
};

} // namespace im::friend_service
