#pragma once

#include <string>

namespace im::rabbitmq {

// MessagePublisher：抽象课程 2B 的消息队列本地发布动作
class MessagePublisher {
public:
    virtual ~MessagePublisher() = default; // ~MessagePublisher：释放可替换的消息发布器

    virtual bool Publish(const std::string& serialized_message) = 0;
};

} // namespace im::rabbitmq
