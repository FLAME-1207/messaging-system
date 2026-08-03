# 项目任务看板

## 协作状态

| 参与者 | 当前职责 | 可修改范围 | 状态 |
|---|---|---|---|
| 用户 | 确认课程要求、提供 Linux 测试结果 | 全项目 | 进行中 |
| Codex | 第一个用户注册 RPC 业务闭环 | `proto/rpc/user.proto`、`services/user/`、相关测试、CMake 与文档 | 待 Linux 复验 |
| 另一个 AI | 暂未分配 | 暂不修改 | 待分配 |

## 阶段 0：项目初始化

- [x] 初始化 Git 仓库（用户已完成）
- [x] 建立项目专用 `AGENTS.md`
- [x] 建立 CMake 最小工程
- [x] 建立架构、环境和协作文档
- [x] 完成 Windows 最小程序验证（MinGW GCC 15.2.0）
- [x] 确认 Linux 发行版、版本和硬件资源
- [x] 配置用户自己的远程 Git 仓库
- [x] 创建首次基线提交
- [x] 将 `master` 首次推送到 Gitee
- [x] 在 Linux 克隆仓库并通过标准 CMake 构建验证

验收条件：最小程序可编译运行；Linux 环境和远程仓库信息明确；工作区无意外生成文件。

当前验证结果：Windows 基础构建已通过 10/10 测试；Ubuntu 22.04 已在提交 `4248e2d` 上启用 `IM_ENABLE_PROTOBUF=ON` 完成配置、全量编译和测试，使用 GCC 11.4.0、Protobuf/protoc 3.12.4，14/14 测试通过。

## 阶段 1：公共协议与基础组件

- [ ] 从老师文档整理 `base.proto`
- [ ] 定义用户、会话、消息和通知公共结构
- [x] 添加 Protobuf 生成规则（Ubuntu 22.04 已启用验证，CTest 14/14 通过）
- [x] 整理 brpc 课程资料与官方构建差异，形成后续接入准备文档
- [x] 建立日志封装（Windows 与 Ubuntu 22.04 均已验证）
- [x] 建立配置解析骨架（Ubuntu 22.04 已完成 8 项配置测试复验）
- [ ] 建立 ID 生成接口
- [x] 建立 gtest 测试入口（Windows 与 Ubuntu 22.04 均已验证）

验收条件：公共协议可生成 C++ 代码；公共库可独立编译；基础测试通过。

### brpc 接入门槛（阶段 1-2）

- [x] 在 Ubuntu 22.04 完成当前基础工程的标准 CMake 全量复验
- [x] 固定课程兼容的 Protobuf 3.12.4 与 brpc 1.16.0 组合
- [x] 独立编译并运行 Apache brpc 官方 Echo 服务端和客户端
- [x] 使用项目 CMake 建立最小内部 RPC 成功、失败和超时测试
- [ ] 第一个业务服务可运行后，再实现 Channel 管理并与 Etcd 服务发现衔接

详细准备步骤见 `docs/brpc-preparation.md`。在上述门槛满足前，不把 brpc 依赖加入主工程。

### 用户服务第一闭环

- [x] 按课程核心命名定义 `UserRegisterReq`、`UserRegisterRsp` 和 `UserRegister` RPC
- [x] 实现用户名与密码格式校验
- [x] 实现线程安全且可替换的内存昵称仓储
- [x] 覆盖合法注册、重复昵称和输入边界的真实 brpc RPC 测试
- [ ] 在 Ubuntu 22.04 执行干净构建并通过全部 CTest
- [ ] 登录阶段开始前确定密码摘要方案并引入持久化用户仓储

## 后续里程碑

1. 用户名注册、登录与会话鉴权，同时接入 Qt 登录界面。
2. 用户资料与好友关系，同时接入 Qt 用户资料和好友界面。
3. 会话、文字消息和 WebSocket 推送，同时完成 Qt 聊天主界面。
4. RabbitMQ 异步消息存储与历史查询，同时完成 Qt 历史消息展示。
5. 文件、图片和语音消息，同时完成 Qt 文件选择、上传和展示。
6. 短信、语音云服务、Docker 联调和 Qt 客户端打包。

## Qt 客户端待确认项

- [x] 确认使用 Qt 6
- [ ] 确认 Qt Widgets 或 QML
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

### 2026-08-03 - Codex - 用户名注册 RPC 第一闭环

- 分支：`master`
- 基准提交：`2d2538e 加入gflags`（本次未提交、未推送）
- 修改文件：`proto/rpc/user.proto`、`services/user/`、`tests/user_registration_rpc_test.cpp`、相关 CMake、脚本和文档
- 协议策略：保留课程 `UserRegisterReq`、`UserRegisterRsp`、`UserRegister` 的核心字段和命名，使用项目内部包 `im.rpc.user`
- 实现边界：内存仓储只保存昵称并保证进程内唯一；密码只做格式校验，不保存明文；MySQL/ODB、Redis、ES 和 cpp-httplib 暂不引入
- 测试覆盖：合法注册、重复昵称、昵称最小/最大长度和非法字符、密码最小/最大长度和非法字符，均通过真实 brpc Stub/Server 链路
- 剩余问题：在 Ubuntu 22.04 执行 `scripts/linux/verify_project_brpc.sh` 完成干净构建和全部 CTest
