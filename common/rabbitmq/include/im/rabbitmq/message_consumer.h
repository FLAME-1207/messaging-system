#pragma once

#include <functional>
#include <string>

namespace im::rabbitmq {

// MessageConsumer：抽象课程 1B 的序列化消息消费与无结果业务回调
class MessageConsumer {
public:
    using Callback = std::function<void(const std::string&)>;

    virtual ~MessageConsumer() = default; // ~MessageConsumer：释放可替换消息消费者

    virtual bool Start(Callback callback) = 0;
};

} // namespace im::rabbitmq
