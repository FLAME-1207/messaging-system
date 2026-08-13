#pragma once

#include "base.pb.h"

#include <string>

namespace im::transmit {

// UserProfileReader：按可信用户 ID 读取消息发送者完整公开资料
class UserProfileReader {
public:
    virtual ~UserProfileReader() = default; // ~UserProfileReader：释放可替换的用户资料读取器

    virtual bool Read(
        const std::string& request_id,
        const std::string& user_id,
        bite_im::UserInfo* user_info) = 0;
};

} // namespace im::transmit
