#include "im/transmit/brpc_user_profile_reader.h"

#include "im/logging/logger.h"
#include "user.pb.h"

#include <brpc/controller.h>

#include <stdexcept>
#include <utility>

namespace im::transmit {

BrpcUserProfileReader::BrpcUserProfileReader(
    std::shared_ptr<im::rpc::ServiceManager> service_manager,
    std::string user_service_name)
    : _service_manager(std::move(service_manager)),
      _user_service_name(std::move(user_service_name)) {
    if (_service_manager == nullptr || _user_service_name.empty()) {
        throw std::invalid_argument("user profile reader dependency is invalid");
    }
} // BrpcUserProfileReader：保存用户服务信道管理器与服务发现名称

bool BrpcUserProfileReader::Read(
    const std::string& request_id,
    const std::string& user_id,
    bite_im::UserInfo* user_info) {
    if (request_id.empty() || user_id.empty() || user_info == nullptr) {
        return false;
    }
    auto channel = _service_manager->choose(_user_service_name);
    if (channel == nullptr) {
        return false;
    }

    bite_im::GetUserInfoReq request;
    request.set_request_id(request_id);
    request.set_user_id(user_id);
    bite_im::GetUserInfoRsp response;
    brpc::Controller controller;
    bite_im::UserService_Stub stub(channel.get());
    stub.GetUserInfo(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success() ||
        !response.has_user_info() || response.user_info().user_id() != user_id) {
        IM_LOG_ERROR("消息发送者资料读取失败 {}", request_id);
        return false;
    }
    user_info->CopyFrom(response.user_info());
    return true;
} // Read：调用用户服务并严格校验响应后返回发送者完整公开资料

} // namespace im::transmit
