#pragma once

#include "im/rabbitmq/message_publisher.h"

#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <ev.h>

#include <deque>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace im::rabbitmq {

// AmqpMessagePublisher：使用 AMQP-CPP 按课程 2B 语义发布消息
class AmqpMessagePublisher final : public MessagePublisher {
public:
    AmqpMessagePublisher(
        const std::string& uri,
        std::string exchange_name,
        std::string queue_name,
        std::string routing_key);
    ~AmqpMessagePublisher() override;

    AmqpMessagePublisher(const AmqpMessagePublisher&) = delete;
    AmqpMessagePublisher& operator=(const AmqpMessagePublisher&) = delete;

    bool Publish(const std::string& serialized_message) override;

private:
    struct PendingPublish {
        std::string _serialized_message;
        std::promise<bool> _result;
    };

    static void ProcessPending(
        struct ev_loop* loop,
        ev_async* watcher,
        int revents);

    void DrainPending();

    struct ev_loop* _loop;
    ev_async _action_watcher;
    std::unique_ptr<AMQP::LibEvHandler> _handler;
    std::unique_ptr<AMQP::TcpConnection> _connection;
    std::unique_ptr<AMQP::TcpChannel> _channel;
    std::string _exchange_name;
    std::string _routing_key;
    std::thread _loop_thread;
    std::mutex _state_mutex;
    std::deque<std::shared_ptr<PendingPublish>> _pending;
    bool _stopping{false};
    bool _usable{true};
};

} // namespace im::rabbitmq
