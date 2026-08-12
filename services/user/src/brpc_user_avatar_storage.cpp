#include "im/user/brpc_user_avatar_storage.h"

#include "file.pb.h"
#include "im/logging/logger.h"
#include "im/rpc/channel.h"

#include <brpc/controller.h>

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace im::user {

BrpcUserAvatarStorage::BrpcUserAvatarStorage(
    std::shared_ptr<im::rpc::ServiceManager> service_manager,
    std::string file_service_name)
    : _service_manager(std::move(service_manager)),
      _file_service_name(std::move(file_service_name)) {
    if (_service_manager == nullptr || _file_service_name.empty()) {
        throw std::invalid_argument("avatar file service dependency must not be empty");
    }
} // BrpcUserAvatarStorage：绑定服务信道管理器和课程文件服务名称

bool BrpcUserAvatarStorage::Upload(
    const std::string& request_id,
    const std::string& user_id,
    const std::string& avatar,
    std::string* file_id) {
    if (file_id == nullptr) {
        return false;
    }
    file_id->clear();
    const auto channel = _service_manager->choose(_file_service_name);
    if (channel == nullptr) {
        return false;
    }

    bite_im::PutSingleFileReq request;
    request.set_request_id(request_id);
    request.set_user_id(user_id);
    request.mutable_file_data()->set_file_name("");
    request.mutable_file_data()->set_file_size(
        static_cast<std::int64_t>(avatar.size()));
    request.mutable_file_data()->set_file_content(avatar);
    bite_im::PutSingleFileRsp response;
    brpc::Controller controller;
    bite_im::FileService_Stub stub(channel.get());
    stub.PutSingleFile(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success() ||
        !response.has_file_info() || response.file_info().file_id().empty()) {
        IM_LOG_ERROR(
            "头像上传请求 {} 调用文件服务失败: {} {}",
            request_id,
            controller.ErrorText(),
            response.errmsg());
        return false;
    }
    *file_id = response.file_info().file_id();
    return true;
} // Upload：通过文件服务上传头像并返回非空文件 ID

bool BrpcUserAvatarStorage::Download(
    const std::string& request_id,
    const std::string& file_id,
    std::string* avatar) {
    if (avatar == nullptr || file_id.empty()) {
        return false;
    }
    avatar->clear();
    const auto channel = _service_manager->choose(_file_service_name);
    if (channel == nullptr) {
        return false;
    }

    bite_im::GetSingleFileReq request;
    request.set_request_id(request_id);
    request.set_file_id(file_id);
    bite_im::GetSingleFileRsp response;
    brpc::Controller controller;
    bite_im::FileService_Stub stub(channel.get());
    stub.GetSingleFile(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success() ||
        !response.has_file_data() ||
        response.file_data().file_id() != file_id) {
        IM_LOG_ERROR(
            "头像下载请求 {} 调用文件服务失败: {} {}",
            request_id,
            controller.ErrorText(),
            response.errmsg());
        return false;
    }
    *avatar = response.file_data().file_content();
    return true;
} // Download：通过文件服务按 ID 下载单个头像并严格校验响应 ID

bool BrpcUserAvatarStorage::DownloadMany(
    const std::string& request_id,
    const std::vector<std::string>& file_ids,
    std::unordered_map<std::string, std::string>* avatars) {
    if (avatars == nullptr) {
        return false;
    }
    avatars->clear();
    if (file_ids.empty()) {
        return true;
    }
    const auto channel = _service_manager->choose(_file_service_name);
    if (channel == nullptr) {
        return false;
    }

    bite_im::GetMultiFileReq request;
    request.set_request_id(request_id);
    for (const auto& file_id : file_ids) {
        request.add_file_id_list(file_id);
    }
    bite_im::GetMultiFileRsp response;
    brpc::Controller controller;
    bite_im::FileService_Stub stub(channel.get());
    stub.GetMultiFile(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success()) {
        IM_LOG_ERROR(
            "批量头像下载请求 {} 调用文件服务失败: {} {}",
            request_id,
            controller.ErrorText(),
            response.errmsg());
        return false;
    }
    for (const auto& file_id : file_ids) {
        const auto iterator = response.file_data().find(file_id);
        if (iterator == response.file_data().end() ||
            iterator->second.file_id() != file_id) {
            return false;
        }
        avatars->emplace(file_id, iterator->second.file_content());
    }
    return avatars->size() == file_ids.size();
} // DownloadMany：通过一次文件服务调用下载全部去重头像并拒绝缺失或错配响应

} // namespace im::user
