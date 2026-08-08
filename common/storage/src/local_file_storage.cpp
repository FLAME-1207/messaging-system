#include "im/storage/local_file_storage.h"

#include "im/id/uuid.h"

#include <sys/stat.h>
#include <sys/types.h>

#include <cstddef>
#include <fstream>
#include <string>
#include <utility>

namespace im::storage {

LocalFileStorage::LocalFileStorage(std::string storage_path)
    : _storage_path(std::move(storage_path)) {
    ::umask(0);
    ::mkdir(_storage_path.c_str(), 0775);
    if (_storage_path.back() != '/') {
        _storage_path.push_back('/');
    }
} // LocalFileStorage：创建存储目录并规范化目录末尾斜杠

bool LocalFileStorage::IsValidFileId(const std::string& file_id) {
    if (file_id.size() != 18) {
        return false;
    }
    for (std::size_t i = 0; i < file_id.size(); ++i) {
        if (i == 4 || i == 13) {
            if (file_id[i] != '-') {
                return false;
            }
        } else {
            const char c = file_id[i];
            const bool is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
            if (!is_hex) {
                return false;
            }
        }
    }
    return true;
} // IsValidFileId：校验文件 ID 是否为 UUID 生成格式，拒绝路径穿越等非法输入

std::string LocalFileStorage::Put(const std::string& content, std::string& err) {
    const std::string file_id = im::id::Uuid();
    const std::string filename = _storage_path + file_id;
    std::ofstream ofs(filename, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        err = "打开文件失败：" + filename;
        return std::string();
    }
    if (!content.empty()) {
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
    if (!ofs.good()) {
        err = "写入文件失败：" + filename;
        ofs.close();
        return std::string();
    }
    ofs.close();
    return file_id;
} // Put：生成 UUID 文件 ID 并写入文件内容，成功返回文件 ID，失败返回空并写入错误信息

bool LocalFileStorage::Get(const std::string& file_id, std::string& content, std::string& err) {
    if (!IsValidFileId(file_id)) {
        err = "非法文件 ID：" + file_id;
        return false;
    }
    const std::string filename = _storage_path + file_id;
    std::ifstream ifs(filename, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) {
        err = "打开文件失败：" + filename;
        return false;
    }
    ifs.seekg(0, std::ios::end);
    const std::streampos end = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    if (end < 0) {
        err = "获取文件大小失败：" + filename;
        ifs.close();
        return false;
    }
    content.resize(static_cast<std::size_t>(end));
    if (!content.empty()) {
        ifs.read(&content[0], static_cast<std::streamsize>(content.size()));
    }
    if (!ifs.good() && !ifs.eof()) {
        err = "读取文件失败：" + filename;
        ifs.close();
        return false;
    }
    ifs.close();
    return true;
} // Get：校验文件 ID 后读取文件内容，成功返回 true（零字节文件内容为空），缺失或非法返回 false 并写入错误信息

const std::string& LocalFileStorage::StoragePath() const {
    return _storage_path;
} // StoragePath：返回规范化后的存储目录

} // namespace im::storage
