# 跨账号与新对话交接说明

> 最近核对时间：2026-09-10。最近一次 Linux 稳定基线为 CTest 241/241（0 失败、44.42 秒、退出码 0）；Qt-0 至 Qt-8 已完成 Windows 与云端真实验收，Qt 当前 CTest 15/15。Qt-8 已在 `master@ba60b33` 关闭，QSS 资源编译与侧栏截断也已修复；Qt-9 已完成只读审计，用户确认保持一个完整阶段，预计 850～1,200 行生产代码，当前等待确认 1A/1B、2A/2B。3B 开发码默认关闭且未记录明文；可靠消费、好友服务改进 1A + 2A、网关 2B、网关优雅关停、真实短信 SDK、TTL + 心跳续约和 Outbox 保留为后续阶段。`myrealize.md` 仍是受保护的私人未跟踪文件。

## 1. 可直接粘贴到新对话的启动提示词

复制下面整段内容到新账号的新对话中：

```text
你现在接手我的 C++ 微服务即时通讯项目，角色是“项目导师 + 开发协作者”。项目最终要写进简历，用于寻找 C++ 后端实习；目标不只是替我生成代码，还要让我能解释架构、组件作用、核心接口、项目中的使用点、解决的问题、边界条件、取舍和基本排错。

当前 Windows 工作区：
C:\Users\FLAME\Documents\基于微服务的即时通讯系统

开始时先不要修改任何文件，也不要安装依赖、创建提交或切换分支。请依次完成：

1. 完整阅读项目根目录的 AGENTS.md。
2. 完整阅读 docs/account-handoff.md、TASKS.md、README.md、docs/course-roadmap.md、docs/architecture.md、docs/environment.md 和 docs/collaboration.md。
3. 运行：
   git status --short --branch
   git log -5 --oneline --decorate
4. 检查 TASKS.md 中用户、Codex 和另一个 AI 的职责，确认没有文件范围冲突。
5. 用简体中文向我报告：当前分支和 HEAD、跟踪文件是否干净、受保护的 `myrealize.md`、服务器 241 项 Linux 基线、Qt-0 至 Qt-8 完整验收结果、Qt-9 审计与待确认语义、Qt 十五阶段路线和下一项唯一小任务。若提示词、文档和仓库事实不一致，以仓库为准并明确指出差异。
6. 第一次回复到此停止：只能核对 Git、TASKS、真实进度和下一项任务；不要讲解新协议，不要修改文件、安装依赖、编码、切换/创建分支、暂存、提交或推送。
7. 等我确认后再继续。不要重做已完成的服务器、协议、网关、公共模块、数据层或 Qt-0 至 Qt-8；第二次推进先读取 `docs/qt-friend-management-learning.md`，只核对并确认 Qt-9 的两项语义。确认前不实现申请处理、删除、通知、会话、消息或 Docker。

固定协作方式：

- 每个阶段先说明它在整体架构中的位置、本次解决什么、明确不做什么。
- 学习材料只保留当前链路所需的最小内容；每个小阶段总计只问 1～2 个关键问题，并具体指出回答哪里正确、部分正确或错误。
- 我没有学过 Qt；涉及 Qt 时从 `QObject`、信号与槽、事件循环、`QString`/`QByteArray`、异步网络和 QtProtobuf 生成方式讲起，不要默认我已有 Qt 基础。
- 回答不完整时先简短纠正，然后继续推进；不反复考试。只有误解会直接影响架构、安全或协议兼容时才暂停实现。
- 默认只写 3～4 项高价值测试覆盖成功、失败和边界；除高风险兼容问题外，不逐字段堆叠 GTest，也不写冗长学习文档。
- 每次新增或修改代码后，必须给出动态的“建议阅读顺序”：可点击绝对路径、重点类/函数/字段，以及与下一步的关系。
- 默认由 Codex 自主完成 Windows 侧功能分支、精确暂存、提交和推送，然后给我 Linux 正式验收命令；我只在 Linux 执行正式验收并返回完整输出。
- Linux 通过后，Codex 记录真实结果、提交并推送验收文档，再核对祖先关系，执行 `git merge --ff-only` 合并与推送 `master`；不能把预期结果写成已通过，也不因同一提交合并到 `master` 而要求重复测试。
- Codex 已获持续授权，可根据任务闭环自主 commit、push、创建/切换功能分支，并在验收后执行经核对的 fast-forward 合并；仍禁止改写历史、强制推送或提交我的私人文件。
- `myrealize.md` 是我的私人未跟踪文件：永远不要读取、修改、删除、暂存或提交；必须使用精确文件列表暂存。
- 老师课程资料和固定仓库版本是功能与技术选型的第一依据；改进建议单独记录，不能擅自替换课程架构。
- 使用 C++17/CMake；每个手写 C++ 函数实现末尾添加“函数名：作用”的简体中文尾注释；自有类成员变量以 _ 开头；不修改自动生成或第三方代码。
- 正式构建在 Ubuntu 22.04 服务器完成，最多使用 2 个编译任务。
- TASKS.md 是多 AI 所有权与交接的唯一登记点；同一工作区内发现其他 AI 的修改时先停止确认。
- 每完成一个服务器业务闭环，都要安排对应 Qt 接入任务验证真实协议；当前不必先学完整 Qt，也不能把全部客户端工作拖到项目末尾。

教学目标按实习面试标准：先掌握组件特点、常用接口、项目作用和关键链路，再在真实实现时深入特性、故障和取舍，不要求一开始研究所有组件源码。
```

