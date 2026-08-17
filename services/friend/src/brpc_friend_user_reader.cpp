#include "im/friend/brpc_friend_user_reader.h"

#include "im/rpc/channel.h"
#include "user.pb.h"

#include <brpc/controller.h>

#include <stdexcept>
#include <utility>

namespace im::friend_service {

BrpcFriendUserReader::BrpcFriendUserReader(
    std::shared_ptr<im::rpc::ServiceManager> service_manager,
    std::string user_service_name)
    : _service_manager(std::move(service_manager)),
      _user_service_name(std::move(user_service_name)) {
    if (_service_manager == nullptr || _user_service_name.empty()) {
        throw std::invalid_argument("friend user service dependency is invalid");
    }
} // BrpcFriendUserReader：绑定服务信道管理器与用户服务发现名称

bool BrpcFriendUserReader::ReadMany(
    const std::string& request_id,
    const std::vector<std::string>& user_ids,
    std::unordered_map<std::string, bite_im::UserInfo>* users) {
    if (users == nullptr) {
        return false;
    }
    users->clear();
    if (user_ids.empty()) {
        return true;
    }
    const auto channel = _service_manager->choose(_user_service_name);
    if (channel == nullptr) {
        return false;
    }
    bite_im::GetMultiUserInfoReq request;
    request.set_request_id(request_id);
    for (const auto& user_id : user_ids) {
        if (user_id.empty()) {
            return false;
        }
        request.add_users_id(user_id);
    }
    bite_im::GetMultiUserInfoRsp response;
    brpc::Controller controller;
    bite_im::UserService_Stub stub(channel.get());
    stub.GetMultiUserInfo(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success()) {
        return false;
    }
    for (const auto& user_id : user_ids) {
        const auto iterator = response.users_info().find(user_id);
        if (iterator == response.users_info().end() ||
            iterator->second.user_id() != user_id) {
            users->clear();
            return false;
        }
        users->emplace(user_id, iterator->second);
    }
    return users->size() == user_ids.size();
} // ReadMany：批量读取全部用户资料并拒绝缺项或 ID 错配响应

} // namespace im::friend_service
