#pragma once

#include "im/rpc/channel.h"
#include "im/transmit/user_profile_reader.h"

#include <memory>
#include <string>

namespace im::transmit {

// BrpcUserProfileReader：通过服务发现信道调用用户服务取得发送者资料
class BrpcUserProfileReader final : public UserProfileReader {
public:
    BrpcUserProfileReader(
        std::shared_ptr<im::rpc::ServiceManager> service_manager,
        std::string user_service_name);

    bool Read(
        const std::string& request_id,
        const std::string& user_id,
        bite_im::UserInfo* user_info) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    std::string _user_service_name;
};

} // namespace im::transmit
