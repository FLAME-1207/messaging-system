# 统一服务骨架学习说明

> 权威基线：老师仓库固定提交 `0238559` 的 `code/server/` 下 6 个业务服务（user/speech/file/transmite/message/friend）与网关的启动模板。本阶段把老师"每个服务手写一套"的启动逻辑固化为 `common/service/` 公共骨架，供后续所有正式服务复用；不实现任何具体业务，不接入新依赖。

## 1. 它在系统中的位置

老师 7 个服务虽然职责不同，但启动流程完全一样：

```text
gflags 参数解析 → 初始化日志 → 逐个构造依赖对象 → 创建 brpc Server 并注册 RPC → 向 Etcd 注册本实例 → 阻塞等待退出信号
```

老师先实现语音和文件服务，正是因为它们依赖最少，最方便验证这套"参数解析 → 依赖构造 → brpc Server → Etcd 注册"的搭建方式。我们先把这套模板固化成一个公共模块，之后每个服务只需"提供自己的依赖构造 + 业务 Service"，骨架部分不再重复写。

## 2. 老师的统一启动模板

以依赖最少的语音服务为例（`speech_server.cc` 的 `main` + `speech_server.hpp`）：

```cpp
int main(int argc, char *argv[]) {
    google::ParseCommandLineFlags(&argc, &argv, true);   // 1. 解析命令行 / .conf 文件参数
    bite_im::init_logger(FLAGS_run_mode, FLAGS_log_file, FLAGS_log_level);  // 2. 初始化日志
    bite_im::SpeechServerBuilder builder;                // 3. 声明一个"组装器"
    builder.make_asr_object(...);                        //    逐个构造依赖对象
    builder.make_reg_object(FLAGS_registry_host,
        FLAGS_base_service + FLAGS_instance_name,        //    service key = base + instance
        FLAGS_access_host);                              //    注册值 = 本实例对外地址
    builder.make_rpc_server(FLAGS_listen_port, FLAGS_rpc_timeout, FLAGS_rpc_threads);
    auto server = builder.build();                       // 4. 完整性校验后组装出 Server
    server->start();                                     // 5. 阻塞运行，直到退出信号
    return 0;
}
```

user_server、file_server、transmite_server、message_server、friend_server 的 `main` 结构完全一致，只是 `make_xxx` 数量和顺序不同（ES/MySQL/Redis/短信/服务发现等）。

## 3. 三个关键对象

### Server 类（运行对象）

只保存各依赖的 `shared_ptr` 和 `_rpc_server`，唯一对外动作是：

```cpp
void start() { _rpc_server->RunUntilAskedToQuit(); }  // start：阻塞运行直到收到退出信号
```

### Builder 类（组装对象）

- 每个 `make_xxx_object` 方法负责构造一个依赖；
- `make_rpc_server` 是核心：先逐个检查前置依赖（缺失就 `abort()`），再 `AddService`、设置 `ServerOptions`、`Start` 端口；
- `build()` 最后做一遍完整性校验（缺任何模块就 `abort()`），再组装出 Server。

### make_rpc_server 内部顺序（以 user 服务为例）

```cpp
if (!_es_client)  { LOG_ERROR(...); abort(); }   // 前置依赖逐个校验，缺了就立即终止
if (!_mysql_client) { ... abort(); }
if (!_redis_client) { ... abort(); }
if (!_mm_channels)  { ... abort(); }
if (!_dms_client)   { ... abort(); }
_rpc_server = std::make_shared<brpc::Server>();
int ret = _rpc_server->AddService(new UserServiceImpl(...),
    brpc::ServiceOwnership::SERVER_OWNS_SERVICE);        // 服务归属 Server 管理
brpc::ServerOptions options;
options.idle_timeout_sec = timeout;                      // 空闲超时（-1 = 不过期）
options.num_threads = num_threads;                       // IO 线程数
ret = _rpc_server->Start(port, &options);                // 绑定端口并开始服务
if (ret == -1) { LOG_ERROR(...); abort(); }
```

`AddService(..., SERVER_OWNS_SERVICE)` 表示 Server 析构时负责释放 Service 对象，避免泄漏。

## 4. gflags 统一参数总表

老师每个服务的 `.cc` 都先 `DEFINE_*` 这些统一参数（各服务再补充自己的特有参数）：

