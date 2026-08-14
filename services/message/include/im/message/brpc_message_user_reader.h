#pragma once

#include "im/message/message_user_reader.h"

#include <memory>
#include <string>

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::message {

// BrpcMessageUserReader：通过服务发现批量读取消息发送者资料
class BrpcMessageUserReader final : public MessageUserReader {
public:
    BrpcMessageUserReader(
        std::shared_ptr<im::rpc::ServiceManager> service_manager,
        std::string user_service_name);

    bool ReadMany(
        const std::string& request_id,
        const std::vector<std::string>& user_ids,
        std::unordered_map<std::string, bite_im::UserInfo>* users) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    std::string _user_service_name;
};

} // namespace im::message
