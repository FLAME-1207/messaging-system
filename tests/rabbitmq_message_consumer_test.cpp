#include "im/rabbitmq/amqp_message_consumer.h"
#include "im/rabbitmq/amqp_message_publisher.h"

#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <ev.h>
#include <gtest/gtest.h>

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace {

struct RabbitTopology {
    std::string _exchange;
    std::string _queue;
    std::string _routing_key;
};

RabbitTopology MakeRabbitTopology(const std::string& suffix) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::string base = "im_message_consumer_" +
        std::to_string(::getpid()) + "_" + std::to_string(nonce) + "_" + suffix;
    return {base + "_exchange", base + "_queue", base + "_route"};
} // MakeRabbitTopology：生成进程与时间隔离的 RabbitMQ 测试交换机、队列和路由键

void CleanupRabbitTopology(
    const std::string& uri,
    const RabbitTopology& topology) {
    struct ev_loop* loop = ev_loop_new(EVFLAG_AUTO);
    if (loop == nullptr) {
        return;
    }
    try {
        AMQP::LibEvHandler handler(loop);
        AMQP::TcpConnection connection(&handler, AMQP::Address(uri));
        AMQP::TcpChannel channel(&connection);
        channel.removeQueue(topology._queue);
        channel.removeExchange(topology._exchange);
        ev_timer timeout;
        ev_timer_init(
            &timeout,
            [](struct ev_loop* active_loop, ev_timer* watcher, int revents) {
                static_cast<void>(watcher);
                static_cast<void>(revents);
                ev_break(active_loop, EVBREAK_ALL);
            },
            0.3,
            0.0); // cleanup_timeout：给删除队列与交换机帧留出受限发送时间
        ev_timer_start(loop, &timeout);
        ev_run(loop, 0);
        ev_timer_stop(loop, &timeout);
    } catch (...) {
    }
    ev_loop_destroy(loop);
} // CleanupRabbitTopology：通过短生命周期 AMQP 连接精确删除本测试拓扑

class RabbitTopologyGuard {
public:
    RabbitTopologyGuard(std::string uri, RabbitTopology topology)
        : _uri(std::move(uri)),
          _topology(std::move(topology)) {
    } // RabbitTopologyGuard：保存待清理的独立 RabbitMQ 测试拓扑

    ~RabbitTopologyGuard() {
        CleanupRabbitTopology(_uri, _topology);
    } // ~RabbitTopologyGuard：无论断言结果如何都尝试删除当前测试拓扑

    const RabbitTopology& topology() const {
        return _topology;
    } // topology：返回当前测试拓扑名称

private:
    std::string _uri;
    RabbitTopology _topology;
};

class DeliverySignal {
public:
    void Deliver(std::string message) {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _message = std::move(message);
            _delivered = true;
        }
        _condition.notify_all();
    } // Deliver：保存消费到的消息并唤醒等待线程

    bool WaitFor(
        const std::string& expected,
        std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(_mutex);
        return _condition.wait_for(
                   lock, timeout, [this]() { return _delivered; }) &&
            _message == expected;
    } // WaitFor：限时等待消费者收到并比对目标字节

private:
    std::mutex _mutex;
    std::condition_variable _condition;
    bool _delivered{false};
    std::string _message;
};

class NoAckProbe {
public:
    NoAckProbe(const std::string& uri, const RabbitTopology& topology)
        : _loop(ev_loop_new(EVFLAG_AUTO)) {
        if (_loop == nullptr) {
            throw std::runtime_error("failed to create RabbitMQ probe loop");
        }
        ev_async_init(&_stop_watcher, &NoAckProbe::StopLoop);
        ev_async_start(_loop, &_stop_watcher);
        try {
            _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
            _connection = std::make_unique<AMQP::TcpConnection>(
                _handler.get(), AMQP::Address(uri));
            _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
            _channel->onError([this](const char* error_message) {
                SetFailure(error_message);
            });
            _channel->declareExchange(topology._exchange, AMQP::direct);
            _channel->declareQueue(topology._queue, AMQP::durable);
            _channel->bindQueue(
                topology._exchange, topology._queue, topology._routing_key);
            _channel->consume(topology._queue, AMQP::noack)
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
                .onError([this](const char* error_message) {
                    SetFailure(error_message);
                });
            _thread = std::thread([this]() { ev_run(_loop, 0); });
        } catch (...) {
            _channel.reset();
            _connection.reset();
            _handler.reset();
            ev_async_stop(_loop, &_stop_watcher);
            ev_loop_destroy(_loop);
            _loop = nullptr;
            throw;
        }
    } // NoAckProbe：建立测试后置 noack 消费者以探测队列是否仍有残留消息

