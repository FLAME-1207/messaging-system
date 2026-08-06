# brpc 接入准备

## 目标与边界

brpc 用于服务器内部微服务之间的 RPC 通信。Qt 客户端不直接链接 brpc，而是继续通过 HTTP、WebSocket 和客户端公共 Protobuf 协议访问网关。

本文件最初用于记录 brpc 接入条件和验证步骤。当前主工程已经以可选开关接入 brpc 1.16.0，并与 Protobuf 3.12.4 在 Ubuntu 22.04 持续回归；后续仍按当前业务使用点逐步扩展，不提前搭建通用微服务框架。

## 当前准备进展

- 已新增 `proto/rpc/echo.proto`，只用于验证 Protobuf 生成和后续 brpc Service/Stub。
- 已新增可选的 `IM_ENABLE_PROTOBUF` CMake 开关，默认关闭以保护当前 Windows 基础构建。
- 已新增消息往返、截断数据、空字段和通用 Service 描述符测试。
- Windows 已验证关闭模式的原有 10 项测试全部通过。
- Ubuntu 22.04 已在提交 `4248e2d` 上启用 `IM_ENABLE_PROTOBUF`，完成 12/12 构建步骤。
- Linux 使用 GCC 11.4.0 与 Protobuf/protoc 3.12.4，CTest 14/14 全部通过。
- brpc 1.16.0 与 Protobuf 3.12.4 的官方 Echo 已在 Ubuntu 22.04 通过成功和连接失败验证。
- 项目级可选 brpc 接入与 4 项真实 RPC 集成测试已在 Ubuntu 22.04 正式通过。
- gflags RPC 服务配置骨架与 8 项测试已经通过 Ubuntu 22.04 正式复验。
- 语音协议代码 `8e60edf` 已通过完整 CTest 59/59、0 个失败，brpc 与 config 标签各保持 8 项。

## 课程资料主线

课程资料使用 Echo 服务说明一次 RPC 的完整链路：

1. 在 `.proto` 中定义请求、响应和 `service`，并启用 `cc_generic_services`。
2. 通过 `protoc` 生成 C++ 消息类、服务基类和客户端 Stub。
3. 服务端继承生成的服务基类，实现 RPC 方法，并用 `brpc::ClosureGuard` 保证 `done->Run()` 被调用。
4. 将服务对象加入 `brpc::Server`，设置端口、空闲超时和工作线程数后启动。
5. 客户端初始化 `brpc::Channel`，构造生成的 Stub，再发起同步或异步调用。
6. 同步调用把 `done` 传为 `nullptr`；异步调用通过回调处理结果，并保证 `Controller` 和响应对象活到回调结束。
7. 多实例场景只封装 Channel 管理，不统一封装不同服务的 Stub；服务上线时增加 Channel，下线时删除 Channel。

## 官方资料核对结果

- Ubuntu/LinuxMint/WSL 的基础依赖包括 `gflags`、Protobuf、LevelDB 和 OpenSSL；课程 PDF 的安装命令漏列了 `libgflags-dev`。
- 官方 Echo 示例同时提供 Makefile 和 CMake。项目统一使用 CMake，不复制课程中的手写链接命令。
- `brpc::Channel::Init()` 不是线程安全操作；Channel 初始化完成后的 RPC 调用可以被多个线程共享。
- 服务端只有在 `AddService()` 成功后才会暴露服务，启动后不能再动态添加或删除服务。
- brpc 使用 Protobuf 的部分内部 API，brpc 与 Protobuf 需要作为一个兼容组合锁定和验证。
- 当前项目固定 brpc 1.16.0（提交 `37efd2e2b26aa6408fd308490acf14d86713c3fc`）与 Protobuf 3.12.4；该组合已通过官方 Echo、项目 RPC 和 59 项完整回归，不跟踪 brpc `master` 或自动升级版本。

官方参考：

- <https://brpc.apache.org/docs/getting_started/>
- <https://brpc.apache.org/docs/server/basics/>
- <https://brpc.apache.org/docs/client/basics/>
- <https://github.com/apache/brpc/tree/master/example/echo_c%2B%2B>
- <https://github.com/apache/brpc/releases>

## 接入前置条件

以下最初的接入前置条件已经全部关闭：

- [x] Ubuntu 22.04 已拉取当前 `master`，基础 CMake 配置、编译和测试全部通过。
- [x] 已确认当前服务器的 `protoc` 与链接库均为 Protobuf 3.12.4。
- [x] `proto/` 生成规则和内部 Echo 冒烟协议已通过测试。
- [x] `base.proto` 公共基础消息已建立，并继续保持客户端公共协议与服务器内部 RPC 的边界。
- [x] gflags 配置入口已建立，服务监听地址、端口、超时和线程数不写死在源码中。
- [x] 第一个 `UserRegister` 业务 RPC 已完成真实 brpc 闭环，后续协议继续独立演进。
- [x] 已确认 brpc 1.16.0 标签，并完成与服务器 Protobuf 3.12.4 的官方 Echo 兼容性检查。