新对话的第一次回复应当只是“核对与复述”。这是硬边界，不能直接开始教学或写代码。

## 2. 项目目标与资料优先级

项目使用 C++17 跟随老师课程，实现微服务即时通讯后台和 Qt 6 桌面客户端，最终用于简历和 C++ 后端实习面试。

用户当前没有 Qt 学习基础。后续涉及客户端时，应先用 C++ 学习者能够理解的方式解释 Qt 对象模型、信号槽、事件循环、常用容器/字节类型和异步网络，再阅读具体界面代码；不能把“Qt 是正式交付部分”误解为要求用户现在先学完整 Qt。

需要按问题类型选择事实来源，不能用一种文档覆盖另一种职责：

- **仓库状态与协作所有权**：当前用户指令、实际 Git 状态、根目录 [AGENTS.md](../AGENTS.md) 和 [TASKS.md](../TASKS.md) 是依据；旧提示词或旧快照不能覆盖当前工作树。
- **课程功能、协议字段与技术选型**：老师 PDF、课堂要求和老师仓库固定提交 `0238559` 是第一依据；`TASKS.md` 只能安排实现顺序，不能擅自改写课程契约。
- **本项目实现与测试事实**：[course-roadmap.md](course-roadmap.md)、[architecture.md](architecture.md)、当前源码和真实测试输出共同证明；若文档落后于 Git，应先记录差异并修正文档。
- **额外优化建议**：只能作为课程闭环之后的独立任务，未经用户确认不能替换前述基线。

`C:\Users\FLAME\Documents\New project\AGENTS.md` 目前主要描述另一个 memory-pool 项目，其中的仓库路径、远程地址、`master` 工作方式和测试命令不适用于本项目。本项目已单独授权 Codex 处理提交、推送、功能分支创建/切换和 fast-forward 合并，用户只需执行 Linux 正式验收命令；不得复制 memory-pool 路径或命令。

老师仓库只作为个人学习参考，不设置为本项目 `origin`，不提交老师 PDF、视频或完整最终源码，也不复制密钥。课程架构优先；若想增强安全性或工程质量，应先按课程完成最小闭环，再单独记录增强任务。

## 3. 当前仓库与环境快照

