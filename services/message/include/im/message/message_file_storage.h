#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace im::message {

// MessageFileStorage：抽象消息附件上传和批量下载
class MessageFileStorage {
public:
    virtual ~MessageFileStorage() = default; // ~MessageFileStorage：释放可替换消息文件存储

    virtual bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& file_name,
        std::int64_t file_size,
        const std::string& content,
        std::string* file_id) = 0;

    virtual bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* contents) = 0;
};

} // namespace im::message
