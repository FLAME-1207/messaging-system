# 基于微服务的即时通讯系统

这是一个使用 C++ 实现的课程学习项目，目标是逐步完成具备用户、好友、会话、消息、文件和实时通知能力的微服务即时通讯后台，以及与其配套的 Qt 桌面客户端。

## 当前状态

项目已完成 CMake、GTest、spdlog、gflags、Protobuf 与 brpc 基础闭环，并完成 ODB/MySQL 真实用户名/手机号注册和真实 brpc 集成测试。正式注册服务会持久化用户 ID、昵称、PBKDF2 密码表示与手机号；可替换语音识别模拟服务、本地文件存储服务、Elasticsearch 用户与消息索引、Redis 临时状态与验证码原子状态层，以及 RabbitMQ 消息转发、消息存储和好友管理服务也已经分别实现和验收。

Ubuntu 22.04 已完成全部阶段 1 协议、阶段 2 公共模块、阶段 3 低依赖服务、阶段 4 三项独立数据层、用户服务 11 个 RPC，以及消息转发、消息存储、好友管理和网关服务的干净构建验收：好友协议 CTest 77/77、通知协议 80/80、UUID 83/83、Etcd 注册发现 86/86、brpc Channel 管理 89/89、统一服务骨架 93/93、可替换语音识别模拟服务 98/98、文件存储服务 103/103、ODB/MySQL 用户数据层 107/107、Elasticsearch 用户索引 111/111、Redis 临时状态数据层 115/115、真实注册与密码安全 124/124、注册后 ES 尽力同步 126/126、B1 + A 用户登录 133/133、1A + 2A 用户资料元数据 140/140、1A + 2A 用户头像 148/148、1A + 2A 手机号链路 164/164、1B + 2B 消息转发 173/173、1B + 2B 消息存储 192/192、1B + 2B 好友管理 216/216、1A + 2A 网关 240/240。加入默认关闭的开发态验证码配置测试后，当前完整基线为 CTest 241/241（0 失败，总耗时 44.42 秒，退出码 0）。

课程用户、文件、语音、消息转发、消息存储、好友、通知协议、网关整理和 Qt 生成入口都已收尾；UUID/ID、Etcd 注册发现、brpc Channel 管理、统一服务骨架、可替换语音识别模拟服务、文件存储服务、三项独立数据层、用户服务 11 个 RPC、1B + 2B 消息转发/存储/好友管理，以及 1A + 2A 网关均已闭环。网关现包含 28 条 HTTP 路由、Redis Session 三态鉴权、六服务发现与有界 RPC、单 WebSocket 代际所有权和五类通知。Qt-0 至 Qt-15 均已完成 Windows 自动门槛与各阶段云端真实验收；最终基线为 Windows CTest 34/34，并已完成生命周期、恢复、脱敏日志和版本化便携交付。当前唯一任务是在 Linux 上验收已实现的七服务 Docker 完整栈；网关优雅关停、TTL + 心跳续约、可靠消费/Outbox 与头像垃圾回收仍保留于 `improve.md`。

Qt 客户端已覆盖用户名/手机号认证、WebSocket 首帧鉴权、资料、好友、会话/群聊、文字、图片、文件、语音、历史与搜索，并形成 Windows 便携交付物。真实短信和真实 ASR 仍明确排除；Docker 完整栈已按 `1B + 2A + 3B + 4A` 实现 Compose、共享业务镜像、受保护的现有数据挂载与最小端口暴露，正式切换前仍保留已验收的 Linux 宿主机进程栈作为回滚基线。

## 路线入口