| 项目 | 已确认信息 |
|---|---|
| Windows 工作区 | `C:\Users\FLAME\Documents\基于微服务的即时通讯系统` |
| Git 远程 | 私有 Gitee：`https://gitee.com/FLAME-1207/messaging-system.git` |
| 最近 Linux 验收稳定节点 | 开发态验证码配置回归（CTest 241/241，0 失败，总耗时 44.42 秒，退出码 0） |
| 最近课程协议代码节点 | `4b3f884 feat(proto): 实现实时通知notify协议` |
| 最近完成实现 | Qt-10 会话与群聊 `1A + 2A + 3A`；Windows CTest 20/20 与云端三账号在线、离线恢复真实验收通过 |
| 当前唯一任务 | Qt-11 文字消息实时闭环；尚未开始课程与现状只读审计 |
| 当前分支 | Qt-10 闭环后为 `master`；实际 HEAD 与远端同步状态以新对话现场 Git 为准 |
| 工作树 | 用户已有 `improve.md` 修改与受保护的私人未跟踪文件 `myrealize.md`；均不得读取、覆盖或提交 |
| Linux 仓库 | `~/git/messaging-system` |
| Linux 环境 | Ubuntu 22.04.5、GCC 11.4.0、CMake 3.22.1 |
| 服务器资源 | 2 核、约 1.9 GiB 内存、2 GiB Swap；构建并发最多 2 |
| 固定协议/RPC依赖 | Protobuf/protoc 3.12.4、brpc 1.16.0 |
| Windows 工作方式 | VS Code + PowerShell + Git；正式依赖以 Linux 结果为准 |
| Qt 目标 | Windows，Qt 6 + Qt Widgets；后续还需要 Network、WebSockets、Protobuf、Multimedia |

新对话仍必须重新运行 `git status` 和 `git log`，因为本快照之后可能已经提交本交接文档或开始下一分支。

本提示词按“同一台 Windows 电脑上切换账号”编写。若以后换电脑或重新 clone，必须先替换 Windows/Linux 绝对路径，并重新定位老师参考仓库，不能照搬本机临时目录。

## 4. 已完成里程碑与证据

