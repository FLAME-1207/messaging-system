# brpc Channel 管理模块学习说明

> 权威基线：老师仓库固定提交 `0238559` 的 `code/server/common/channel.hpp`。本阶段建立 `common/channel/`（`im::rpc::ServiceChannel` + `im::rpc::ServiceManager`），把 Etcd 发现到的服务节点转成可发起 RPC 调用的 brpc Channel 池。这是"发现"到"调用"的最后一环。

## 1. 它在系统中的位置

```text
Etcd Discovery 回调                  ServiceManager             ServiceChannel
onServiceOnline(key, host) ──▶ 关注? ──▶ append(host) ──▶ 建 brpc::Channel
onServiceOffline(key, host) ──▶ 关注? ──▶ remove(host) ──▶ 删 Channel
业务调用方: choose("user") ──▶ RR 轮转 ──▶ 返回一个 Channel ──▶ 发 RPC
```

## 2. ServiceChannel：单个服务的信道池

```cpp
append(host):
    新建 brpc::Channel，选项：
        connect_timeout_ms = -1    // 无限重连
        timeout_ms         = -1    // 不设超时（业务层控制）
        max_retry          = 3     // 失败重试 3 次
        protocol           = "baidu_std"  // brpc 默认协议
    Init(host) 失败 → 记日志丢弃
    加入 _hosts[host]=channel、_channels.push_back(channel)

remove(host):
    _hosts.find(host) 找不到 → 记警告返回
    从 _channels 中按指针位置删除，再 erase _hosts

choose():
    空池 → 记错误返回空指针
    idx = _index++ % _channels.size()   // RR 轮转
```

关键点：
- **双结构**：`_channels`（vector）负责轮转遍历选节点；`_hosts`（map host→channel）负责按地址 O(1) 定位删除，以及去重查询；
- **协议固定 baidu_std**：与老师服务端 `BRPC` 默认协议一致，客户端服务端必须匹配；
- `max_retry=3` 表示单次 RPC 失败最多重试 3 次（幂等场景才安全）。

## 3. ServiceManager：跨服务的总管理

```cpp
declared(service_name):      // 声明关注的服务，加入 _follow_services
onServiceOnline(key, host):  // 从 key 提取服务名 → 未关注则忽略 → 取/建 ServiceChannel → append
onServiceOffline(key, host): // 同上 → remove
choose(service_name):        // 取对应 ServiceChannel 轮转一个 Channel
getServiceName(key):         // key 取最后一个 '/' 之前 → /service/user/user1 → /service/user
```

关键点：
- **按需关注**：`declared` 声明哪些服务要管理；不关注的服务上线/下线直接忽略（记 debug），避免为不需要的服务建 Channel；
- **回调签名与 Etcd Discovery 完全对应**：`onServiceOnline`/`onServiceOffline` 可直接作为 `im::etcd::Discovery` 的在线/离线回调；
- `getServiceName` 把 Etcd key `/service/user/user1` 归一成服务名 `/service/user`，与 `declared` 的名字匹配。

## 4. 本仓库实现方案

```text
common/channel/include/im/rpc/channel.h   # header-only：ServiceChannel + ServiceManager
tests/channel_manager_test.cpp            # 单元测试：生命周期、轮转、关注过滤
```

- 命名空间 `im::rpc`，对齐老师 `ServiceChannel`/`ServiceManager` 语义，保留简体中文函数尾注释；
- 日志用项目 `im::logging`；
- 测试在测试内起一个 brpc echo server（复用已验证的 brpc 设施），验证：append 后 choose 可用、多节点 RR 轮转命中不同 Channel、remove 后 choose 返回空、未 declared 的服务上下线被忽略；
- 本任务不接入任何业务服务，不修改 Etcd/协议/业务代码。

## 5. 本次任务范围

输出学习说明、同步任务/路线文档；实现阶段在功能分支落地 `common/channel/` 与测试，Ubuntu 正式验收后 fast-forward 合并。不实现统一服务骨架，不修改已验收模块。
