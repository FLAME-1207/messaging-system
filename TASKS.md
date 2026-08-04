# 项目任务看板

> 使用规则：任何时刻只能有一个“当前唯一任务”。下面未勾选的课程阶段都是待办队列，不得同时开工；每完成一项都要补充成功、失败、边界测试和 Linux 结果。

## 协作状态

| 参与者 | 当前职责 | 可修改范围 | 状态 |
|---|---|---|---|
| 用户 | 在 Ubuntu 22.04 运行当前唯一验收并回传完整结果 | 服务器项目副本 | 等待执行 |
| Codex | 已按老师仓库重整路线；收到输出后判断验收并更新记录 | `README.md`、`TASKS.md`、`docs/` | 等待 Linux 结果 |
| 另一个 AI | 暂未分配；不得修改当前任务文件 | 暂不修改 | 待分配 |

## 当前项目位置

老师最终仓库包含网关、用户、好友、文件、语音、消息转发和消息存储 7 个服务。当前项目还没有进入这些服务的完整联调阶段，真实位置是：

> 基础构建与 RPC 能力已验证，`UserRegister` 内存仓储原型已完成；正式用户服务和课程公共协议仍待开始。

已经完成：

- [x] CMake、GTest、spdlog、gflags 基础封装和测试入口
- [x] Protobuf 生成、序列化成功、截断失败和空消息边界测试
- [x] 固定 Protobuf 3.12.4 与 brpc 1.16.0，并通过官方 Echo
- [x] 项目 brpc 成功、连接失败、超时与配置边界测试
- [x] `UserRegisterReq`、`UserRegisterRsp`、`UserRegister` 原型
- [x] 进程内线程安全昵称判重和真实 brpc 注册测试

尚未完成：

- [ ] 提交 `cdf7053` 的 Ubuntu 22.04 干净复验
- [ ] 课程 `base.proto` 和其余正式协议
- [ ] Etcd、MySQL/ODB、Redis、Elasticsearch 等正式数据与服务框架
- [ ] 课程 7 个服务的业务闭环、网关、Qt 联调和 Docker 部署

## 当前唯一任务：关闭用户注册 RPC 原型

负责人：用户在服务器执行，Codex 根据完整输出验收。本任务不修改代码、不安装新组件。

在服务器项目目录执行：

```bash
git status --short --branch
git pull --ff-only
git rev-parse --short HEAD
bash -n scripts/linux/verify_project_brpc.sh
bash scripts/linux/verify_project_brpc.sh
```

验收条件：

- `git rev-parse --short HEAD` 输出 `cdf7053`；
- 脚本退出码为 0，CMake 配置和完整编译成功；
- CTest 显示 100% 通过，包含用户注册成功、重复昵称、非法输入和原有 brpc 失败/超时路径；
- 把执行命令、CTest 总数和结果追加到“任务交接记录”。

本任务通过前，禁止修改 `base.proto`、安装 Elasticsearch/ODB/cpp-httplib/websocketpp、开始 RabbitMQ 业务封装或新增微服务。

## 课程阶段队列

完整依据和组件接入点见 [docs/course-roadmap.md](docs/course-roadmap.md)。每个条目都是独立可验收小任务，不代表一次性全部实现。

### 阶段 1：公共 Protobuf 协议

- [ ] 只新增并测试 `base.proto`：`UserInfo`、`ChatSessionInfo`、`MessageType`、`MessageContent`、`MessageInfo` 和文件数据结构
- [ ] 对齐并测试用户服务 RPC
- [ ] 依次整理文件、语音、消息转发、消息存储、好友和通知 RPC
- [ ] 最后整理网关 HTTP 路径、请求/响应正文和 WebSocket 通知协议
- [ ] 建立 Qt 可复用的公共协议生成入口，保持客户端与内部 RPC 边界

验收：每次只改一组协议；C++ 生成成功；正常、截断和可选字段边界测试通过；Linux 干净构建通过。

### 阶段 2：公共模块与统一服务框架

- [ ] UUID/ID 生成模块
- [ ] Etcd 客户端、服务注册、发现和上下线处理
- [ ] brpc Channel 管理及服务节点生命周期
- [ ] 固化“gflags → 依赖构造 → brpc Server → Etcd 注册 → 优雅退出”服务骨架

验收：只建立第一个正式服务需要的通用框架；其他数据组件留到实际使用它的服务阶段。

### 阶段 3：低依赖服务

- [ ] 可替换语音识别模拟服务：成功、外部失败、超时和非法音频
- [ ] 文件存储服务：上传、下载、缺失文件、空文件和大小边界
- [ ] 外部 ASR 真实 SDK 放在核心聊天链路稳定之后

