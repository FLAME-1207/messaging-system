#pragma once

#include "im/user/user_avatar_storage.h"

#include <memory>
#include <string>

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::user {

// BrpcUserAvatarStorage：通过服务发现管理的 brpc Channel 调用文件服务保存和读取头像
class BrpcUserAvatarStorage final : public UserAvatarStorage {
public:
    BrpcUserAvatarStorage(
        std::shared_ptr<im::rpc::ServiceManager> service_manager,
        std::string file_service_name);

    bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& avatar,
        std::string* file_id) override;

    bool Download(
        const std::string& request_id,
        const std::string& file_id,
        std::string* avatar) override;

    bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* avatars) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    std::string _file_service_name;
};

} // namespace im::user