| 阶段 | 代码提交 | 合并后提交 | Linux 结果 |
|---|---|---|---|
| CMake/GTest/spdlog/gflags/Protobuf/brpc 与注册原型基线 | `cdf7053` / `aad1ccc` | `aad1ccc` | CTest 30/30，退出码 0 |
| 公共 `base.proto` | `83da6bc` | `bc1afe6` | CTest 38/38，退出码 0 |
| 用户服务 RPC 协议 | `51436e6` | `cec1d62` | CTest 45/45，0 失败，总耗时 0.55 秒，退出码 0 |
| 文件服务 RPC 协议 | `7917b25` | `0d7b8a5` | CTest 52/52，0 失败，总耗时 0.60 秒，退出码 0 |
| 语音识别 RPC 协议 | `8e60edf` | `f99112a` | CTest 59/59，0 失败，总耗时 0.66 秒，退出码 0 |
| 消息转发 RPC 协议 | `9cdff2e` | `9cdff2e`（fast-forward 合并节点） | CTest 66/66，0 失败，总耗时 0.66 秒，退出码 0 |
| 消息存储 RPC 协议 | `1487057` | `888629e`（含验收记录的 fast-forward 合并节点） | CTest 73/73，0 失败，总耗时 0.70 秒，退出码 0 |
| 好友管理 RPC 协议 | `c6c52ac` | `8933cc5`（含 Linux 验收记录） | CTest 77/77，0 失败，总耗时 0.67 秒，退出码 0 |
| 实时通知协议 | `4b3f884` | `d897e2e`（含 Linux 验收记录） | CTest 80/80，0 失败，总耗时 0.69 秒，退出码 0 |
| 网关协议整理 | 无代码 | `3c0ab70`（整理记录） | 28 条路由、统一鉴权模板、五类通知推送点 |
| Qt 生成入口 | `85b965f` | `678a1ad`（含学习验收记录） | `client/qt/` 9 协议副本 + `qt_add_protobuf` 生成入口 |
| brpc Channel 管理模块 | `382516f`（实现）/`81f8e18`（修复） | 本次验收记录 | CTest 89/89，0 失败，总耗时 9.25 秒，退出码 0 |
| 统一服务骨架 | `7c546e5` | `667ed71` | CTest 93/93，0 失败，总耗时 17.25 秒，退出码 0 |
| 可替换语音识别模拟服务 | `43e7041` | `114e32b` | CTest 98/98，0 失败，总耗时 17.31 秒，退出码 0 |
| 文件存储服务 | `08b6e3d` / `04177d6` | `4ebeac3` | CTest 103/103，0 失败，总耗时 22.22 秒，退出码 0 |
| ODB/MySQL 用户数据层 | `b6cfdb3` + 三项修复 | `42d4139` | CTest 107/107，0 失败，总耗时 18.14 秒，退出码 0 |
| Elasticsearch 用户索引 | `f128c87` | `8bef145` | CTest 111/111，0 失败，总耗时 23.44 秒，退出码 0；ES 4 项 |
| Redis 临时状态数据层 | `ea1c2f7` + 两项脚本兼容修复 | 本次验收记录 | CTest 115/115，0 失败，总耗时 31.74 秒；Redis 4 项 |
| ODB/MySQL 真实注册与 B1 密码存储 | `635602a` + `356b219` 测试计数修复 | 本次验收记录 | CTest 124/124，0 失败，总耗时 28.83 秒；相关测试 13 项 |
| 注册后 Elasticsearch 尽力同步 | `2766a82` | 本次验收记录 | CTest 126/126，0 失败，总耗时 25.34 秒，退出码 0；相关测试 15 项 |
| B1 + A 用户登录 | `0459334` | 本次验收记录 | CTest 133/133，0 失败，总耗时 24.05 秒，退出码 0；Redis 5 项 |
| 1A + 2A 用户资料元数据 | `ad265c1` + `8339504` 测试修复 | 本次验收记录 | CTest 140/140，0 失败，总耗时 26.95 秒，退出码 0；brpc 49 项 |
| 1A + 2A 用户头像 | `4532ddb` | `483743f` | CTest 148/148，0 失败，总耗时 31.26 秒，退出码 0；brpc 57 项 |
| 1A + 2A 手机号链路 | `3cb056f` | 本次验收记录 | CTest 164/164，0 失败，总耗时 33.32 秒，退出码 0；brpc 69 项、Redis 9 项 |
| 1B + 2B 消息转发服务 | `0b7130a` + `45e8fa0` RabbitMQ 4.3 兼容修复 | 本次验收记录 | CTest 173/173，0 失败，总耗时 38.26 秒，退出码 0；brpc 75 项、ODB 6 项、RabbitMQ 1 项 |
| 1B + 2B 消息存储服务 | `15773b2` + `32e9620` 测试包含修复 | 本次验收记录 | CTest 192/192，0 失败，总耗时 46.77 秒，退出码 0；brpc 86 项、ES 7 项、ODB 9 项、RabbitMQ 3 项 |
| 1B + 2B 好友管理服务 | `7d974bc` + `88ce917` 验收门禁修复 | 本次验收记录 | CTest 216/216，0 失败，总耗时 67.17 秒，退出码 0；brpc 104 项、ES 9 项、ODB 13 项 |
| 1A + 2A 网关服务 | `7930970` + `028103c` 标签门禁修复 | 本次验收记录 | CTest 240/240，0 失败，总耗时 95.96 秒，退出码 0；gateway 21 项、brpc 104 项 |

当前 241 项测试包括基础/配置、Protobuf/Echo、真实 brpc、ODB/MySQL 用户/消息/好友关系申请会话、消息转发与存储、好友管理、网关 HTTP/WebSocket、RabbitMQ 真实投递和消费、密码安全、ES 用户与文字消息索引、Redis B1 与验证码原子生命周期、开发态验证码配置、协议契约、UUID、Etcd、Channel、服务骨架、语音模拟和文件服务；最新正式回归中的 `brpc` 标签 105 项、`config` 8 项、`es` 9 项、`etcd` 3 项、`gateway` 21 项、`odb` 13 项、`rabbitmq` 3 项、`redis` 9 项。

