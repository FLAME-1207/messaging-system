#pragma once

#include "base.pb.h"

#include <string>

namespace im::friend_service {

enum class RecentMessageResult {
    found,
    empty,
    unavailable,
};

// RecentMessageReader：抽象会话列表所需的最近一条消息读取
class RecentMessageReader {
public:
    virtual ~RecentMessageReader() = default; // ~RecentMessageReader：释放可替换最近消息读取器

    virtual RecentMessageResult ReadOne(
        const std::string& request_id,
        const std::string& session_id,
        bite_im::MessageInfo* message) = 0;
};

} // namespace im::friend_service
