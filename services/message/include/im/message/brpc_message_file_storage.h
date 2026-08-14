#pragma once

#include "im/message/message_file_storage.h"

#include <memory>
#include <string>

namespace im::rpc {
class ServiceManager;
} // namespace im::rpc

namespace im::message {

// BrpcMessageFileStorage：通过服务发现调用课程文件服务保存和读取附件
class BrpcMessageFileStorage final : public MessageFileStorage {
public:
    BrpcMessageFileStorage(
        std::shared_ptr<im::rpc::ServiceManager> service_manager,
        std::string file_service_name);

    bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& file_name,
        std::int64_t file_size,
        const std::string& content,
        std::string* file_id) override;

    bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* contents) override;

private:
    std::shared_ptr<im::rpc::ServiceManager> _service_manager;
    std::string _file_service_name;
};

} // namespace im::message
