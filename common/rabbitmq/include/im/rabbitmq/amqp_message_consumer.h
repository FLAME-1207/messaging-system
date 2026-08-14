#pragma once

#include "im/rabbitmq/message_consumer.h"

#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <ev.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace im::rabbitmq {

// AmqpMessageConsumer：使用 AMQP-CPP 执行课程 1B 回调返回后无条件 ACK
class AmqpMessageConsumer final : public MessageConsumer {
public:
    AmqpMessageConsumer(
        std::string uri,
        std::string exchange_name,
        std::string queue_name,
        std::string routing_key);
    ~AmqpMessageConsumer() override;

    AmqpMessageConsumer(const AmqpMessageConsumer&) = delete;
    AmqpMessageConsumer& operator=(const AmqpMessageConsumer&) = delete;

    bool Start(Callback callback) override;

private:
    static void StopLoop(
        struct ev_loop* loop,
        ev_async* watcher,
        int revents);

    std::string _uri;
    std::string _exchange_name;
    std::string _queue_name;
    std::string _routing_key;
    Callback _callback;
    struct ev_loop* _loop{nullptr};
    ev_async _stop_watcher;
    std::unique_ptr<AMQP::LibEvHandler> _handler;
    std::unique_ptr<AMQP::TcpConnection> _connection;
    std::unique_ptr<AMQP::TcpChannel> _channel;
    std::thread _loop_thread;
    std::mutex _lifecycle_mutex;
    std::atomic_bool _usable{true};
};

} // namespace im::rabbitmq
