#include "im/rabbitmq/amqp_message_publisher.h"

#include "base.pb.h"

#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <ev.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace {

class TestRabbitConsumer {
public:
    TestRabbitConsumer(
        const std::string& uri,
        std::string exchange_name,
        std::string queue_name,
        std::string routing_key)
        : _loop(ev_loop_new(EVFLAG_AUTO)),
          _exchange_name(std::move(exchange_name)),
          _queue_name(std::move(queue_name)),
          _routing_key(std::move(routing_key)) {
        if (_loop == nullptr) {
            throw std::runtime_error("failed to create RabbitMQ test loop");
        }
        ev_async_init(&_stop_watcher, &TestRabbitConsumer::StopLoop);
        ev_async_start(_loop, &_stop_watcher);
        try {
            _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
            _connection = std::make_unique<AMQP::TcpConnection>(
                _handler.get(), AMQP::Address(uri));
            _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
            _channel->onError([this](const char* message) {
                SetFailure(message);
            });
            _channel->declareExchange(_exchange_name, AMQP::direct);
            _channel->declareQueue(_queue_name, AMQP::durable);
            _channel->bindQueue(
                _exchange_name, _queue_name, _routing_key);
            _channel->purgeQueue(_queue_name);
            _channel->consume(_queue_name, AMQP::noack)
                .onSuccess([this](const auto& consumer_tag) {
                    static_cast<void>(consumer_tag);
                    SetReady();
                })
                .onReceived([this](
                    const AMQP::Message& message,
                    std::uint64_t delivery_tag,
                    bool redelivered) {
                    static_cast<void>(delivery_tag);
                    static_cast<void>(redelivered);
                    SetMessage(std::string(message.body(), message.bodySize()));
                })
                .onError([this](const char* message) {
                    SetFailure(message);
                });
            _loop_thread = std::thread([this]() { ev_run(_loop, 0); });
        } catch (...) {
            _channel.reset();
            _connection.reset();
            _handler.reset();
            ev_async_stop(_loop, &_stop_watcher);
            ev_loop_destroy(_loop);
            _loop = nullptr;
            throw;
        }
    } // TestRabbitConsumer：创建真实 RabbitMQ 消费者并以持久属性声明、清空固定测试队列

    ~TestRabbitConsumer() {
        if (_loop != nullptr) {
            ev_async_send(_loop, &_stop_watcher);
        }
        if (_loop_thread.joinable()) {
            _loop_thread.join();
        }
        _channel.reset();
        _connection.reset();
        _handler.reset();
        if (_loop != nullptr) {
            ev_async_stop(_loop, &_stop_watcher);
            ev_loop_destroy(_loop);
            _loop = nullptr;
        }
    } // ~TestRabbitConsumer：停止测试事件循环并释放 AMQP 资源

    bool WaitUntilReady(std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(_mutex);
        return _condition.wait_for(
                   lock, timeout, [this]() { return _ready || _failed; }) &&
            _ready && !_failed;
    } // WaitUntilReady：限时等待队列消费订阅就绪

    bool WaitForMessage(
        const std::string& expected,
        std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(_mutex);
        return _condition.wait_for(
                   lock,
                   timeout,
                   [this]() { return !_message.empty() || _failed; }) &&
            !_failed && _message == expected;
    } // WaitForMessage：限时等待并比对 RabbitMQ 实际投递的字节

    std::string error_message() const {
        const std::lock_guard<std::mutex> lock(_mutex);
        return _error_message;
    } // error_message：返回消费者异步错误文本

private:
    static void StopLoop(
        struct ev_loop* loop,
        ev_async* watcher,
        int revents) {
        static_cast<void>(watcher);
        static_cast<void>(revents);
        ev_break(loop, EVBREAK_ALL);
    } // StopLoop：响应测试停机事件并退出 libev 循环

    void SetReady() {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _ready = true;
        }
        _condition.notify_all();
    } // SetReady：记录 RabbitMQ 消费订阅已成功启动

    void SetMessage(std::string message) {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _message = std::move(message);
        }
        _condition.notify_all();
    } // SetMessage：保存真实 Broker 交付的消息字节

    void SetFailure(const char* message) {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _failed = true;
            _error_message = message == nullptr ? "unknown AMQP error" : message;
        }
        _condition.notify_all();
    } // SetFailure：记录 AMQP 异步故障并唤醒测试等待方

    struct ev_loop* _loop;
    ev_async _stop_watcher;
    std::unique_ptr<AMQP::LibEvHandler> _handler;
    std::unique_ptr<AMQP::TcpConnection> _connection;
    std::unique_ptr<AMQP::TcpChannel> _channel;
    std::string _exchange_name;
    std::string _queue_name;
    std::string _routing_key;
    std::thread _loop_thread;
    mutable std::mutex _mutex;
    std::condition_variable _condition;
    bool _ready{false};
    bool _failed{false};
    std::string _message;
    std::string _error_message;
};

TEST(RabbitMessagePublisherIntegrationTest, PublishesSerializedMessageToRealBroker) {
    const char* uri = std::getenv("IM_RABBITMQ_URI");
    if (uri == nullptr || std::string(uri).empty()) {
        GTEST_SKIP() << "未设置 IM_RABBITMQ_URI，跳过真实 RabbitMQ 集成测试";
    }

    constexpr const char* exchange_name = "im_message_transmit_test_exchange";
    constexpr const char* queue_name = "im_message_transmit_test_queue";
    constexpr const char* routing_key = "im_message_transmit_test_route";
    TestRabbitConsumer consumer(uri, exchange_name, queue_name, routing_key);
    ASSERT_TRUE(consumer.WaitUntilReady(std::chrono::seconds(5)))
        << consumer.error_message();

    bite_im::MessageInfo message;
    message.set_message_id("rabbit-message-1");
    message.set_chat_session_id("rabbit-chat-1");
    message.set_timestamp(1700000000);
    message.mutable_sender()->set_user_id("rabbit-user-1");
    message.mutable_message()->set_message_type(bite_im::STRING);
    message.mutable_message()->mutable_string_message()->set_content(
        "RabbitMQ 真实投递");
    const std::string serialized_message = message.SerializeAsString();

    im::rabbitmq::AmqpMessagePublisher publisher(
        uri, exchange_name, queue_name, routing_key);
    ASSERT_TRUE(publisher.Publish(serialized_message));
    EXPECT_TRUE(consumer.WaitForMessage(
        serialized_message, std::chrono::seconds(5)))
        << consumer.error_message();
} // PublishesSerializedMessageToRealBroker：验证 2B 本地发布后真实 RabbitMQ 队列可收到完整 Protobuf 字节

} // namespace
