#pragma once

#include <etcd/Client.hpp>
#include <etcd/Watcher.hpp>

#include <functional>
#include <memory>
#include <string>

namespace im::etcd {

// Discovery：服务发现客户端。
// 构造时先 ls 全量拉取已有服务并触发上线回调，再启动递归 Watcher 监控增量变化；
// PUT 事件触发上线回调，DELETE_ 事件触发下线回调。
class Discovery {
public:
    using ptr = std::shared_ptr<Discovery>;
    using NotifyCallback = std::function<void(const std::string& key, const std::string& value)>;

    // Discovery：host 为 Etcd 地址，base_dir 为监控根目录，回调分别处理上下线
    Discovery(const std::string& host,
              const std::string& base_dir,
              const NotifyCallback& online_callback,
              const NotifyCallback& offline_callback);

    // Discovery 析构：取消 Watcher，停止监控
    ~Discovery();

    Discovery(const Discovery&) = delete;
    Discovery& operator=(const Discovery&) = delete;

private:
    // HandleResponse：处理 Watcher 事件，PUT 触发上线回调，DELETE_ 触发下线回调
    void HandleResponse(const ::etcd::Response& response);

    NotifyCallback _online_callback;
    NotifyCallback _offline_callback;
    std::shared_ptr<::etcd::Client> _client;
    std::shared_ptr<::etcd::Watcher> _watcher;
};

} // namespace im::etcd