### 阶段 4：正式用户管理服务

- [ ] 独立验证 ODB 编译链路、MySQL 连接池和用户实体
- [ ] 独立验证 Elasticsearch 客户端与用户索引
- [ ] 独立验证 Redis 会话和在线状态
- [ ] 用 MySQL/ODB 仓储替换 `InMemoryUserRepository`，完成真实注册
- [ ] 同步和查询 Elasticsearch 用户索引
- [ ] 登录、Redis 会话/状态、短信 DMS 模拟实现和网关鉴权所需接口
- [ ] 用户资料、头像和手机号业务
- [ ] 为完成的用户闭环登记对应 Qt 登录/资料接入任务

### 阶段 5：消息转发服务

- [ ] 会话成员查询、发送者信息补全和完整消息构造
- [ ] RabbitMQ/AMQP-CPP 发布封装
- [ ] 发布成功、Broker 不可用、Publisher Confirm 失败和边界测试

### 阶段 6：消息存储服务

- [ ] RabbitMQ 消费和确认
- [ ] 消息元数据写 MySQL，文字内容写 Elasticsearch，二进制内容交给文件服务
- [ ] 最近消息、历史消息和关键字搜索
- [ ] 重复投递、消费失败和幂等边界

### 阶段 7：好友管理服务

- [ ] 用户搜索、好友申请处理和好友关系
- [ ] 单聊会话创建、成员关系和最近消息组合
- [ ] 重复申请、自加好友、并发处理和不存在用户边界

### 阶段 8：网关与 Qt 逐业务联调

- [ ] 使用 cpp-httplib 实现 HTTP POST 路由和 Protobuf 正文
- [ ] 使用 Redis 完成 `session_id` 鉴权
- [ ] 通过 Etcd 发现并调用 6 个 brpc 业务服务
- [ ] 使用 websocketpp 管理连接并推送二进制 Protobuf 通知
- [ ] 每开放一个网关业务，立即完成相应 Qt 请求、响应、失败提示和通知接入

### 阶段 9：部署与简历验收

- [ ] 按课程版本编写 Docker Compose 和受限资源启动顺序
- [ ] 完成注册/登录、好友/会话、文字消息实时推送与历史查询主闭环
- [ ] 再接入图片、文件、语音、短信和真实 ASR
- [ ] 整理压测数据、故障演示、架构取舍和个人实现边界
- [ ] Qt 客户端打包与端到端演示

## Qt 客户端待确认项

- [x] 确认使用 Qt 6
- [x] 跟随老师客户端使用 Qt Widgets
- [x] 确认客户端目标系统为 Windows
- [x] 确认老师提供完整的后续课程资料
- [ ] 在公共协议稳定后创建 `client/qt/` 工程骨架

## 任务交接记录

每次交接追加：日期、负责人、分支、修改文件、验证命令、结果和剩余问题。禁止只写“已完成”。

### 2026-08-02 - Codex - GTest 与 Spdlog 基础接入

- 分支：`feature/gtest-spdlog-foundation`
- 基线提交：`f245c6e docs(project): 记录首次仓库同步状态`
- 修改文件：顶层与子目录 CMake、`apps/bootstrap/`、`common/logging/`、`tests/`、`README.md`、`TASKS.md`
- Windows 验证：使用 MinGW GCC 15.2.0、Spdlog 1.9.2、GoogleTest 1.11.0；通过 Ninja 规避 MinGW Makefiles 的中文路径编码问题
- 验证命令：干净执行 `cmake -S . -B build/cmake-verify-x`、`cmake --build build/cmake-verify-x --parallel 2`、`ctest --test-dir build/cmake-verify-x --output-on-failure`
- 验证结果：CTest 共 10 项、10/10 通过；日志包含时间、进程/线程、名称、级别、源码文件和行号，文件日志成功落盘
- 交付方式：按用户要求提交功能分支、合并到 `master` 并推送 Gitee
- 剩余问题：在 Ubuntu 22.04 安装 `libspdlog-dev`、`libgtest-dev` 后拉取 `master`，执行标准 CMake 全量构建与测试

### 2026-08-03 - Codex - brpc 资料预研与接入准备

- 分支：`master`
- 基线提交：`e64f590`（本次未提交、未推送）
- 修改文件：`docs/brpc-preparation.md`、`README.md`、`TASKS.md`
- 保留修改：用户已有的 `AGENTS.md` 修改未触碰
- 验证命令：`git diff --check`
- 验证结果：通过；本次仅修改文档，未安装 brpc、未修改主 CMake、未执行代码构建
- 剩余问题：先完成 Linux 基础复验、Protobuf 生成规则和配置骨架，再固定课程兼容的 brpc 发布标签并运行官方 Echo