| 参数 | 含义 | 示例 |
|---|---|---|
| `run_mode` | false-调试；true-发布 | `true` |
| `log_file` | 发布模式下日志文件 | `/im/logs/user.log` |
| `log_level` | 日志输出等级 | `0` |
| `registry_host` | Etcd 注册中心地址 | `http://127.0.0.1:2379` |
| `base_service` | 服务监控根目录 | `/service` |
| `instance_name` | 当前实例名称 | `/user_service/instance` |
| `access_host` | 本实例对外访问地址 | `127.0.0.1:10003` |
| `listen_port` | brpc 监听端口 | `10003` |
| `rpc_timeout` | 空闲超时（-1 = 不过期） | `-1` |
| `rpc_threads` | IO 线程数 | `1` |

服务特有参数示例：user 有 `file_service`、`es_host`、`mysql_*`、`redis_*`、`dms_*`；gateway 有 `http_listen_port`、`websocket_listen_port`、六个 `*_service` 服务名。

## 5. 服务注册 key 与注册值

- **注册 key**：`base_service + instance_name`。例如 `/service` + `/user_service/instance` → `/service/user_service/instance`；
- **注册值**：`access_host`，即其他服务发现本实例后要连接的 brpc 地址；
- **使用方**：网关和好友等服务的 `.conf` 里用 `/service/user_service` 这样的服务名去 Etcd 发现，并 `ServiceManager.declared(...)` 关注它（即上一阶段 Channel 管理的"按需关注"来源）。

## 6. 优雅退出与信号处理

`RunUntilAskedToQuit()` 会阻塞调用线程（通常就是 `main`），内部监听并处理退出信号（如 Ctrl+C 触发的 SIGINT、`kill` 触发的 SIGTERM）。收到信号后它返回，`main` 结束，进程退出。

退出时依赖对象开始析构：**我们的 `im::etcd::Registry` 在析构时会撤销注册的租约**，Etcd 侧立即移除本实例的 key，正在 Watch 的其他服务会收到 DELETE 事件，从而把本实例从 Channel 池中下线。这样"服务下线"是自动、干净的，不需要手工删除 key。

## 7. 本仓库实现方案

```text
common/service/include/im/service/options.h   # DECLARE 统一 gflags 参数（声明）
common/service/src/options.cpp                # DEFINE 统一参数 + BuildServiceKey + InitFromFlags
common/service/include/im/service/server.h    # im::service::Server / ServerBuilder 声明
common/service/src/server.cpp                 # Server / ServerBuilder 实现
common/service/CMakeLists.txt                 # im_service 静态库（im::service）
tests/service_skeleton_test.cpp               # 4 项高价值测试
```

- `Server`：`Start()` = `RunUntilAskedToQuit()`（阻塞，生产入口）；`Stop()` 停止 brpc Server 并等待工作线程退出；析构时先 `Stop()` 再让成员析构，`Registry` 析构自动撤销租约；
- `ServerBuilder`：`make_rpc_server(service, port, timeout, num_threads)` 与老师对齐（`AddService(SERVER_OWNS_SERVICE)` + `ServerOptions` + `Start`，任一环节失败 `abort()`）；`make_registry_object(reg_host, service_name, access_host)` 对齐老师（`Register` 失败 `abort()`）；`build()` 完整性校验，缺模块返回空指针（供调用方检查，也是失败路径测试点）；
- gflags：统一参数只在 `common/service` 的 `.cc` 里 `DEFINE_*` 一次，各服务 `main` 用 `DECLARE_*` 引用即可（老师每个服务手写一遍是历史写法，我们收敛到一处）；`BuildServiceKey` 提供 `base_service + instance_name` 拼接；
- 测试（4 项）：真实 echo Server 构建后 Etcd 可发现、brpc 调用成功；`Stop()` 后 RPC 失败且 Server 析构撤销 Etcd 租约（Discovery 收到下线）；`build()` 未构造依赖返回空指针；`BuildServiceKey` 拼接与边界；
- 现有 89 项回归不回退（新增 4 项后预期 CTest 93/93）。

## 8. 本次任务范围

输出学习说明、同步任务/路线文档；后续在功能分支实现 `common/service/` + 4 项测试并走 Linux 验收。本任务不实现任何具体业务服务，不修改协议、Etcd、Channel、CMake、测试或业务代码，不安装新依赖。

## 9. 理解题

请用自己的话回答下面 2 个问题：

1. 老师把"服务组装"放在 Builder 的 `make_xxx` 方法里，`make_rpc_server` 先逐个检查前置依赖、缺失就 `abort()`，`build()` 时又做一遍完整性校验。相比把这些步骤直接写在 `main()` 里顺序执行，这样设计的好处是什么？

2. 老师的 `Server::start()` 调用 `RunUntilAskedToQuit()` 会一直阻塞主线程。进程收到退出信号后是怎么"优雅退出"的？我们骨架中 Etcd 注册的租约又是在什么时候被撤销的？