正式 Linux 验证命令是：

```bash
cd ~/git/messaging-system
export IM_ES_HOST=http://127.0.0.1:9200/
export IM_RABBITMQ_URI=amqp://guest:guest@127.0.0.1:5672/
sudo -v
bash -n scripts/linux/verify_project_brpc.sh
IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh
echo $?
```

脚本会清理项目内 `build/brpc-linux`、执行干净配置和完整构建，并固定检查 brpc 1.16.0 与 Protobuf 3.12.4。不得在没有真实输出时声称测试通过。

## 5. 当前真正实现了什么

已经实现：

- CMake 工程和基础测试入口；
- spdlog 日志封装、gflags RPC 配置解析；
- Protobuf 生成链路和 brpc Echo/失败/超时验证；
- `base.proto` 公共用户、会话、消息和文件结构；
- 老师服务端版本的完整 `user.proto`、`file.proto`、`speech.proto`、`transmite.proto`、`message.proto`、`friend.proto` 和 `notify.proto` 协议契约；
- `UserRegister` 的昵称/密码输入检查、线程安全内存昵称判重和真实 brpc 集成测试。

必须避免的误判：

- `user.proto` 声明的 11 个 RPC 和公网网关路由已通过 Linux 验收；Qt 已完成认证、资料读取、资料修改和 Qt-8 好友发现，申请处理、会话和消息页面仍未实现，不能把当前纵向闭环等同于完整客户端交付。
- 正式用户服务已经使用 ODB/MySQL 持久化并保存/校验 PBKDF2 密码表示；`InMemoryUserRepository` 只保留为快速 RPC 测试替身。注册后 Elasticsearch 同步、B1 登录、资料、头像与模拟短信手机号链路均已验收；真实短信 SDK 与密钥仍未接入。
- `file.proto` 的 4 个 RPC 已生成并测试，后续已实现 `LocalFileStorage` 与文件服务闭环；当前仍是本地文件存储，不含对象存储、用户权限或云 SDK。
- `speech.proto` 的 1 个 RPC 已生成并测试，后续已实现可替换的模拟 ASR 服务；仍未接真实 SDK、外部平台或真实密钥。
- `transmite.proto` 的 1 个 RPC 已由正式消息转发服务实现并通过 Linux 验收，包含成员查询、完整消息构造、RabbitMQ 发布和 Etcd 注册；网关 HTTP/WebSocket 已接入，1B 仍明确没有发送者成员授权。
- `message.proto` 的 3 个 RPC 已由正式消息存储服务实现并通过 Linux 验收，包含 RabbitMQ 1B 消费、MySQL/Elasticsearch/文件持久化及最近、历史、搜索查询；2B 不做成员授权，网关路由已接入。
- `friend.proto` 的 9 个 RPC 已由正式好友服务实现并通过 Linux 验收，包含关系/申请/会话持久化、用户搜索及用户/最近消息组合；1B 保留多事务部分成功，2B 不做服务级资源授权，在线通知已由网关尽力推送。
- `notify.proto` 已完成协议、CMake 和 3 项契约测试，并在 Ubuntu 22.04 通过 CTest 80/80 正式验收（代码节点 `4b3f884`）；它是 WebSocket 通知信封，不是 brpc RPC 服务。
- ODB/MySQL、Elasticsearch 与 Redis 三项独立数据层均已通过 Linux 验收；RabbitMQ/AMQP-CPP 已接入消息转发发布和消息存储消费链并完成真实投递/消费测试；cpp-httplib 与 websocketpp 已接入网关并通过完整回归。
- Qt 是正式交付的一部分；当前 Qt-0 至 Qt-8 已完成工程、HTTP/Protobuf、认证、WebSocket、资料、好友发现与发送申请闭环，Qt-8 Windows 15/15 和云端双账号验收均已通过。Qt-9 只完成审计，尚未实现申请处理、删除或通知更新。