### 2026-08-03 - Codex - Protobuf 生成闭环骨架

- 分支：`master`
- 基线提交：`e64f590`（本次未提交、未推送）
- 修改文件：顶层 CMake、`proto/`、`tests/CMakeLists.txt`、`tests/protobuf_echo_test.cpp`、`README.md`、`TASKS.md`、`docs/brpc-preparation.md`
- 保留修改：用户已有的 `AGENTS.md` 修改未触碰；上一项 brpc 准备文档修改继续保留
- Windows 验证：使用 MinGW GCC 15.2.0、CMake 3.31.6 和 Ninja 1.11.1；通过临时 `X:` 映射规避中文路径链接问题
- 成功验证：`IM_ENABLE_PROTOBUF=OFF` 时完成配置、编译和 CTest，原有 10 项测试全部通过
- 失败验证：`IM_ENABLE_PROTOBUF=ON` 时因本机未安装 Protobuf，在 `find_package(Protobuf REQUIRED)` 阶段明确失败
- 剩余问题：在 Ubuntu 22.04 安装 Protobuf 开发包，以 `IM_ENABLE_PROTOBUF=ON` 完成生成、编译及新增 4 项测试

### 2026-08-03 - 用户 - Ubuntu Protobuf 生成闭环复验

- 分支：`master`
- 基准提交：`4248e2d Protobuf 生成闭环骨架`
- 环境：Ubuntu 22.04、GCC 11.4.0、Protobuf/protoc 3.12.4
- 验证方式：启用 `IM_ENABLE_PROTOBUF=ON` 配置 `build-protobuf-linux`，随后全量编译并执行 `ctest --output-on-failure`
- 验证结果：工程完成 12/12 构建步骤；CTest 14/14 全部通过，0 个失败，总测试时间 0.07 秒
- 已覆盖：基础启动、GTest、日志成功/失败/边界测试，以及 Protobuf 序列化、截断数据拒绝、空消息边界和通用服务描述符生成测试
- 剩余问题：确定与课程环境兼容的 brpc 固定版本，并完成官方 Echo 示例的独立构建和运行验证

### 2026-08-03 - Codex - brpc 官方 Echo 验证脚本

- 分支：`master`
- 基准提交：`4248e2d Protobuf 生成闭环骨架`
- 固定组合：Apache brpc 1.16.0（提交 `37efd2e2b26aa6408fd308490acf14d86713c3fc`）、Protobuf/protoc 3.12.4、Ubuntu 22.04、GCC 11.4.0
- 修改文件：`scripts/linux/verify_brpc_echo.sh`、`README.md`、`TASKS.md`、`docs/brpc-preparation.md`
- 脚本能力：校验 Protobuf 编译器与链接库版本、浅克隆固定标签、限制为 2 个并行任务、构建 brpc 与官方 Echo，并验证成功路径和服务端关闭后的失败路径
- 本地验证：已浅克隆并核对 brpc 1.16.0 标签中的官方 Echo CMake 构建文件；`git diff --check` 通过
- 本地限制：Windows 当前没有 WSL/Git Bash，Shell 语法和实际构建必须在 Ubuntu 22.04 验证
- 剩余问题：在 Ubuntu 22.04 先执行 `bash -n scripts/linux/verify_brpc_echo.sh`，再运行脚本并保存实际构建与运行结果；通过前不把 brpc 加入主工程

### 2026-08-03 - 用户 - brpc 官方 Echo Linux 复验

- 分支：`master`
- 基准提交：`62d9d67 brpc.0`
- 固定组合：Apache brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证结果：官方 `echo_server` 与 `echo_client` 构建完成；成功响应路径和服务端关闭后的失败路径均通过
- 日志目录：`/home/py/git/im-brpc-work/logs`
- 剩余问题：使用项目自己的 CMake 与 `proto/rpc/echo.proto` 完成真实 brpc RPC 集成测试

### 2026-08-03 - Codex - 项目 brpc RPC 集成骨架

- 分支：`master`
- 基准提交：`62d9d67 brpc.0`
- 修改文件：顶层 CMake、`cmake/Findbrpc.cmake`、`tests/CMakeLists.txt`、`tests/brpc_echo_integration_test.cpp`、`scripts/linux/verify_project_brpc.sh` 及相关文档
- 构建策略：新增默认关闭的 `IM_ENABLE_BRPC`；仅允许在 Linux 且 `IM_ENABLE_PROTOBUF=ON` 时启用；通过 `IM_BRPC_ROOT` 使用仓库外的固定 brpc 构建产物
- 测试覆盖：普通消息成功回显、空消息边界、服务未启动连接失败、服务响应超过截止时间
- Windows 验证：关闭 Protobuf/brpc 完成干净配置、7/7 构建步骤和 CTest 10/10，通过且未影响原有基础工程
- CMake 保护验证：`IM_ENABLE_BRPC=ON` 但未启用 Protobuf 时配置失败；Windows 启用 brpc 时配置失败，两项均返回预期错误信息
- 剩余问题：在 Ubuntu 22.04 执行 `scripts/linux/verify_project_brpc.sh`，完成 brpc 开启模式的正式编译与测试

