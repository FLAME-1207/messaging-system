#pragma once

#include <brpc/channel.h>

#include "im/logging/logger.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace im::rpc {

// 单个服务的信道管理类：把一个服务的多个节点地址统一成可轮转选择的 brpc Channel 池
class ServiceChannel {
public:
    using ptr = std::shared_ptr<ServiceChannel>;
    using ChannelPtr = std::shared_ptr<brpc::Channel>;

    explicit ServiceChannel(const std::string& name)
        : _index(0), _service_name(name) {
    } // ServiceChannel：创建以服务名标识、轮转下标从 0 开始的信道池

    // 服务上线了一个节点，则调用 append 新增信道
    void append(const std::string& host) {
        auto channel = std::make_shared<brpc::Channel>();
        brpc::ChannelOptions options;
        options.connect_timeout_ms = -1;
        options.timeout_ms = -1;
        options.max_retry = 3;
        options.protocol = "baidu_std";
        if (channel->Init(host.c_str(), &options) != 0) {
            IM_LOG_ERROR("初始化{}-{}信道失败!", _service_name, host);
            return;
        }
        std::unique_lock<std::mutex> lock(_mutex);
        _hosts.insert(std::make_pair(host, channel));
        _channels.push_back(channel);
    } // append：初始化到指定节点的 brpc 信道并加入轮转名单与地址索引

    // 服务下线了一个节点，则调用 remove 释放信道
    void remove(const std::string& host) {
        std::unique_lock<std::mutex> lock(_mutex);
        auto it = _hosts.find(host);
        if (it == _hosts.end()) {
            IM_LOG_WARN("{}-{}节点删除信道时，没有找到信道信息!", _service_name, host);
            return;
        }
        for (auto vit = _channels.begin(); vit != _channels.end(); ++vit) {
            if (*vit == it->second) {
                _channels.erase(vit);
                break;
            }
        }
        _hosts.erase(it);
    } // remove：按地址从索引找到信道并从轮转名单中删除对应节点

    // 通过 RR 轮转策略，获取一个 Channel 用于发起对应服务的 RPC 调用
    ChannelPtr choose() {
        std::unique_lock<std::mutex> lock(_mutex);
        if (_channels.empty()) {
            IM_LOG_ERROR("当前没有能够提供 {} 服务的节点！", _service_name);
            return ChannelPtr();
        }
        const std::size_t idx = static_cast<std::size_t>(_index++) % _channels.size();
        return _channels[idx];
    } // choose：按轮转下标取模返回下一个可用信道，池空时返回空指针

private:
    std::mutex _mutex;
    int32_t _index;                             // 当前轮转下标计数器
    std::string _service_name;                  // 服务名称
    std::vector<ChannelPtr> _channels;          // 当前服务对应的信道集合（负责按序号轮转）
    std::unordered_map<std::string, ChannelPtr> _hosts; // 主机地址与信道映射（负责按地址定位删除）
};

// 总体的服务信道管理类：按服务名管理多个 ServiceChannel，只跟进已声明的服务
class ServiceManager {
public:
    using ptr = std::shared_ptr<ServiceManager>;

    ServiceManager() = default;

    // 获取指定服务的节点信道
    ServiceChannel::ChannelPtr choose(const std::string& service_name) {
        std::unique_lock<std::mutex> lock(_mutex);
        auto sit = _services.find(service_name);
        if (sit == _services.end()) {
            IM_LOG_ERROR("当前没有能够提供 {} 服务的节点！", service_name);
            return ServiceChannel::ChannelPtr();
        }
        return sit->second->choose();
    } // choose：取出指定服务的信道池并轮转选择一个可用的 brpc 信道

    // 先声明，我关注哪些服务的上下线，不关心的就不需要管理了
    void declared(const std::string& service_name) {
        std::unique_lock<std::mutex> lock(_mutex);
        _follow_services.insert(service_name);
    } // declared：把服务名登记为需要跟随其上下线并管理的服务

    // 服务上线时调用的回调接口，将服务节点管理起来
    void onServiceOnline(const std::string& service_instance, const std::string& host) {
        const std::string service_name = GetServiceName(service_instance);
        ServiceChannel::ptr service;
        {
            std::unique_lock<std::mutex> lock(_mutex);
            if (_follow_services.find(service_name) == _follow_services.end()) {
                IM_LOG_DEBUG("{}-{} 服务上线了，但是当前并不关心！", service_name, host);
                return;5
            }
            auto sit = _services.find(service_name);
            if (sit == _services.end()) {
                service = std::make_shared<ServiceChannel>(service_name);
                _services.insert(std::make_pair(service_name, service));
            } else {
                service = sit->second;
            }
        }
        if (!service) {
            IM_LOG_ERROR("新增 {} 服务管理节点失败！", service_name);
            return;
        }
        service->append(host);
        IM_LOG_DEBUG("{}-{} 服务上线新节点，进行添加管理！", service_name, host);
    } // onServiceOnline：已声明服务上线时创建或复用信道池并追加新节点

    // 服务下线时调用的回调接口，从服务信道管理中，删除指定节点信道
    void onServiceOffline(const std::string& service_instance, const std::string& host) {
        const std::string service_name = GetServiceName(service_instance);
        ServiceChannel::ptr service;
        {
            std::unique_lock<std::mutex> lock(_mutex);
            if (_follow_services.find(service_name) == _follow_services.end()) {
                IM_LOG_DEBUG("{}-{} 服务下线了，但是当前并不关心！", service_name, host);
                return;
            }
            auto sit = _services.find(service_name);
            if (sit == _services.end()) {
                IM_LOG_WARN("删除{}服务节点时，没有找到管理对象", service_name);
                return;
            }
            service = sit->second;
        }
        service->remove(host);
        IM_LOG_DEBUG("{}-{} 服务下线节点，进行删除管理！", service_name, host);
    } // onServiceOffline：已声明服务下线时从对应信道池中移除该节点

private:
    // 从 Etcd 实例 key（/service/服务名/实例id）中提取服务名
    static std::string GetServiceName(const std::string& service_instance) {
        const auto pos = service_instance.find_last_of('/');
        if (pos == std::string::npos) {
            return service_instance;
        }
        return service_instance.substr(0, pos);
    } // GetServiceName：取实例 key 最后一个斜杠之前的字符串作为服务名

    std::mutex _mutex;
    std::unordered_set<std::string> _follow_services;              // 声明关注的服务器名集合
    std::unordered_map<std::string, ServiceChannel::ptr> _services; // 服务名到信道池的映射
};

} // namespace im::rpc
