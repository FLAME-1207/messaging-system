#pragma once

#include <string>

namespace im::user {

class UserIndexWriter {
public:
    virtual ~UserIndexWriter() = default; // ~UserIndexWriter：允许通过索引写入接口安全销毁具体实现

    virtual bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) = 0;
};

} // namespace im::user
