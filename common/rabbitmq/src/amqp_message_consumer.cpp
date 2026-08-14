#include "im/rabbitmq/amqp_message_consumer.h"

#include "im/logging/logger.h"

#include <cstdint>
#include <exception>
#include <stdexcept>
#include <utility>

namespace im::rabbitmq {

AmqpMessageConsumer::AmqpMessageConsumer(
    std::string uri,
    std::string exchange_name,
    std::string queue_name,
    std::string routing_key)
    : _uri(std::move(uri)),
      _exchange_name(std::move(exchange_name)),
      _queue_name(std::move(queue_name)),
      _routing_key(std::move(routing_key)) {
    if (_uri.empty() || _exchange_name.empty() || _queue_name.empty() ||
        _routing_key.empty()) {
        throw std::invalid_argument("RabbitMQ consumer configuration is invalid");
    }
} // AmqpMessageConsumer：校验并保存 RabbitMQ 连接、交换机、队列和路由配置

AmqpMessageConsumer::~AmqpMessageConsumer() {
    {
        const std::lock_guard<std::mutex> lock(_lifecycle_mutex);
        if (_loop != nullptr) {
            ev_async_send(_loop, &_stop_watcher);
        }
    }
    if (_loop_thread.joinable()) {
        _loop_thread.join();
    }
    const std::lock_guard<std::mutex> lock(_lifecycle_mutex);
    _channel.reset();
    _connection.reset();
    _handler.reset();
    if (_loop != nullptr) {
        ev_async_stop(_loop, &_stop_watcher);
        ev_loop_destroy(_loop);
        _loop = nullptr;
    }
} // ~AmqpMessageConsumer：通知 libev 退出、等待消费线程并按依赖顺序释放 AMQP 资源

bool AmqpMessageConsumer::Start(Callback callback) {
    if (!callback) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(_lifecycle_mutex);
    if (_loop != nullptr || _loop_thread.joinable()) {
        return false;
    }
    _callback = std::move(callback);
    _loop = ev_loop_new(EVFLAG_AUTO);
    if (_loop == nullptr) {
        return false;
    }
    ev_async_init(&_stop_watcher, &AmqpMessageConsumer::StopLoop);
    ev_async_start(_loop, &_stop_watcher);

    try {
        _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
        _connection = std::make_unique<AMQP::TcpConnection>(
            _handler.get(), AMQP::Address(_uri));
        _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
        _channel->onError([this](const char* error_message) {
            _usable.store(false);
            IM_LOG_ERROR(
                "RabbitMQ 消费 Channel 异步错误: {}",
                error_message == nullptr ? "unknown" : error_message);
        });
        _channel->declareExchange(_exchange_name, AMQP::direct);
        _channel->declareQueue(_queue_name, AMQP::durable);
        _channel->bindQueue(_exchange_name, _queue_name, _routing_key);
        _channel->consume(_queue_name)
            .onSuccess([this](const auto& consumer_tag) {
                IM_LOG_INFO(
                    "RabbitMQ 消费订阅已启动: {} {}",
                    _queue_name,
                    consumer_tag);
            })
            .onReceived([this](
                const AMQP::Message& message,
                std::uint64_t delivery_tag,
                bool redelivered) {
                static_cast<void>(redelivered);
                try {
                    _callback(std::string(message.body(), message.bodySize()));
                } catch (const std::exception& exception) {
                    IM_LOG_ERROR(
                        "RabbitMQ 1B 业务回调异常后仍确认: {}",
                        exception.what());
                } catch (...) {
                    IM_LOG_ERROR("RabbitMQ 1B 业务回调未知异常后仍确认");
                }
                try {
                    _channel->ack(delivery_tag);
                } catch (const std::exception& exception) {
                    IM_LOG_ERROR("RabbitMQ ACK 异常: {}", exception.what());
                }
            })
            .onError([this](const char* error_message) {
                _usable.store(false);
                IM_LOG_ERROR(
                    "RabbitMQ 队列 {} 消费失败: {}",
                    _queue_name,
                    error_message == nullptr ? "unknown" : error_message);
            });
        _loop_thread = std::thread([this]() { ev_run(_loop, 0); });
        return true;
    } catch (const std::exception& exception) {
        IM_LOG_ERROR("RabbitMQ 消费器启动失败: {}", exception.what());
        _channel.reset();
        _connection.reset();
        _handler.reset();
        ev_async_stop(_loop, &_stop_watcher);
        ev_loop_destroy(_loop);
        _loop = nullptr;
        _callback = Callback();
        return false;
    }
} // Start：建立 RabbitMQ 订阅并在业务回调返回或异常隔离后按 1B 无条件 ACK

void AmqpMessageConsumer::StopLoop(
    struct ev_loop* loop,
    ev_async* watcher,
    int revents) {
    static_cast<void>(watcher);
    static_cast<void>(revents);
    ev_break(loop, EVBREAK_ALL);
} // StopLoop：响应析构停机事件并退出消费者 libev 循环

} // namespace im::rabbitmq