- [课程主线与项目执行路线](docs/course-roadmap.md)：老师仓库基线、组件作用、当前项目位置和分阶段顺序。
- [系统架构基线](docs/architecture.md)：七个服务、三条核心链路和协议边界。
- [项目任务看板](TASKS.md)：唯一进行中任务、验收条件和历史交接。
- [开发与运行环境](docs/environment.md)：课程依赖版本、服务器资源和按阶段安装原则。
- [七服务完整联调与 Docker 部署学习说明](docs/docker-deployment-learning.md)：课程 Compose、当前服务差异、受限资源拆分、四组候选语义和验收矩阵。
- [Redis 会话与在线状态学习说明](docs/user-service-redis.md)：课程 Key/TTL、登录与网关调用链、最小实现和测试边界。
- [真实用户名注册学习说明](docs/user-service-registration.md)：课程注册链路、ODB 仓储替换、并发唯一性和密码存储选择。
- [注册后用户索引同步说明](docs/user-registration-es-sync.md)：老师 ES 写入/查询调用点、跨系统半成功风险与一致性方案。
- [用户登录与 Redis 接线说明](docs/user-service-login.md)：课程登录链路、PBKDF2 校验、Session/Status 故障边界与并发方案。
- [用户资料查询与修改课程核对](docs/user-profile.md)：可信身份、单个/批量查询、字段级修改与 MySQL/ES 一致性边界。
- [用户头像查询与修改课程核对](docs/user-avatar.md)：文件服务上传下载、`avatar_id` 权威关系、跨服务失败与旧文件治理边界。
- [手机号验证码、注册、登录与换绑课程核对](docs/user-phone.md)：模拟短信、验证码原子消费、手机号唯一性、可信换绑身份与失败补偿边界。
- [Qt-6 手机号认证学习说明](docs/qt-phone-auth-learning.md)：手机号验证码 ID 绑定、60 秒冷却、统一 Session、页面复用与模拟短信联调选择。
- [Qt-7 个人资料修改学习说明](docs/qt-profile-edit-learning.md)：四条受保护修改链路、头像与手机号边界、编辑状态和成功后重新查询策略。
- [Qt-8 好友列表、搜索与申请学习说明](docs/qt-friend-discovery-learning.md)：三条好友路由、1A + 2A 页面结构、列表模型、搜索代际、申请确认和验收结果。
- [Qt-9 申请处理、删除与好友通知学习说明](docs/qt-friend-management-learning.md)：事件 ID 闭环、三类通知、快照与增量/墓碑合并、单阶段代码预算和云端双账号验收。
- [Qt-10 会话列表与群聊学习说明](docs/qt-session-group-learning.md)：三条会话路由、单群聊模型、创建与通知合并、selection model、成员查询及云端三账号验收设计。
- [消息转发服务课程调用链核对](docs/message-transmit-service.md)：发送者资料、会话成员授权、完整消息组织、RabbitMQ 确认语义与失败边界。
- [消息存储服务课程调用链核对](docs/message-storage-service.md)：RabbitMQ 消费 ACK、消息持久化、三条查询、成员授权与跨存储补偿边界。
- [好友管理服务课程调用链与实现验收](docs/friend-service.md)：课程 9 个 RPC、1B + 2B 实现、事件/事务/授权边界和 Linux 验收结果。
- [网关服务课程调用链核对](docs/gateway-service.md)：28 条 HTTP 路由、Session 身份覆盖、六服务转发、WebSocket 连接所有权与五类通知边界。
- [Qt 客户端分阶段实现路线](docs/qt-client-roadmap.md)：Windows/Qt 工具链、课程调用链、约 500 行实施阶段、测试循环和待确认选择。
- [Qt-1 工程骨架学习说明](docs/qt-client-shell-learning.md)：从普通 C++ 映射到 QApplication、事件循环、对象树、页面容器、AUTOMOC/AUTORCC 与当前测试。
- [Qt-2 HTTP/Protobuf 异步基础学习说明](docs/qt-http-protobuf-learning.md)：从同步 C++ 映射到异步 POST、信号槽、reply 生命周期、总超时、错误分层与 fake 测试。
- [Qt-3 用户名登录与注册学习说明](docs/qt-login-register-learning.md)：Widgets 表单、输入校验、登录/注册模式、busy 状态、内存 Session 与真实联调边界。
- [Qt-4 WebSocket 建连与首帧鉴权学习说明](docs/qt-websocket-auth-learning.md)：HTTP 与长连接区别、三层成功、`QWebSocket` 事件、鉴权状态机、Session 断线语义与测试边界。
- [项目后期改进清单](improve.md)：已明确延期的消息可靠消费、查询成员授权及对应验收条件。

## 课程架构

- 网关服务：HTTP 请求入口、登录鉴权和 WebSocket 通知。
- 用户管理服务：注册、登录和用户资料管理。
- 好友管理服务：好友关系、好友申请和聊天会话管理。
- 文件管理服务：头像及消息附件的上传和下载。
- 消息存储服务：历史消息、最近消息和关键字搜索。
- 消息转发服务：组织完整消息、计算接收者并投递 RabbitMQ 异步队列。
- 语音识别服务：调用外部平台将语音转换为文字。
- Qt 客户端：通过 HTTP 完成请求-响应业务，通过 WebSocket 接收服务器主动通知。

## 目录

```text
apps/           可执行程序入口
client/         Qt 公共协议生成入口（桌面应用按分阶段路线逐步创建）
common/         日志、配置等公共组件
proto/          Protobuf 冒烟协议和内部 RPC 协议
services/       微服务实现（当前包含六个业务服务与已验收网关）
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

Protobuf 和 brpc 在主工程中仍使用可选构建开关。Ubuntu 22.04 安装依赖后可启用 Protobuf：

```bash
sudo apt-get install -y libprotobuf-dev libprotoc-dev protobuf-compiler
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DIM_ENABLE_PROTOBUF=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`IM_ENABLE_PROTOBUF` 当前仍默认为 `OFF`，因此不会影响未安装 Protobuf 的 Windows 基础构建；Ubuntu 22.04 已启用该选项完成正式验证。`proto/rpc/echo.proto` 只用于验证生成规则和后续 brpc Service/Stub，课程业务公共结构统一定义在 `proto/base.proto`。

brpc 1.16.0 与 Protobuf 3.12.4 的官方 Echo 已在 Ubuntu 22.04 验证通过；需要重新核对第三方构建时使用：

