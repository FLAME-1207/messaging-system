# 基于微服务的即时通讯系统

这是一个使用 C++ 实现的课程学习项目，目标是逐步完成具备用户、好友、会话、消息、文件和实时通知能力的微服务即时通讯后台，以及与其配套的 Qt 桌面客户端。

## 当前状态

项目已完成 Protobuf、brpc、Spdlog、GTest 与 gflags 基础闭环，正在实现第一条用户业务链路。当前已加入用户名注册 RPC、线程安全内存仓储和真实 brpc 集成测试；MySQL、Redis、Elasticsearch 与 HTTP 网关仍按课程阶段逐项接入。

## 课程架构

- 网关服务：HTTP 请求入口、登录鉴权和 WebSocket 通知。
- 用户管理服务：注册、登录和用户资料管理。
- 好友管理服务：好友关系、好友申请和聊天会话管理。
- 文件管理服务：头像及消息附件的上传和下载。
- 消息存储服务：历史消息、最近消息和关键字搜索。
- 消息转发服务：组织完整消息、计算接收者并投递持久化队列。
- 语音识别服务：调用外部平台将语音转换为文字。
- Qt 客户端：通过 HTTP 完成请求-响应业务，通过 WebSocket 接收服务器主动通知。

## 目录

```text
apps/           可执行程序入口
client/         Qt 桌面客户端（后续创建）
common/         日志、配置等公共组件
proto/          Protobuf 冒烟协议和内部 RPC 协议
services/       微服务实现（当前包含用户注册 RPC）
tests/          单元测试与集成测试
deploy/         Docker 和部署配置
docs/           架构、环境与协作文档
```

## 构建

Ubuntu 22.04 首先安装当前阶段依赖：

```bash
sudo apt-get update
sudo apt-get install -y libspdlog-dev libgtest-dev
```

标准 CMake 构建方式：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

当前 Protobuf 冒烟协议是后续 brpc 接入的可选构建项。Ubuntu 22.04 安装依赖后启用：

```bash
sudo apt-get install -y libprotobuf-dev libprotoc-dev protobuf-compiler
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DIM_ENABLE_PROTOBUF=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`IM_ENABLE_PROTOBUF` 当前仍默认为 `OFF`，因此不会影响未安装 Protobuf 的 Windows 基础构建；Ubuntu 22.04 已启用该选项完成正式验证，14/14 测试通过。`proto/rpc/echo.proto` 只用于验证生成规则和后续 brpc Service/Stub，不代替课程尚未整理的业务 `base.proto`。

下一阶段在 Ubuntu 22.04 独立验证固定版本的 brpc 官方 Echo：

```bash
sudo apt-get install -y libssl-dev libgflags-dev libleveldb-dev pkg-config
bash -n scripts/linux/verify_brpc_echo.sh
bash scripts/linux/verify_brpc_echo.sh
```

脚本固定使用 brpc 1.16.0 与 Protobuf 3.12.4，构建并发不超过 2；第三方源码和构建产物保存在项目仓库相邻的 `im-brpc-work/`，不会进入本仓库。

官方 Echo 验证通过后，启用项目自己的 brpc RPC 集成测试：

```bash
bash -n scripts/linux/verify_project_brpc.sh
bash scripts/linux/verify_project_brpc.sh
```

该脚本会干净构建项目，并运行 Echo、配置解析以及用户注册真实 RPC 测试。`IM_ENABLE_BRPC` 默认仍为 `OFF`，不会影响 Windows 客户端和未安装 brpc 的基础构建。

启用 brpc 时同时提供以下 gflags RPC 服务配置：

```text
--im_rpc_listen_address=0.0.0.0
--im_rpc_listen_port=8000
--im_rpc_idle_timeout_s=-1
--im_rpc_thread_count=2
```

配置解析后会校验非空监听地址、1-65535 端口、至少为 -1 的空闲超时，以及 1-64 的线程数。用户服务直接复用 `im::config::RpcServerConfig`，不把这些参数写死在 `main.cpp` 中。

完成 Linux 构建后可直接启动当前用户名注册服务：

```bash
./build/brpc-linux/services/user/im_user_service_server \
    --im_rpc_listen_address=127.0.0.1 \
    --im_rpc_listen_port=8000 \
    --im_rpc_thread_count=2
```

当前仓储只在进程内维护昵称唯一性，服务重启后数据会清空；密码只做格式校验且不会存入内存。实现边界、协议字段和下一步替换点见 `docs/user-registration-rpc.md`。

当前 Windows 环境若尚未安装 CMake，可以临时使用 MinGW 验证最小程序：

```powershell
New-Item -ItemType Directory -Force build\manual
g++ -std=c++17 -Wall -Wextra -Wpedantic apps\bootstrap\main.cpp -o build\manual\im_bootstrap.exe
.\build\manual\im_bootstrap.exe
```

正式微服务及第三方依赖以 Linux 构建结果为准。

## 开发入口

开始编码前请阅读：

- `AGENTS.md`：代码、测试、Git 与多 AI 协作规范。
- `TASKS.md`：当前阶段和任务所有权。
- `docs/architecture.md`：系统边界和通信关系。
- `docs/environment.md`：待确认的服务器环境与依赖。
- `docs/brpc-preparation.md`：brpc 课程内容、官方差异和后续接入验收顺序。
- `docs/user-registration-rpc.md`：第一个用户注册 RPC 的流程、边界和后续持久化替换点。
- `docs/collaboration.md`：日常协作和任务交接格式。

Qt 版本、界面技术（Qt Widgets 或 QML）和目标平台将在创建客户端骨架前确认。