主要代码入口：

- `proto/base.proto`、`proto/rpc/{user,file,speech,transmite,message,friend,notify}.proto`：已通过 Linux 的公共与内部协议契约；
- `services/user/`：已验收的注册、登录、资料、头像与手机号实现；`services/transmit/`、`services/message/` 与 `services/friend/`：已验收的消息转发、存储和好友实现；`services/speech/` 与 `services/file/`：已验收的低依赖服务；
- `common/logging/`、`common/config/`、`common/id/`、`common/etcd/`、`common/channel/`、`common/service/`、`common/odb/`、`common/es/`、`common/redis/`、`common/rabbitmq/`：已接入并验收的公共与数据模块；
- `tests/`：当前 Linux 稳定基线为 CTest 241/241；
- `scripts/linux/verify_project_brpc.sh`：正式 Linux 验收入口。

## 6. 已建立的关键技术理解

新对话可以简短复习，但不必把下列内容从零重讲：

- brpc：客户端通过 Channel 连接服务监听的 IP/端口；Server 接收请求后，依据已注册的 Protobuf service/method 分派到处理函数。请求不会“自己寻找处理函数”。
- Protobuf `package`：会影响生成的 C++ 命名空间和 brpc 服务全名；字段编号决定线上的兼容关系，类型名能解析不等于旧代码还能调用原服务。
- proto3 presence：普通非 optional 标量无法区分“没传”和“显式传默认值”；optional 标量可以调用 `has_*()`。单个 message 字段天然具有 presence，即使没有写 optional 也能调用 `has_*()`，但仍不等于 required。
- `repeated`：保留元素顺序和重复项；`map`：唯一键查找、不保证遍历顺序、重复键后值覆盖前值。
- Protobuf 只负责结构和编码，不验证昵称规则、文件权限、声明大小与真实字节数等业务合法性。
- 文件下载必须区分“没有 `file_data`”与“存在 `file_data` 但内容为空的零字节文件”。
- CMake 中协议的 `import` 只描述 schema 依赖；生成顺序、头文件使用要求和生成对象符号还要通过 target dependency/link 处理。

组件面试学习标准是：先能说出特点、常用接口、在本项目中的位置、解决的问题和关键失败边界，再在实际接入时深入配置、生命周期、并发和故障恢复，不要求一开始阅读组件全部源码。

## 7. 组件状态与计划使用点

| 组件 | 当前状态 | 后续作用 |
|---|---|---|
| Protobuf、brpc、gflags、spdlog、GTest | 已正式接入并通过 Linux 验收 | 协议、内部 RPC、配置、日志和测试 |
| Etcd | 已正式接入并通过 Linux 验收 | 服务注册、发现、上下线和 Channel 生命周期 |
| MySQL + ODB | 独立数据层、用户、消息和好友服务已通过 Ubuntu 216/216 验收 | 网关只读取各业务服务结果，不直接持久化业务表 |
| Redis | B1 登录与手机号验证码原子状态层已通过 Ubuntu 164/164 验收 | 登录会话、在线状态、验证码和网关鉴权 |
| Elasticsearch | 用户/消息索引、好友搜索分型已通过 Linux 7.17.21 + IK 验收 | 已用于好友用户搜索和文字消息搜索 |
| RabbitMQ + AMQP-CPP | RabbitMQ 4.3.4、AMQP-CPP 4.3.27 已接入消息发布与消费并通过真实投递/消费测试 | 可靠确认、重试、死信与 Outbox 留待后期改进 |
| cpp-httplib | 已接入网关并通过 Ubuntu 240/240 验收 | 网关 HTTP POST 入口 |
| websocketpp | 已接入网关并通过 Ubuntu 240/240 验收 | 网关向在线 Qt 客户端主动推送 |
| Qt 6 | Qt-0 至 Qt-10 已完成工程、网络、认证、资料、好友、会话与群聊闭环；当前 Windows CTest 20/20 | Qt-11 起继续实现文字消息、历史与富媒体，最终完成 Windows 交付 |
| 短信 DMS / 语音 ASR | 可替换模拟实现已接入；不接入真实密钥 | 核心链路稳定后再评估真实 SDK |