## Linux 依赖准备

正式接入时，先在 Ubuntu 22.04 安装基础构建依赖：

```bash
sudo apt-get update
sudo apt-get install -y \
  git g++ make cmake ninja-build pkg-config \
  libssl-dev libgflags-dev \
  libprotobuf-dev libprotoc-dev protobuf-compiler \
  libleveldb-dev
```

如果选择静态链接 LevelDB，再按需安装：

```bash
sudo apt-get install -y libsnappy-dev
```

服务器只有 2 核和约 2 GiB 内存，构建并发固定不超过 2。仓库提供的脚本会把 brpc 源码放在项目仓库相邻的 `im-brpc-work/`，不会提交第三方源码或构建产物：

```bash
bash -n scripts/linux/verify_brpc_echo.sh
bash scripts/linux/verify_brpc_echo.sh
```

脚本固定验证 brpc 1.16.0（提交 `37efd2e2b26aa6408fd308490acf14d86713c3fc`）与 Protobuf 3.12.4；若版本不匹配会在构建前停止。默认使用 2 个并行任务，内存不足时可用 `IM_BUILD_JOBS=1 bash scripts/linux/verify_brpc_echo.sh` 降为单任务构建。不要直接在项目仓库中提交 brpc 源码、构建产物或课程 PDF。

## 第一阶段验收：官方 Echo

在接入本项目之前，先使用 `scripts/linux/verify_brpc_echo.sh` 独立验证官方 Echo。脚本使用 brpc 标签内自带的 CMake 工程，不复制或修改官方示例源码。

验收内容：

- `echo_server` 能在指定端口启动。
- `echo_client` 能收到与请求相符的响应。
- 服务端未启动时，客户端能返回可理解的连接错误。
- 设置较短超时时间后，客户端能报告超时。
- 浏览器访问 brpc 内置状态页面时能够查看服务、变量和 RPC 统计。

官方 Echo 脚本已自动验收启动、成功响应和连接失败。项目级测试进一步覆盖 RPC 超时；内置状态页面留到第一个业务服务运行时人工验证。

## 项目级 RPC 集成验证

项目通过默认关闭的 `IM_ENABLE_BRPC` 接入固定 brpc 构建产物，不把第三方源码复制到仓库。Linux 执行：

```bash
bash -n scripts/linux/verify_project_brpc.sh
bash scripts/linux/verify_project_brpc.sh
```

脚本会干净配置 `build/brpc-linux`，同时启用 Protobuf、brpc、gflags 配置库和测试，并覆盖 RPC 成功、连接失败、空消息边界、超时及配置校验。若服务器内存不足，可设置 `IM_BUILD_JOBS=1`。

## 项目内的计划结构

第一条用户业务闭环开始后，再逐步创建：

```text
proto/
├── client/                 Qt 与网关之间的公共协议
└── rpc/                    服务器内部 brpc 协议

common/rpc/
├── channel_manager.h       按服务名维护可用 Channel
├── channel_manager.cpp
├── rpc_client_options.h    超时、重试和协议配置
└── CMakeLists.txt

services/user/
├── user_service_impl.h     实现生成的 brpc 服务接口
├── user_service_impl.cpp
├── main.cpp                配置并启动 brpc::Server
└── CMakeLists.txt

tests/rpc/
├── channel_manager_test.cpp
└── user_rpc_integration_test.cpp
```

所有手写 C++ 函数实现结束后继续遵循项目的简体中文函数注释规范。

## 与 Etcd 的衔接

brpc 先解决“怎样调用”，Etcd 再解决“调用哪个节点”：

```text
Etcd 发现服务实例
        ↓
ChannelManager 增加或删除对应 Channel
        ↓
按服务名选择一个 Channel
        ↓
创建该服务的 Protobuf Stub
        ↓
发起 brpc 调用
```

第一版先用静态地址完成单服务 Echo/业务闭环；当至少存在一个真实服务和一个调用方后，再加入 Etcd Watcher 与轮询负载均衡。

## 接入时必须覆盖的测试

- 成功路径：请求正确到达服务端并返回业务响应。
- 失败路径：地址错误、服务未启动、请求超时、服务端主动失败。
- 边界条件：空字段、超长字段、重复调用、Channel 列表为空。
- 生命周期：异步调用的 `Controller`、响应和回调对象在完成前不被释放。
- 并发：初始化完成的 Channel 被多线程调用时不发生数据竞争。
- 服务变化：Etcd 接入后，节点上线可用、节点下线不再被选择。

## 暂不采用的内容

- 不关闭所有 brpc 日志；先保留错误和诊断信息，再与项目 Spdlog 统一输出策略。
- 不将 sofa-brpc 或 srpc 加入技术栈；它们只是资料末尾的对比内容。
- 不使用课程中的手写 Makefile 作为正式构建入口。
- 不在 Windows Qt 客户端中引入 brpc。
