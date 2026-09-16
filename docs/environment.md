# 开发与运行环境

## 已确认环境

| 项目 | 当前信息 |
|---|---|
| 本地系统 | Windows，使用 VS Code、Git 和终端协作 |
| 本地编译器 | Qt 正式工具链为 Visual Studio 2022 17.14 + MSVC 19.44 x64；另有 MinGW GCC 15.2.0 |
| 本地 CMake/Ninja | Visual Studio 内置 CMake 3.31.6-msvc6、Ninja 1.12.1 |
| 正式语言标准 | C++17 |
| Qt 客户端 | Qt 6.8.3 MSVC 2022 64-bit + Qt Protobuf/GRPC；目标系统为 Windows，后续按阶段补入 WebSockets 和 Multimedia |
| Git 分支 | `master`，跟踪 `origin/master` |
| Git 远程仓库 | `https://gitee.com/FLAME-1207/messaging-system.git`（私有） |

## Windows Qt 工具链与客户端验收

2026-08-26 已完成首次正式验收：

| 组件 | 固定版本或路径 |
|---|---|
| Qt | `D:\Qt\6.8.3\msvc2022_64`，Qt 6.8.3 |
| Qt 模块 | Core、Widgets、Network、Test、Protobuf/GRPC |
| Visual Studio | Community 2022 17.14，MSVC 19.44 x64 |
| CMake/Ninja | 3.31.6-msvc6 / 1.12.1 |
| vcpkg | `D:\vcpkg-current`，清单位于 `client/qt/vcpkg.json` |
| Protobuf | vcpkg `protobuf:x64-windows` 6.33.4，`protoc` 33.4 |
| 依赖安装根 | `D:\vcpkg-current\installed\im-qt-client` |
| Windows 构建目录 | `D:\im-qt-build\qt-proto` |

必须使用纯英文的 vcpkg 安装根和 Windows 构建目录。首轮将 vcpkg 安装根放到中文工作区时，MSVC 链接器将依赖路径错误转码，导致 `utf8_validity.lib` 无法打开。这是 Windows 工具链路径边界，不是 Protobuf 源码错误。

日常复验命令：

```powershell
powershell -ExecutionPolicy Bypass -File scripts/windows/verify_qt_environment.ps1
```

脚本会验证 Qt 6.8.x、Qt Protobuf、MSVC、CMake 和 `protoc`，然后在纯英文目录中配置、生成并链接 9 份 Qt Protobuf 协议。它不删除现有构建目录，也不自动安装缺失依赖。

Qt-1 工程骨架的正式复验命令：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/windows/verify_qt_client.ps1 `
  -BuildDir D:\im-qt-build\qt-client-shell -BuildJobs 2
```

该脚本使用 CMake `--fresh` 重新配置 Qt6-only 工程，构建客户端、9 份协议和 3 个 Qt Test 程序，再以离屏平台运行 CTest。Qt-1 正式结果为 3/3、0 失败，并生成 `D:\im-qt-build\qt-client-shell\Release\im_qt_client.exe`。Network、WebSockets 与 Multimedia 仍按 Qt-2、Qt-4、Qt-14 分阶段加入构建依赖。

## Linux 服务器

| 项目 | 当前信息 |
|---|---|
| 系统 | Ubuntu 22.04.5 LTS |
| CPU | 2 核 |
| 内存 | 1.9 GiB，另有 2 GiB Swap |
| 磁盘 | 50 GiB，最近记录约剩余 19 GiB |
| 编译器 | GCC 11.4.0 |
| CMake | 3.22.1 |
| Protobuf/protoc | 3.12.4 |
| brpc | 1.16.0，已通过官方 Echo 与项目 RPC 测试 |
| Docker | 尚未安装；完整栈实现已就绪，待独立安装与 Linux 验收 |
| 权限 | 具有 `sudo` 权限 |

服务器资源有限，构建并发默认不超过 2。MySQL、Redis、RabbitMQ、Elasticsearch 和 Etcd 按课程阶段逐项启用；没有参与当前验收的服务应保持停止，避免内存不足。

Docker 完整栈不使用新命名卷，而是按用户确认的 `3B` 直接挂载现有数据。因此每个基础组件容器必须显式使用对应数据目录原有的非 root UID/GID，禁止让镜像入口递归 `chown` 现有数据。启动前还必须同时满足可恢复备份、实际版本与镜像标签一致、宿主机写入者全部停止、目录权限只读探测通过四个条件。具体操作只从 `scripts/linux/im_compose.sh` 入口执行。

## 老师仓库的依赖基线

老师仓库 `docker-compose.yml` 使用下列服务版本；它们是后续 Linux/Docker 联调的首选兼容基线，不等于现在就要全部安装。

