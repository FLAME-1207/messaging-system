#pragma once

#include "base.pb.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace im::friend_service {

// FriendUserReader：抽象好友服务所需的严格批量用户资料读取
class FriendUserReader {
public:
    virtual ~FriendUserReader() = default; // ~FriendUserReader：释放可替换用户资料读取器

    virtual bool ReadMany(
        const std::string& request_id,
        const std::vector<std::string>& user_ids,
        std::unordered_map<std::string, bite_im::UserInfo>* users) = 0;
};

} // namespace im::friend_service
