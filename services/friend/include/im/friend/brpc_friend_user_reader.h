#pragma once

#include "im/friend/friend_user_reader.h"

#include <memory>
#include <string>

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::friend_service {

// BrpcFriendUserReader：通过服务发现信道严格批量读取用户公开资料
class BrpcFriendUserReader final : public FriendUserReader {
public:
    BrpcFriendUserReader(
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

} // namespace im::friend_service
