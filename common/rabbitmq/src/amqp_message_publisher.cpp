#include "im/rabbitmq/amqp_message_publisher.h"

#include "im/logging/logger.h"

#include <stdexcept>
#include <utility>

namespace im::rabbitmq {

AmqpMessagePublisher::AmqpMessagePublisher(
    const std::string& uri,
    std::string exchange_name,
    std::string queue_name,
    std::string routing_key)
    : _loop(nullptr),
      _exchange_name(std::move(exchange_name)),
      _routing_key(std::move(routing_key)) {
    if (uri.empty() || _exchange_name.empty() || queue_name.empty() ||
        _routing_key.empty()) {
        throw std::invalid_argument("RabbitMQ publisher configuration is invalid");
    }

    _loop = ev_loop_new(EVFLAG_AUTO);
    if (_loop == nullptr) {
        throw std::runtime_error("failed to create libev event loop");
    }
    ev_async_init(&_action_watcher, &AmqpMessagePublisher::ProcessPending);
    _action_watcher.data = this;
    ev_async_start(_loop, &_action_watcher);

    try {
        _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
        const AMQP::Address address(uri);
        _connection =
            std::make_unique<AMQP::TcpConnection>(_handler.get(), address);
        _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
        _channel->onError([this](const char* error_message) {
            const std::lock_guard<std::mutex> lock(_state_mutex);
            _usable = false;
            IM_LOG_ERROR("RabbitMQ Channel 异步错误: {}", error_message);
        });
        _channel->declareExchange(_exchange_name, AMQP::direct);
        _channel->declareQueue(queue_name, AMQP::durable);
        _channel->bindQueue(_exchange_name, queue_name, _routing_key);
        _loop_thread = std::thread([this]() { ev_run(_loop, 0); });
    } catch (...) {
        _channel.reset();
        _connection.reset();
        _handler.reset();
        ev_async_stop(_loop, &_action_watcher);
        ev_loop_destroy(_loop);
        _loop = nullptr;
        throw;
    }
} // AmqpMessagePublisher：创建独立 libev 循环并声明 RabbitMQ 4.x 兼容的持久队列与绑定

AmqpMessagePublisher::~AmqpMessagePublisher() {
    {
        const std::lock_guard<std::mutex> lock(_state_mutex);
        _stopping = true;
    }
    if (_loop != nullptr) {
        ev_async_send(_loop, &_action_watcher);
    }
    if (_loop_thread.joinable()) {
        _loop_thread.join();
    }
    _channel.reset();
    _connection.reset();
    _handler.reset();
    if (_loop != nullptr) {
        ev_async_stop(_loop, &_action_watcher);
        ev_loop_destroy(_loop);
        _loop = nullptr;
    }
} // ~AmqpMessagePublisher：通知 libev 退出并按依赖顺序释放 AMQP 连接资源

bool AmqpMessagePublisher::Publish(const std::string& serialized_message) {
    if (serialized_message.empty()) {
        return false;
    }
    auto pending = std::make_shared<PendingPublish>();
    pending->_serialized_message = serialized_message;
    auto result = pending->_result.get_future();
    {
        const std::lock_guard<std::mutex> lock(_state_mutex);
        if (_loop == nullptr || _stopping || !_usable) {
            return false;
        }
        _pending.push_back(pending);
    }
    ev_async_send(_loop, &_action_watcher);
    return result.get();
} // Publish：序列化调用 AMQP-CPP publish 并直接返回课程 2B 的本地接受结果

void AmqpMessagePublisher::ProcessPending(
    struct ev_loop* loop,
    ev_async* watcher,
    int revents) {
    static_cast<void>(loop);
    static_cast<void>(revents);
    auto* publisher = static_cast<AmqpMessagePublisher*>(watcher->data);
    if (publisher != nullptr) {
        publisher->DrainPending();
    }
} // ProcessPending：在 libev 线程中转交待发布任务

void AmqpMessagePublisher::DrainPending() {
    std::deque<std::shared_ptr<PendingPublish>> pending;
    bool stopping = false;
    {
        const std::lock_guard<std::mutex> lock(_state_mutex);
        pending.swap(_pending);
        stopping = _stopping;
    }

    for (const auto& item : pending) {
        bool published = false;
        if (!stopping && _channel != nullptr && _channel->usable()) {
            try {
                published = _channel->publish(
                    _exchange_name,
                    _routing_key,
                    item->_serialized_message);
            } catch (const std::exception& exception) {
                IM_LOG_ERROR("RabbitMQ 本地发布异常: {}", exception.what());
            }
        }
        item->_result.set_value(published);
    }

    if (stopping) {
        ev_break(_loop, EVBREAK_ALL);
    }
} // DrainPending：在唯一事件线程中执行 publish、回填本地结果并处理停机

} // namespace im::rabbitmq