七个服务器服务与 Qt-0 至 Qt-10 已验收；下一步只读核对 Qt-11 文字消息从网关、转发、RabbitMQ、存储到客户端会话状态的完整链路，不在审计和语义确认前编码。好友 1A + 2A、网关 2B、头像垃圾回收、TTL + 网关心跳续约与 Transactional Outbox 保留为项目后期可靠性优化。

已经学习过、后续按使用点复习的常见接口与区别：

- Elasticsearch：理解倒排索引、索引/文档、写入、查询、删除和批量操作；在本项目中用于用户与文字消息搜索，不代替 MySQL 的权威数据。
- cpp-httplib：重点是 `httplib::Server`、路由注册、`listen`，以及 `httplib::Client` 的请求接口；只用于客户端到网关的 HTTP 层，不替代内部 brpc。
- websocketpp：重点是 Asio 初始化、open/close/message handler、监听运行和 `send`；用于网关维护长连接并主动推送在线通知。
- ODB：重点是编译期代码生成、`database`、`transaction`、`persist`、`load/query`、`update` 和 `erase`；后续负责 MySQL 对象持久化，不要手改生成代码。
- RabbitMQ/AMQP-CPP：重点是连接/Channel、exchange、queue、binding、publish、consume、ack/nack 和 Publisher Confirm；它解耦内部实时转发与异步持久化，不负责 Qt 在线推送。
- Etcd：重点是 lease、keepalive、put/get/watch 和服务上下线；它解决“调用哪个实例”，brpc 解决“怎样发起 RPC”。

当前面试准备只要求能说明这些组件的特点、常用接口族、项目使用点和关键失败边界。等组件正式进入代码时，再深入配置、封装、生命周期、并发与故障恢复。

## 8. 固定开发与教学循环

每个任务严格走完一个闭环：

1. **审计**：读取 `AGENTS.md`、`TASKS.md`、Git 状态和老师资料，登记所有权，明确本次不做什么。
2. **学习**：只说明组件/协议的关键位置、接口和项目作用；每个小阶段总计只问 1～2 个理解题，不因回答不完整反复考试，也不重复已经纠正并掌握的概念。
3. **设计**：只制定一个可验收的小范围，先锁定协议和边界，不提前扩展依赖。
4. **实现**：保留用户已有修改；C++17；自有成员 `_` 前缀；每个手写函数实现尾部写中文“函数名：作用”注释。
5. **测试**：默认保留 3～4 项高价值测试覆盖成功、失败和边界；除高风险兼容协议外，不逐字段堆叠 GTest。公共协议或 CMake 变化必须干净构建。
6. **阅读**：代码完成后给用户动态“建议阅读顺序”；Qt 内容按初学者解释对象、信号槽、事件循环和异步链，再用最多 1～2 题确认关键链路。
7. **同步**：Codex 在核对暂存范围和验证结果后，自主提交并推送功能分支，不提交用户私人文件。
8. **Linux 验收**：用户在 `~/git/messaging-system` 拉取功能分支，最多 2 并发，回传完整输出、耗时和退出码。
9. **记录与合并**：先记录真实结果；由 Codex 提交验收文档、核对提交关系并执行 `git merge --ff-only` 到 `master`，再推送。若 `master` 只是快进到已经验证的同一提交，不要求用户重复 Linux 测试。
10. **领取下一步**：前一阶段完全闭环后才更新唯一任务。

用户希望每一步都知道“正在做什么、为什么做、如何连接前后模块”，但更重视向完整项目业务闭环推进，而不是长时间停留在低风险协议细节。不要连续完成大量代码后才统一讲解，也不要把当前无关的组件底层细节一次讲完。

## 9. Git 与多 AI 防冲突