| 组件 | 课程仓库版本或状态 | 本项目接入时机 |
|---|---|---|
| Etcd | 3.3.25 | 第一个正式微服务框架 |
| MySQL | 8.0.39 | ODB 实体和正式用户持久化 |
| Redis | 服务端 6.0.16；hiredis 0.14.1；redis-plus-plus 1.3.15 | 登录会话、状态与网关鉴权 |
| Elasticsearch | 7.17.21 | 用户搜索、文字消息搜索 |
| RabbitMQ | 3.9.13 | 消息转发与消息存储 |
| cpp-httplib | 老师仓库内头文件版本 0.16.0 | 网关 HTTP 阶段 |
| websocketpp | 本项目网关固定 0.8.2 | 网关 WebSocket 阶段 |
| ODB | 以老师文档和 Ubuntu 22.04 可复现工具链为准，接入前记录 compiler/runtime/MySQL 版本 | 正式用户持久化阶段 |

不要随意把这些版本升级成最新版。若必须调整，先记录课程版本、实际版本、调整原因和兼容性验证结果。

## 当前额外安装状态

- RabbitMQ 服务端实际为 `4.3.4`；2026-08-13 已确认 `rabbitmq-server` 为 `active` 且 `rabbitmqctl ping` 成功。它不同于课程仓库的 `3.9.13`，原因是当前 Ubuntu 服务器使用已安装的新版本；最终兼容性仍以本阶段 CTest 173/173 的真实投递结果为准。
- AMQP-CPP 已从源码安装到 `/usr/local/include/amqpcpp`、`/usr/local/lib` 和对应 CMake/pkg-config 目录，`pkg-config` 回传版本为 `4.3.27`。
- RabbitMQ/AMQP-CPP 发布与消费链路已分别随消息转发和消息存储完成 Linux 173/173 与 192/192 验收。
- ODB/MySQL 与 Elasticsearch 7.17.21 + IK 已为正式验收安装并通过回归；Elasticsearch 验收结束后可停止服务节省内存。Redis 课程服务端固定 6.0.16，项目使用 hiredis 0.14.1 与 redis-plus-plus 1.3.15，并已随用户、消息、好友和网关阶段回归。cpp-httplib 0.16.0 与 websocketpp 0.8.2 已在 Ubuntu 网关完整回归中通过 CTest 240/240。

RabbitMQ 4.x 的管理命令在当前服务器要求 root 权限。进入正式验收前先刷新只读管理命令的 `sudo` 凭据并执行：

```bash
sudo -v
sudo rabbitmqctl version
systemctl is-active rabbitmq-server
pkg-config --modversion amqpcpp
```

若 `pkg-config` 找不到 AMQP-CPP，再检查 `/usr/local/lib/pkgconfig/amqpcpp.pc`，不要为了绕过问题复制库文件到系统目录。

## 分阶段依赖

| 阶段 | 依赖 | 验收重点 |
|---|---|---|
| 用户注册 RPC 原型（已完成） | CMake、GTest、spdlog、gflags、Protobuf、brpc | `aad1ccc` 干净构建，CTest 30/30 |
| `base.proto`（已完成） | 现有 Protobuf 3.12.4 工具链 | `83da6bc` 干净构建，CTest 38/38 |
| 用户服务 RPC 协议（已完成） | Protobuf 3.12.4、brpc 1.16.0 | `51436e6` 干净构建，CTest 45/45 |
| 文件服务 RPC 协议（已完成） | Protobuf 3.12.4、brpc 1.16.0 | `7917b25` 干净构建，CTest 52/52 |
| 语音识别 RPC 协议（已完成） | Protobuf 3.12.4、brpc 1.16.0 | `8e60edf` 干净构建，CTest 59/59、0 失败、0.66 秒、退出码 0；合并节点 `f99112a` |
| 公共协议与服务框架 | Protobuf、brpc、Etcd、UUID | 协议边界、注册发现、Channel 生命周期 |
| 文件/语音服务 | 文件系统、可替换 ASR 模拟实现 | 二进制边界、失败路径、服务注册 |
| 正式用户服务 | MySQL、ODB、Redis、Elasticsearch、文件服务 | 持久化、会话、用户搜索 |
| 转发/存储服务 | RabbitMQ、AMQP-CPP、MySQL、Elasticsearch | 发布确认、消费失败、幂等和历史查询 |
| 好友服务 | MySQL/ODB、用户服务、消息服务 | 好友关系和会话一致性 |
| 网关 | cpp-httplib、websocketpp、Redis、Etcd、brpc | HTTP 路由、鉴权、断线与推送 |
| 联调部署 | Docker Compose、Qt 6 | 资源限制、启动顺序、端到端闭环 |

## 仍待确认

- RabbitMQ 4.3.4 与 AMQP-CPP 4.3.27 在课程调用链上的完整 CTest 173/173 兼容性结果。
- Redis 6.0.16、hiredis 0.14.1 与 redis-plus-plus 1.3.15 在 Ubuntu 服务器的实际安装与 115/115 验收结果。
- Qt WebSockets 与 Multimedia 将分别在 Qt-4 和 Qt-14 安装并验收；Qt 6.8.3 Network/Protobuf 工具链已通过 Qt-0。

仓库禁止保存密码、Token、Access Key、短信签名密钥或服务器私钥。本地敏感配置统一放入被 Git 忽略的 `.env` 或 `config/local.*`；老师仓库中出现的示例密钥也不得复制。
