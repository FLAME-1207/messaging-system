#pragma once

#include <memory>
#include <string>

namespace im::storage {

// LocalFileStorage：基于本地文件系统的文件存储，后续可替换为对象存储实现
class LocalFileStorage {
public:
    using ptr = std::shared_ptr<LocalFileStorage>;

    // LocalFileStorage：创建存储目录（不存在则创建）并规范化末尾斜杠
    explicit LocalFileStorage(std::string storage_path);

    // Put：写入文件内容并返回生成的文件 ID，失败返回空字符串并写入 err
    std::string Put(const std::string& content, std::string& err);

    // Get：按文件 ID 读取文件内容，成功返回 true（零字节文件内容为空）；失败返回 false 并写入 err
    bool Get(const std::string& file_id, std::string& content, std::string& err);

    // StoragePath：返回规范化后的存储目录
    const std::string& StoragePath() const;

private:
    // IsValidFileId：校验文件 ID 是否为 UUID 生成格式（18 字符、位置 4/13 为连字符、其余为小写 16 进制）
    static bool IsValidFileId(const std::string& file_id);

    std::string _storage_path;
};

} // namespace im::storage