- `master` 只保存已通过 Linux 验收的可运行版本；功能开发优先创建 `feature/<name>`。
- Codex 已获持续授权，可自主 commit、push、创建/切换功能分支，并在验收后执行已核对提交关系的 fast-forward 合并；禁止改写历史、强制推送、删除用户修改或提交私人文件。
- 用户、Codex 和另一个 AI 必须先在 `TASKS.md` 分配互不重叠的文件或目录。
- 同一个工作目录不能让两个 AI 同时切换分支或修改同一文件；确需并行时使用独立 clone 或 `git worktree`，并继续登记所有权。
- `myrealize.md` 是已知且受保护的用户私人未跟踪文件，永不读取、修改、删除、暂存或提交；它本身不构成阻塞。暂存必须使用精确文件列表。
- 发现除 `myrealize.md` 外的陌生未跟踪文件、用户修改或重叠改动时先停止确认。
- 老师仓库不是 `origin`，课程资料只放在被 Git 忽略的位置。

每次交接必须写明：当前分支、基线/HEAD、修改文件、已运行测试、未验证事项、下一项唯一任务。

## 10. 下一阶段建议路线

ODB/MySQL、Elasticsearch 与 Redis 三项独立数据层、六个业务子服务和网关均已闭环，最近稳定服务器基线为 CTest 241/241。Qt-3 至 Qt-6 已完成用户名认证、WebSocket 鉴权、个人资料只读和手机号认证。下一步是：

1. 读取老师固定提交中的昵称、签名、头像和手机号换绑页面与数据中心调用链；
2. 核对 `SetUserNickname`、`SetUserDescription`、`SetUserAvatar`、`SetUserPhoneNumber` 的公共协议、网关可信 Session 覆盖和用户服务失败边界；
3. 核对当前 `ProfileController/UserApi/AppWindow` 如何只在服务端成功后更新资料，并明确头像选择、2 MiB 上限、换绑验证码和失败重试行为；
4. 形成只覆盖 Qt-7 的学习说明，用户确认一致性与交互语义后再冻结约 450～600 行实现范围，不提前进入好友、会话、聊天或主界面视觉重做。

真实短信/语音 SDK 继续等待对应业务阶段。网关优雅关停、无 TTL 登录状态、头像旧文件治理和完整聊天主界面均按现有路线单独实施，不在 Qt-7 审计中顺手修改。

老师固定提交 `0238559` 是课程事实来源；进入 Qt-7 必须重新读取课程资料编辑页面、当前公共协议、网关路由和项目实际状态代码，不能凭文件名或记忆补写字段。

## 11. 恢复工作检查清单

新对话开始后逐项确认：

- [ ] 已完整阅读根目录 `AGENTS.md` 和本交接文档；
- [ ] 已运行 `git status --short --branch`；
- [ ] 已运行 `git log -5 --oneline --decorate`；
- [ ] 已确认 `master` 与 `origin/master` 的真实关系；
- [x] 已确认稳定基线记录为 1A + 2A 网关服务（CTest 240/240），并以实际 Git 结果校正；
- [ ] 已读取 `TASKS.md` 的唯一任务和多 AI 所有权；
- [ ] 已确认 `myrealize.md` 是受保护的私人未跟踪文件，不读取、不修改、不暂存；
- [ ] 已区分“协议完成”“业务实现完成”“组件已接入”三种状态；
- [x] 已确认当前 Linux 完整回归基线为 241/241，七个服务器服务已闭环；
- [x] 已确认 Qt 完整路线分为十五个阶段；Qt-8 已完整关闭，Qt-9 由用户确认保持一个完整阶段并等待语义确认；
- [ ] 已确认 Linux 正式验证目录、构建并发全局最多为 2，ES/低内存验收使用 1；
- [ ] 已说明当前小任务、明确不做项和验收标准；
- [ ] 已确认 Redis 理解题由用户回答，未替用户伪造答案，且实现未超出独立数据层边界。

只要仓库状态与本快照不同，就先向用户说明差异并更新交接记录，不要假定旧快照永远正确。
