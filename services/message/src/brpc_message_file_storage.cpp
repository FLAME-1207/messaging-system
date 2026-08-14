#include "im/message/brpc_message_file_storage.h"

#include "file.pb.h"
#include "im/logging/logger.h"
#include "im/rpc/channel.h"

#include <brpc/controller.h>

#include <stdexcept>
#include <utility>

namespace im::message {

BrpcMessageFileStorage::BrpcMessageFileStorage(
    std::shared_ptr<im::rpc::ServiceManager> service_manager,
    std::string file_service_name)
    : _service_manager(std::move(service_manager)),
      _file_service_name(std::move(file_service_name)) {
    if (_service_manager == nullptr || _file_service_name.empty()) {
        throw std::invalid_argument("message file service dependency must not be empty");
    }
} // BrpcMessageFileStorage：绑定服务信道管理器和文件服务发现名称

bool BrpcMessageFileStorage::Upload(
    const std::string& request_id,
    const std::string& user_id,
    const std::string& file_name,
    std::int64_t file_size,
    const std::string& content,
    std::string* file_id) {
    if (file_id == nullptr || request_id.empty() || user_id.empty() ||
        file_size < 0 || file_size != static_cast<std::int64_t>(content.size())) {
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
    request.mutable_file_data()->set_file_name(file_name);
    request.mutable_file_data()->set_file_size(file_size);
    request.mutable_file_data()->set_file_content(content);

    bite_im::PutSingleFileRsp response;
    brpc::Controller controller;
    bite_im::FileService_Stub stub(channel.get());
    stub.PutSingleFile(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success() ||
        !response.has_file_info() || response.file_info().file_id().empty() ||
        response.file_info().file_size() != file_size ||
        response.file_info().file_name() != file_name) {
        IM_LOG_ERROR(
            "消息附件上传 {} 调用文件服务失败: {} {}",
            request_id,
            controller.ErrorText(),
            response.errmsg());
        return false;
    }
    *file_id = response.file_info().file_id();
    return true;
} // Upload：通过文件服务上传消息附件并严格校验返回 ID、大小和文件名

bool BrpcMessageFileStorage::DownloadMany(
    const std::string& request_id,
    const std::vector<std::string>& file_ids,
    std::unordered_map<std::string, std::string>* contents) {
    if (contents == nullptr) {
        return false;
    }
    contents->clear();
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
        if (file_id.empty()) {
            return false;
        }
        request.add_file_id_list(file_id);
    }

    bite_im::GetMultiFileRsp response;
    brpc::Controller controller;
    bite_im::FileService_Stub stub(channel.get());
    stub.GetMultiFile(&controller, &request, &response, nullptr);
    if (controller.Failed() || !response.success()) {
        IM_LOG_ERROR(
            "消息附件批量下载 {} 调用文件服务失败: {} {}",
            request_id,
            controller.ErrorText(),
            response.errmsg());
        return false;
    }
    for (const auto& file_id : file_ids) {
        const auto iterator = response.file_data().find(file_id);
        if (iterator == response.file_data().end() ||
            iterator->second.file_id() != file_id) {
            contents->clear();
            return false;
        }
        contents->emplace(file_id, iterator->second.file_content());
    }
    return contents->size() == file_ids.size();
} // DownloadMany：批量下载全部去重附件并拒绝缺失、错配或重复响应

} // namespace im::message
