# Etcd 注册发现模块学习说明

> 权威基线：老师仓库固定提交 `0238559` 的 `code/server/common/etcd.hpp`、`code/server/example/example/rpc/registry.cc`、`discovery.cc` 与各服务使用点。本阶段建立 `common/etcd/`：服务注册（Registry）、服务发现与上下线（Discovery）。这是第一个需要真实外部服务（Etcd）与第三方库（etcd-cpp-apiv3）的公共模块。

## 1. 它在系统中的位置

每个服务启动时把自己的地址写入 Etcd，调用方（如网关要转发给 user 服务）从 Etcd 发现服务地址并建立连接。Etcd 是"寻址表"：

```text
服务 A ──注册──▶ /service/user/user1 = 10.0.0.235:10002 ──▶ 服务 B 发现
服务 A 崩溃 ──租约过期──▶ key 自动删除 ──▶ 服务 B 收到下线事件
```

## 2. key/value 设计

| 项 | 约定 | 示例 |
|---|---|---|
| 根目录 | `/service` | 所有服务统一前缀 |
| key | `/service/<服务名>/<instance_id>` | `/service/user/user1` |
| value | `ip:port`（外部可访问地址） | `10.0.0.235:10002` |
| 发现 | 监控 `/service`（递归）或 `/service/<服务名>` 前缀 | Watcher 前缀模式 |

## 3. Registry（注册客户端）

```cpp
Registry(host):                       // etcd::Client(host)
    _client(...),
    _keep_alive(_client->leasekeepalive(3).get()),   // 3 秒 TTL 租约续期器
    _lease_id(_keep_alive->Lease()) {}               // 取出租约 ID
registry(key, val):
    _client->put(key, val, _lease_id).get()          // 带租约写入
~Registry(): _keep_alive->Cancel()                   // 撤销租约 → 立即下线
```

关键点：
- **租约（lease）**：key 与租约绑定，`leasekeepalive(3)` 让 etcd-cpp-apiv3 后台每 3 秒续期一次；
- **崩溃自动下线**：进程崩溃 → 续期停止 → 租约超时（默认 TTL 内未续期）→ Etcd 删除 key；
- **析构主动下线**：正常退出时 `Cancel()` 撤销租约，key 立即删除。

## 4. Discovery（发现客户端）

```cpp
Discovery(host, basedir, put_cb, del_cb):
    _client(host)
    1) resp = _client->ls(basedir)     // 全量拉取当前已有 key
       遍历 → put_cb(key, value)
    2) _watcher = Watcher(*_client, basedir, callback, true)  // 递归监听
callback(resp):
    for ev in resp.events():
        PUT     → put_cb(ev.kv().key(), ev.kv().as_string())     // 上线
        DELETE_ → del_cb(ev.prev_kv().key(), ev.prev_kv().as_string())  // 下线
~Discovery(): _watcher->Cancel()
```

关键点：
- **先全量后增量**：先 `ls` 拿到已有服务，再 Watch 拿后续变化，避免"注册发生在 Watch 建立前"丢失；
- **上下线回调**：PUT 事件 = 新实例上线；DELETE_ 事件 = 实例下线（租约过期或主动撤销）。回调由调用方绑定（下一项任务中绑定到 brpc Channel 管理器）；
- `ls` 失败只记日志不终止（容错），Watcher 失败会持续收到错误事件。

## 5. 环境前提（本模块特有的验收依赖）

- **etcd-cpp-apiv3 库**：提供 `etcd/Client.hpp`、`KeepAlive`、`Watcher`；链接 `-letcd-cpp-api`。Ubuntu 22.04 **无 apt 包**，需源码编译：
  ```bash
  sudo apt-get install -y libboost-all-dev libssl-dev libgrpc-dev libgrpc++-dev \
      libprotobuf-dev protobuf-compiler-grpc libcpprest-dev
  git clone https://github.com/etcd-cpp-apiv3/etcd-cpp-apiv3.git
  cd etcd-cpp-apiv3 && mkdir -p build && cd build
  cmake .. -DCMAKE_BUILD_TYPE=Release
  make -j2 && sudo make install   # 安装到 /usr/local，头文件 /usr/local/include/etcd/Client.hpp
  ```
- **Etcd 服务**：apt 安装 `etcd-server`（universe 源），脚本自动检测 2379 端口，未监听则拉起临时实例并自动清理；
- 依赖与项目固定 protobuf 3.12.4 一致（Ubuntu jammy 的 `libprotobuf-dev` 即 3.12.4）。

## 6. 本仓库实现方案

```text
common/etcd/include/im/etcd/registry.h    # im::etcd::Registry：注册客户端
common/etcd/include/im/etcd/discovery.h   # im::etcd::Discovery：发现客户端
common/etcd/CMakeLists.txt                # im_etcd 静态库，链接 etcd-cpp-apiv3
tests/etcd_registry_discovery_test.cpp    # 集成测试：注册→发现→下线
```

- 命名空间 `im::etcd`，对齐老师 `Registry`/`Discovery` 语义，保留简体中文函数尾注释；
- 测试（需本地 Etcd）：注册后 Discovery `ls` 能发现；撤销租约后能收到下线事件；`vcode`/格式不涉及；
- 本任务不实现 brpc Channel 管理（下一项任务），Discovery 回调由测试直接接收验证。

## 7. 本次任务范围

输出学习说明、同步任务/路线文档；实现阶段在功能分支落地 `common/etcd/` 与集成测试，Ubuntu 安装依赖并启动 Etcd 后走正式验收。不实现业务服务，不实现 Channel 管理，不修改已验收协议。
