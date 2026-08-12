#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace im::user {

// UserAvatarStorage：隔离用户业务与文件服务 RPC，便于生产发现调用和测试替身复用
class UserAvatarStorage {
public:
    virtual ~UserAvatarStorage() = default; // ~UserAvatarStorage：允许通过头像存储接口安全销毁具体实现

    virtual bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& avatar,
        std::string* file_id) = 0;

    virtual bool Download(
        const std::string& request_id,
        const std::string& file_id,
        std::string* avatar) = 0;

    virtual bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* avatars) = 0;
};

} // namespace im::user
