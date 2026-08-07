#include "im/etcd/registry.h"

namespace im::etcd {

Registry::Registry(const std::string& host)
    : _client(std::make_shared<::etcd::Client>(host)),
      _keep_alive(_client->leasekeepalive(3).get()),
      _lease_id(_keep_alive->Lease()) {
} // Registry：创建 etcd 客户端并申请 3 秒 TTL 的租约续期器

bool Registry::Register(const std::string& key, const std::string& value) {
    const auto response = _client->put(key, value, _lease_id).get();
    return response.is_ok();
} // Register：带租约写入服务 key，返回是否写入成功

Registry::~Registry() {
    _keep_alive->Cancel();
} // Registry 析构：撤销租约，主动下线

} // namespace im::etcd
