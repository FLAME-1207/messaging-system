#include "im/etcd/discovery.h"

#include <etcd/Response.hpp>

#include <utility>

namespace im::etcd {

Discovery::Discovery(const std::string& host,
                     const std::string& base_dir,
                     const NotifyCallback& online_callback,
                     const NotifyCallback& offline_callback)
    : _online_callback(online_callback),
      _offline_callback(offline_callback),
      _client(std::make_shared<::etcd::Client>(host)) {
    // 先全量拉取已有服务，再启动 Watcher，避免 Watch 建立前的注册丢失或重复
    const auto response = _client->ls(base_dir).get();
    if (!response.is_ok()) {
        return; // ls 失败只跳过全量快照，Watch 仍继续监控后续变化
    }
    const int size = static_cast<int>(response.keys().size());
    for (int i = 0; i < size; ++i) {
        if (_online_callback) {
            _online_callback(response.key(i), response.value(i).as_string());
        }
    }

    _watcher = std::make_shared<::etcd::Watcher>(
        *_client, base_dir,
        [this](const ::etcd::Response& event) { HandleResponse(event); },
        true);
} // Discovery：先 ls 全量再 Watch 增量，监控 base_dir 前缀下的服务变化

void Discovery::HandleResponse(const ::etcd::Response& response) {
    if (!response.is_ok()) {
        return;
    }
    for (const auto& event : response.events()) {
        if (event.event_type() == ::etcd::Event::EventType::PUT) {
            if (_online_callback) {
                _online_callback(event.kv().key(), event.kv().as_string());
            }
        } else if (event.event_type() == ::etcd::Event::EventType::DELETE_) {
            if (_offline_callback) {
                _offline_callback(event.prev_kv().key(), event.prev_kv().as_string());
            }
        }
    }
} // HandleResponse：PUT 触发上线回调，DELETE_ 触发下线回调

Discovery::~Discovery() {
    if (_watcher) {
        _watcher->Cancel();
    }
} // Discovery 析构：取消 Watcher，停止监控

} // namespace im::etcd