```bash
sudo apt-get install -y libssl-dev libgflags-dev libleveldb-dev pkg-config
bash -n scripts/linux/verify_brpc_echo.sh
bash scripts/linux/verify_brpc_echo.sh
```

脚本固定使用 brpc 1.16.0 与 Protobuf 3.12.4，构建并发不超过 2；第三方源码和构建产物保存在项目仓库相邻的 `im-brpc-work/`，不会进入本仓库。

项目自己的 brpc RPC 集成测试也已接入。需要完整回归时统一执行：

```bash
bash -n scripts/linux/verify_project_brpc.sh
bash scripts/linux/verify_project_brpc.sh
```

该脚本会干净构建项目，并运行基础、Protobuf、Echo、配置解析、用户注册真实 RPC、各组协议契约、公共模块、低依赖服务以及当前数据层测试；它会强制验证 Elasticsearch 7.17.21 + IK，并启动、实测、清理 Redis 6.0.16 临时实例。完整回归前请按 `docs/user-service-es.md` 与 `docs/user-service-redis.md` 准备固定依赖，并设置 `IM_ES_HOST`。`IM_ENABLE_BRPC`、`IM_ENABLE_ES` 与 `IM_ENABLE_REDIS` 默认均为 `OFF`，不会影响 Windows 客户端和未安装正式依赖的基础构建。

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
    --im_rpc_thread_count=2 \
    --mysql_user=im_test \
    --mysql_pswd=im_test_pwd \
    --mysql_db=im \
    --mysql_host=127.0.0.1 \
    --mysql_port=3306 \
    --mysql_cset=utf8mb4 \
    --mysql_pool_count=4
```

正式用户服务使用 ODB/MySQL 持久化注册数据：先预查询昵称，最终由数据库唯一索引解决并发竞态；密码使用 OpenSSL PBKDF2-HMAC-SHA256、独立随机盐和 600000 次迭代保存。全新环境使用 `scripts/sql/create_user_table.sql` 创建包含乐观锁版本列的当前表结构；已有 `user` 表只执行 `scripts/sql/upgrade_user_password_hash.sql` 扩展密码列。实现边界与 Linux 验收步骤见 `docs/user-service-registration.md`。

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
- `docs/account-handoff.md`：跨账号/新对话启动提示词、当前事实、工作方式和后续路线。
- `docs/course-roadmap.md`：课程仓库基线、当前定位和不可跳过的实施顺序。
- `docs/architecture.md`：系统边界和通信关系。
- `TASKS.md`：当前唯一任务和任务所有权。
- `docs/environment.md`：服务器环境、课程依赖版本和分阶段启用规则。
- `docs/brpc-preparation.md`：brpc 课程内容、官方差异和后续接入验收顺序。
- `docs/user-registration-rpc.md`：第一个用户注册 RPC 的流程、边界和后续持久化替换点。
- `docs/user-service-redis.md`：Session、在线状态、验证码 TTL 与下一小阶段的独立数据层边界。
- `docs/base-protocol.md`：公共用户、会话、消息、文件结构以及 optional/oneof 兼容规则。
- `docs/user-protocol.md`：用户服务 RPC 分类、内外部接口、字段存在性和包名兼容边界。
- `docs/file-protocol.md`：单个/批量文件 RPC、map/repeated 差异、二进制和大小校验边界。
- `docs/speech-protocol.md`：语音二进制、身份 presence、服务端/Qt 差异和三层失败边界。
- `docs/transmite-protocol.md`：消息发送的 HTTP/brpc 双边界、完整消息与目标列表，以及 Qt 零基础异步调用链。
- `docs/message-protocol.md`：消息异步持久化、三类查询、依赖降级边界和 Qt 历史消息链路。
- `docs/friend-protocol.md`：好友/申请/会话的 9 个 RPC、身份流向、在线通知和 Qt 缓存更新链路。
- `docs/notify-protocol.md`：五类 WebSocket 通知、oneof 契约、推送目标和 Qt 初学者接收链。
- `docs/gateway-protocol.md`：网关 HTTP 路径总表、统一鉴权转发模板、WebSocket 生命周期与五类通知推送点。
- `docs/qt-proto-entry.md`：Qt 公共协议生成入口、客户端与内部 RPC 边界、Qt 端协议差异。
- `docs/qt-client-roadmap.md`：Qt 初学者分阶段实现路线、课程调用链、代码预算和 Windows 验收方式。
- `docs/uuid-id.md`：全系统唯一 ID 生成模块、进程内唯一边界与验证码工具。
- `docs/etcd-discovery.md`：Etcd 服务注册/发现与上下线、租约机制与 key 约定。
- `docs/channel-manager.md`：brpc Channel 管理、RR 轮转、服务上下线与按需关注。
- `docs/user-service-es.md`：Elasticsearch 客户端、用户索引 mapping/query 修正、依赖安装与 Linux 验收命令。
- `docs/collaboration.md`：日常协作和任务交接格式。

客户端跟随老师仓库使用 Qt 6 + Qt Widgets，目标平台为 Windows；在公共协议稳定后创建骨架，并按网关开放的业务逐项接入。
