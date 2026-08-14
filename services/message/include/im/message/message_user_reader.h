#pragma once

#include "base.pb.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace im::message {

// MessageUserReader：抽象批量读取消息发送者公开资料
class MessageUserReader {
public:
    virtual ~MessageUserReader() = default; // ~MessageUserReader：释放可替换消息用户资料读取器

    virtual bool ReadMany(
        const std::string& request_id,
        const std::vector<std::string>& user_ids,
        std::unordered_map<std::string, bite_im::UserInfo>* users) = 0;
};

} // namespace im::message