### 2026-08-03 - 用户 - 项目 brpc RPC Linux 复验

- 分支：`master`
- 基准提交：`ffad65f brpc.1`
- 验证方式：执行 `scripts/linux/verify_project_brpc.sh`
- 验证结果：项目 CMake 成功接入 brpc 1.16.0；CTest 全部通过，其中 `brpc`/`rpc` 标签包含 4 项真实 RPC 集成测试
- 剩余问题：建立 gflags 配置入口，为第一个业务服务提供监听地址、端口、超时和线程数配置

### 2026-08-03 - Codex - gflags RPC 服务配置骨架

- 分支：`master`
- 基准提交：`ffad65f brpc.1`
- 修改文件：`common/config/`、`cmake/Findbrpc.cmake`、顶层与测试 CMake、`tests/rpc_server_config_test.cpp` 及相关文档
- 配置项：`im_rpc_listen_address`、`im_rpc_listen_port`、`im_rpc_idle_timeout_s`、`im_rpc_thread_count`
- 测试覆盖：合法命令行解析、合法上下边界、空地址、越界端口、非法空闲超时、越界线程数和空解析参数
- 构建边界：配置库只在 Linux brpc 模式下启用，Windows 默认关闭模式不新增 gflags 依赖
- 剩余问题：在 Ubuntu 22.04 重新执行 `scripts/linux/verify_project_brpc.sh`，完成新增配置库与 8 项测试的正式复验

### 2026-08-03 - 用户 - gflags RPC 服务配置 Linux 复验

- 分支：`master`
- 基准提交：`2d2538e 加入gflags`
- 验证方式：执行 `scripts/linux/verify_project_brpc.sh`
- 验证结果：CTest 26/26 全部通过，0 个失败；其中 `config` 标签包含 8 项配置测试，`brpc` 标签包含 4 项真实 RPC 测试
- 剩余问题：正式实现第一个用户业务 RPC，并继续保持 Linux 干净构建验证

### 2026-08-03 - Codex - 用户名注册 RPC 原型（原记录称第一闭环）

- 分支：`master`
- 基准提交：`2d2538e 加入gflags`（本次未提交、未推送）
- 修改文件：`proto/rpc/user.proto`、`services/user/`、`tests/user_registration_rpc_test.cpp`、相关 CMake、脚本和文档
- 协议策略：保留课程 `UserRegisterReq`、`UserRegisterRsp`、`UserRegister` 的核心字段和命名，使用项目内部包 `im.rpc.user`
- 实现边界：内存仓储只保存昵称并保证进程内唯一；密码只做格式校验，不保存明文；MySQL/ODB、Redis、ES 和 cpp-httplib 暂不引入
- 测试覆盖：合法注册、重复昵称、昵称最小/最大长度和非法字符、密码最小/最大长度和非法字符，均通过真实 brpc Stub/Server 链路
- 剩余问题：在 Ubuntu 22.04 执行 `scripts/linux/verify_project_brpc.sh` 完成干净构建和全部 CTest

### 2026-08-04 - Codex - 按老师仓库重整执行路线

- 分支：`master`
- 本项目基准提交：`cdf7053`；老师仓库核对基线：`master` 提交 `0238559`
- 修改文件：`README.md`、`TASKS.md`、`docs/course-roadmap.md`、`docs/architecture.md`、`docs/environment.md`
- 核对内容：课程组件顺序、7 个服务及默认端口、注册/消息/历史链路、课程中间件版本、Qt Widgets 客户端和当前原型边界
- 路线调整：首屏只保留一个活动任务；锁定顺序为 Linux 复验 → `base.proto` → 公共模块 → Speech → File → User → Transmit → Message → Friend → Gateway → Docker/Qt 联调
- 验证命令：`git diff --check`，并检查修改文档的相对链接和行尾空白
- 验证范围：本次只修改文档，未修改 C++/CMake、未安装或启动依赖，因此不执行代码构建和 CTest
- 剩余问题：用户需在 Ubuntu 22.04 对 `cdf7053` 运行 `scripts/linux/verify_project_brpc.sh` 并回传完整输出