    ~NoAckProbe() {
        if (_loop != nullptr) {
            ev_async_send(_loop, &_stop_watcher);
        }
        if (_thread.joinable()) {
            _thread.join();
        }
        _channel.reset();
        _connection.reset();
        _handler.reset();
        if (_loop != nullptr) {
            ev_async_stop(_loop, &_stop_watcher);
            ev_loop_destroy(_loop);
            _loop = nullptr;
        }
    } // ~NoAckProbe：停止后置探针并释放 AMQP 资源

    bool WaitReady(std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(_mutex);
        return _condition.wait_for(
                   lock, timeout, [this]() { return _ready || _failed; }) &&
            _ready && !_failed;
    } // WaitReady：限时等待后置探针订阅成功

    bool WaitForAnyMessage(std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(_mutex);
        return _condition.wait_for(
                   lock,
                   timeout,
                   [this]() { return !_message.empty() || _failed; }) &&
            !_failed && !_message.empty();
    } // WaitForAnyMessage：限时判断队列中是否出现未被前置消费者 ACK 的消息

    std::string error_message() const {
        const std::lock_guard<std::mutex> lock(_mutex);
        return _error_message;
    } // error_message：返回后置探针异步错误

private:
    static void StopLoop(
        struct ev_loop* loop,
        ev_async* watcher,
        int revents) {
        static_cast<void>(watcher);
        static_cast<void>(revents);
        ev_break(loop, EVBREAK_ALL);
    } // StopLoop：退出后置探针 libev 循环

    void SetReady() {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _ready = true;
        }
        _condition.notify_all();
    } // SetReady：记录后置探针已成功订阅

    void SetMessage(std::string message) {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _message = std::move(message);
        }
        _condition.notify_all();
    } // SetMessage：保存后置探针收到的残留消息

    void SetFailure(const char* error_message) {
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            _failed = true;
            _error_message = error_message == nullptr ? "unknown" : error_message;
        }
        _condition.notify_all();
    } // SetFailure：记录探针异步故障并唤醒等待线程

    struct ev_loop* _loop;
    ev_async _stop_watcher;
    std::unique_ptr<AMQP::LibEvHandler> _handler;
    std::unique_ptr<AMQP::TcpConnection> _connection;
    std::unique_ptr<AMQP::TcpChannel> _channel;
    std::thread _thread;
    mutable std::mutex _mutex;
    std::condition_variable _condition;
    bool _ready{false};
    bool _failed{false};
    std::string _message;
    std::string _error_message;
};

void VerifyOneBAck(bool throw_from_callback) {
    const char* uri_value = std::getenv("IM_RABBITMQ_URI");
    if (uri_value == nullptr || std::string(uri_value).empty()) {
        GTEST_SKIP() << "未设置 IM_RABBITMQ_URI，跳过真实 RabbitMQ 1B 消费测试";
    }
    const std::string uri(uri_value);
    RabbitTopologyGuard topology_guard(
        uri,
        MakeRabbitTopology(throw_from_callback ? "throw" : "normal"));
    const RabbitTopology& topology = topology_guard.topology();
    DeliverySignal signal;
    const std::string body = throw_from_callback ? "throw-body" : "normal-body";

    {
        im::rabbitmq::AmqpMessageConsumer consumer(
            uri, topology._exchange, topology._queue, topology._routing_key);
        ASSERT_TRUE(consumer.Start(
            [&signal, throw_from_callback](const std::string& message) {
                signal.Deliver(message);
                if (throw_from_callback) {
                    throw std::runtime_error("expected callback failure");
                }
            })); // message_callback：按测试场景正常返回或在记录交付后主动抛异常
        im::rabbitmq::AmqpMessagePublisher publisher(
            uri, topology._exchange, topology._queue, topology._routing_key);
        ASSERT_TRUE(publisher.Publish(body));
        ASSERT_TRUE(signal.WaitFor(body, std::chrono::seconds(5)));
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    NoAckProbe probe(uri, topology);
    ASSERT_TRUE(probe.WaitReady(std::chrono::seconds(5)))
        << probe.error_message();
    EXPECT_FALSE(probe.WaitForAnyMessage(std::chrono::milliseconds(600)))
        << "1B 回调返回后消息仍留在队列中";
} // VerifyOneBAck：发布真实消息并用后置探针验证正常或异常回调后队列均已 ACK 清空

TEST(RabbitMessageConsumerIntegrationTest, AcksAfterNormalCallback) {
    VerifyOneBAck(false);
} // AcksAfterNormalCallback：验证真实 RabbitMQ 正常业务回调返回后按 1B ACK

TEST(RabbitMessageConsumerIntegrationTest, AcksAfterThrowingCallback) {
    VerifyOneBAck(true);
} // AcksAfterThrowingCallback：验证业务异常被隔离后仍按 1B ACK 且不重投

} // namespace
