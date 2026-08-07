#pragma once

#include <etcd/Client.hpp>
#include <etcd/KeepAlive.hpp>
#include <etcd/Response.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace im::etcd {

// Registry：服务注册客户端。
// 构造时向 Etcd 申请 3 秒 TTL 的租约续期器，Register 把服务 key 与租约绑定写入；
// 进程崩溃时续期停止，租约过期后 Etcd 自动删除 key 实现被动下线；
// 析构撤销租约实现主动下线。
class Registry {
public:
    using ptr = std::shared_ptr<Registry>;

    explicit Registry(const std::string& host);

    // Register：带租约写入服务 key，返回是否写入成功
    bool Register(const std::string& key, const std::string& value);

    // Registry 析构：撤销租约，主动下线
    ~Registry();

    Registry(const Registry&) = delete;
    Registry& operator=(const Registry&) = delete;

private:
    std::shared_ptr<::etcd::Client> _client;
    std::shared_ptr<::etcd::KeepAlive> _keep_alive;
    std::uint64_t _lease_id;
};

} // namespace im::etcd
