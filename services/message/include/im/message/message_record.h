#pragma once

#include "base.pb.h"

#include <cstdint>
#include <string>

namespace im::message {

// MessageRecord：隔离业务服务与 ODB/Elasticsearch 具体实体的消息数据传输对象
struct MessageRecord {
    std::string _message_id;
    std::string _chat_session_id;
    std::string _user_id;
    bite_im::MessageType _message_type{bite_im::STRING};
    std::int64_t _create_time{0};
    std::string _content;
    std::string _file_id;
    std::string _file_name;
    std::int64_t _file_size{0};
};

} // namespace im::message
