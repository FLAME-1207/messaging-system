# 七服务完整联调与 Docker 部署学习说明

> 审计日期：2026-09-16。课程事实以老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 为准；项目事实以 `master@d4d0b3c`、当前七个服务入口和 `scripts/linux/im_stack.sh` 为准。本文只完成 Docker-0 只读审计与候选语义，不安装 Docker、不创建镜像、不迁移现有数据，也不把老师配置中的凭据带入项目。

## 1. 这一阶段究竟要解决什么

服务器和 Qt 客户端的业务功能已经分别闭环，但目前的云端运行方式仍是：

- MySQL、Redis、Etcd、Elasticsearch、RabbitMQ 由 systemd 管理；
- 七个 C++ 业务服务由 `scripts/linux/im_stack.sh` 生成本地 gflags 文件后作为宿主机进程启动；
- Windows Qt 客户端通过 SSH 隧道访问网关的 `9000/9001`；
- 文件数据、数据库数据和消息索引都已经存在于当前服务器环境。

Docker 阶段不能只追求“容器都显示 Up”。真正的目标是把以下内容固化为可重复、可检查、可回滚的部署契约：

1. 五个基础组件的版本、健康状态和持久化位置；
2. 七个业务服务的镜像、配置、依赖顺序与服务发现地址；
3. 数据库表、Elasticsearch 索引、RabbitMQ 交换机/队列和文件目录的初始化边界；
4. 只有网关对宿主机开放，内部 RPC 与中间件只在 Compose 网络通信；
5. 在 2 核、1.9 GiB 内存和 2 GiB Swap 的云服务器上可控启动、停止和恢复；
6. Qt 已验收的注册、登录、好友、会话、文字、图片、文件、语音和历史查询链路在部署切换后仍成立。

因此，本阶段是“部署模型迁移 + 全链路回归”，不是重新实现业务服务。

## 2. 课程固定实现

### 2.1 课程 Compose 的组成

老师固定提交的 `code/server/docker-compose.yml` 使用 Compose 3.8，包含十二个容器：

| 类别 | 组件 | 固定版本或入口 |
|---|---|---|
| 基础组件 | Etcd | `quay.io/coreos/etcd:v3.3.25` |
| 基础组件 | MySQL | `mysql:8.0.39` |
| 基础组件 | Redis | `redis:6.0.16` |
| 基础组件 | Elasticsearch | `elasticsearch:7.17.21`，单节点 |
| 基础组件 | RabbitMQ | `rabbitmq:3.9.13` |
| 业务服务 | file / friend / gateway / message / speech / transmite / user | 各目录单独构建 Ubuntu 22.04 镜像 |

课程 Dockerfile 的共同模式是：

1. 以 Ubuntu 22.04 为运行基础；
2. 创建 `/im/bin`、`/im/conf`、`/im/logs` 与 `/im/data`；
3. 复制已经编译好的服务二进制；
4. 将宿主机收集的动态库复制到系统库目录；
5. 使用 `nc` 配合 `entrypoint.sh` 等待依赖端口，再启动服务。

课程 Compose 使用 `depends_on` 表达容器启动先后，再由入口脚本等待端口。它展示了课程期望的七服务容器化形态，但没有形成完整的健康检查和生产安全边界。

### 2.2 课程启动依赖

按老师 Compose 可整理出以下依赖：

```text
Etcd ──────────────> file / speech
MySQL + Redis + ES + Etcd + file ──> user
MySQL + ES + RabbitMQ + Etcd + user + file ──> message
MySQL + ES + Etcd + user + message ───────────> friend
MySQL + RabbitMQ + Etcd + user ───────────────> transmite
Etcd + Redis + 六个业务服务 ──────────────────> gateway
```

课程入口只等待基础组件端口。服务之间仍通过 Etcd 注册发现，网关不会因为 `depends_on` 就自动知道某个 RPC 已经可以处理业务。

### 2.3 课程实现不能直接复制的部分

| 课程做法 | 当前风险 | 本项目处理原则 |
|---|---|---|
| 配置写死具体宿主机 IP | 换机器或 Compose 网络后失效 | 使用服务 DNS 名称和环境生成配置 |
| 示例配置含固定凭据 | 会把敏感信息写入 Git 或镜像层 | 只从被忽略的本地环境文件注入，禁止默认真实密码 |
| 只用 `nc -z` 等端口 | 端口已开不代表数据库、索引或 RPC 已就绪 | 基础组件使用健康检查，业务服务增加端口与注册双重门槛 |
| 全部端口映射到宿主机 | 扩大攻击面，并与当前 systemd 服务冲突 | 默认只发布网关 `9000/9001` |
| 七份近乎相同的运行镜像 | 重复复制依赖，构建慢、占用大 | 候选方案中优先共用一个业务运行镜像 |
| `restart: always` | 配置错误时无限重启，掩盖首个失败原因 | 开发联调使用可观察的有限重启策略 |
| 直接挂载相对数据目录 | 权限、属主和旧数据边界不清楚 | 默认新命名卷；旧数据只做显式导入 |

## 3. 当前项目事实

### 3.1 七个业务服务与端口

| 服务 | 当前可执行文件 | 容器内端口 | Etcd 服务名 |
|---|---|---:|---|
| 文件 | `im_file_service_server` | 10002 | `/service/file_service` |
| 用户 | `im_user_service_server` | 8000 | `/service/user_service` |
| 消息存储 | `im_message_storage_service_server` | 10005 | `/service/message_service` |
| 好友 | `im_friend_service_server` | 10006 | `/service/friend_service` |
| 消息转发 | `im_message_transmit_service_server` | 10004 | `/service/transmite_service` |
| 语音 | `im_speech_service_server` | 10001 | `/service/speech_service` |
| 网关 | `im_gateway_server` | 9000 / 9001 | 不注册为内部 RPC 服务 |

最明显的课程差异是用户服务：课程配置使用 `10003`，当前项目正式入口使用 `8000`。部署文件必须以当前实现为准，不能为了外观一致把已经验收的端口契约改回课程值。

### 3.2 当前进程式联调已经提供的能力

`scripts/linux/im_stack.sh` 已经完成了 Docker 编排前最重要的运行契约：

- 固定七个业务二进制和端口；
- 按 `file -> user -> message -> friend -> transmit -> speech -> gateway` 启动；
- 每个服务单独生成权限为 `600` 的 gflags 文件；
- 敏感 MySQL 密码不出现在业务进程命令行；
- 校验 PID 对应的真实可执行文件，避免误杀复用 PID；
- 检查端口、聚合日志，并按逆序停止服务；
- 允许语音服务按阶段启用；
- 已支撑 Qt-15 的七服务云端真实验收。

Docker 实现应复用这些已验证的参数语义，而不是重新从老师的旧配置猜测当前服务需要什么。

### 3.3 当前数据与初始化边界

仓库已有 MySQL 建表脚本：

- `scripts/sql/create_user_table.sql`；
- `scripts/sql/create_chat_session_member.sql`；
- `scripts/sql/create_friend_tables.sql`；
- `scripts/sql/upgrade_user_password_hash.sql` 仅供旧表升级，不应和全新建库混用。

当前还没有一个统一的“全新部署初始化清单”。至少还需要核对：

- 三组 MySQL 表脚本的执行顺序与幂等性；
- Elasticsearch 用户索引、消息索引和 IK 分词器准备方式；
- RabbitMQ 交换机、队列和绑定由应用声明还是预创建；
- 现有 `/im/data/` 文件 ID 与数据库记录如何保留；
- 已存在的 MySQL/Redis/ES/RabbitMQ 数据是否迁移，还是为 Docker 验收建立独立空环境。

在这些问题冻结前，不能把现有云端数据目录直接挂进新容器。

### 3.4 当前环境约束

| 项目 | 已知事实 | 对部署的影响 |
|---|---|---|
| 云服务器 | 2 核、1.9 GiB RAM、2 GiB Swap | 禁止高并发构建和十二容器无序同时冷启动 |
| Docker | 尚未安装 | 安装与镜像拉取必须作为独立人工步骤验收 |
| RabbitMQ | 宿主机实测为 4.3.4 | 课程镜像 3.9.13 与现有数据不能直接互换 |
| Elasticsearch | 7.17.21 + IK 已用于现有验收 | 新镜像必须明确 IK 插件来源与版本 |
| C++ 依赖 | brpc、Etcd C++、ODB、ES、Redis++、AMQP-CPP 分散安装 | 业务镜像必须验证动态库闭包，不能只复制可执行文件 |
| Qt | Windows 便携包已完成 | Qt 不进入 Linux Compose，继续通过 SSH 隧道访问网关 |

## 4. 容器网络与配置映射

Compose 网络中不能继续把 `127.0.0.1` 当成所有组件的地址。每个容器里的回环地址只指向该容器本身。

建议的内部 DNS 映射是：

| 配置项 | 容器内候选值 |
|---|---|
| Etcd | `http://etcd:2379` |
| MySQL | `mysql:3306` |
| Redis | `redis:6379` |
| Elasticsearch | `http://elasticsearch:9200` |
| RabbitMQ | `amqp://<用户>:<密码>@rabbitmq:5672/` |
| 文件服务注册地址 | `file:10002` |
| 用户服务注册地址 | `user:8000` |
| 消息存储注册地址 | `message:10005` |
| 好友服务注册地址 | `friend:10006` |
| 消息转发注册地址 | `transmit:10004` |
| 语音服务注册地址 | `speech:10001` |

业务服务监听地址应允许容器网络访问；网关 HTTP/WebSocket 也必须监听容器内的所有接口。宿主机端口发布与进程监听地址是两个不同层次，不能混为一谈。

## 5. 推荐的阶段拆分

### Docker-0：只读审计与语义冻结

本文件所在阶段。产物是课程差异、当前调用链、风险、选择项和验收矩阵，不安装或修改运行环境。

### Docker-1：基础组件 Compose

只编排五个基础组件，并让现有宿主机七服务通过明确端口访问它们。目标是先验证：

- 镜像版本与健康检查；
- 命名卷、初始化脚本和本地环境变量；
- 2GB 服务器上的受限启动顺序；
- 停止容器后数据恢复；
- 不触碰当前业务镜像与动态库打包。

这一阶段是迁移护栏，不是最终交付形态。

### Docker-2：七服务共享运行镜像

构建一个包含七个已编译二进制及完整动态库闭包的 Ubuntu 22.04 运行镜像。Compose 中七个 service 复用同一 image，但使用不同命令、配置和数据卷。

相比老师的七份重复 Dockerfile，这种方式仍保留七进程/七容器边界，同时减少镜像层重复。镜像必须记录：

- 源码提交；
- 编译器与 CMake 配置；
- 七个二进制清单；
- `ldd` 无 `not found`；
- 非 root 运行用户；
- 不包含本地环境文件和真实凭据。

### Docker-3：完整 Compose 与端到端验收

在独立数据环境中启动五个基础组件和七个业务服务，先做服务健康与 Etcd 注册核对，再让 Windows Qt 通过 SSH 隧道复验主链路。全部通过后，才讨论是否迁移现有云端数据。

## 6. 需要用户确认的四组语义

### 1. 实施顺序

- **1A（推荐）**：按 Docker-1 基础组件、Docker-2 业务镜像、Docker-3 全栈验收三步推进；每步可独立回滚。
- **1B**：直接创建十二容器完整 Compose，再集中排查版本、镜像、网络、初始化和资源问题。

推荐 1A。当前服务器资源有限，且 Docker 尚未安装；拆分能够明确失败属于基础组件还是业务镜像。

### 2. 业务镜像结构

- **2A（推荐）**：一个版本化业务运行镜像，七个 Compose service 复用镜像并各自运行一个二进制。
- **2B**：沿用课程形式，为七个服务分别维护 Dockerfile 和镜像。

推荐 2A。服务进程边界不变，但依赖收集、版本标记和安全修复只维护一次。

### 3. 数据策略

- **3A（推荐）**：首次 Docker 验收使用全新命名卷和独立测试数据；验收通过后再设计一次性导入现有数据。
- **3B**：首次启动就直接挂载现有 MySQL、ES、RabbitMQ、Etcd 和 `/im/data/` 数据目录。

推荐 3A。不同 RabbitMQ 版本、数据库属主和 Elasticsearch 数据目录格式都可能让 3B 造成不可逆损坏。

### 4. 端口与凭据边界

- **4A（推荐）**：只向 `127.0.0.1` 发布网关 `9000/9001`；中间件与 RPC 只进内部网络；敏感值来自被 Git 忽略且无默认密码的本地环境文件。
- **4B**：像课程 Compose 一样把中间件和七服务端口全部发布到宿主机，使用示例默认凭据。

推荐 4A。Qt 仍通过 SSH 隧道访问，不需要扩大公网或宿主机暴露面。

推荐组合：`1A + 2A + 3A + 4A`。

## 7. 计划中的文件边界

确认语义后，实施阶段预计只修改以下范围：

```text
deploy/
  compose.yaml
  Dockerfile.runtime
  config/                 # 无敏感信息的模板或生成规则
  healthcheck/            # 组件健康检查
  README.md               # 部署专用说明
scripts/linux/
  build_im_runtime_image.sh
  verify_im_compose.sh
  ...                     # 必要的受限启动/停止辅助脚本
scripts/sql/
  ...                     # 只在审计证明缺失时补统一初始化入口
docs/docker-deployment-learning.md
docs/environment.md
README.md
TASKS.md
```

不会修改 Qt 业务代码、公共 Protobuf 字段或七个服务的业务语义。若容器监听地址暴露出当前入口无法配置的问题，必须单独记录最小 C++ 改动及测试，不能借部署阶段重构业务。

## 8. 自动与人工验收矩阵

### 8.1 静态门槛

- Compose 配置展开成功，且展开结果中没有空的必填敏感变量；
- Shell 脚本通过 `bash -n`，若服务器具备 ShellCheck 则无新增错误；
- 镜像中不存在 `.env`、本地配置、源码私钥或课程示例凭据；
- 七个二进制都存在，`ldd` 不含 `not found`；
- 只有网关端口被发布，除非某个调试 profile 被显式启用。

### 8.2 成功路径

- 五个基础组件全部 healthy；
- 七个业务容器全部运行，并在 Etcd 出现六个业务 RPC 服务；
- 网关 `9000/9001` 可由宿主机回环访问；
- 注册/登录、好友申请与处理、建群、文字实时推送、历史/关键词/时间查询通过；
- 图片、文件、语音发送、播放和模拟识别通过；
- 容器重启后 MySQL、ES、RabbitMQ、Redis 与文件数据按约定恢复。

### 8.3 失败路径

- 缺少必填密码时 Compose 或包装脚本在启动前失败；
- MySQL/ES/RabbitMQ 未健康时依赖服务不进入伪就绪；
- 任一业务服务异常退出时，状态命令能定位服务和最近日志；
- 网关无法发现业务节点时，Qt 显示可恢复失败，不产生错误成功状态；
- 端口被宿主机现有 systemd/进程占用时，切换脚本停止并保留现场。

### 8.4 边界条件

- 重复执行启动命令不重复初始化或破坏数据；
- 受限内存下分阶段启动不触发持续 OOM/重启循环；
- 文件路径包含已有无扩展名 ID 时仍可下载；
- 语音服务启用和停用均有明确 profile/状态；
- 停止完整栈后，不遗留公开监听端口或包含凭据的临时文件；
- 回滚到宿主机进程栈时，原数据和 SSH 隧道访问方式仍可恢复。

## 9. 明确排除

本轮不实现：

- Kubernetes、Swarm 或多节点高可用；
- TLS 终止、反向代理、域名和公网直接暴露；
- 真实短信密钥、真实 ASR 密钥或课程示例密钥；
- 自动迁移现有生产数据；
- CI 镜像仓库、自动发布、灰度或滚动升级；
- 网关 2B、好友 1A + 2A、Session TTL、可靠通知和 Transactional Outbox；
- 与部署无关的 Qt 界面调整。

这些内容可以在完整 Compose 闭环后作为独立增强，不应扩大本阶段的验收面。

## 10. 建议阅读顺序

1. `docs/teacher/cpp-chatsystem/code/server/docker-compose.yml`：只读老师固定提交中的十二容器组成、依赖与端口；再看本文第 2 节理解为什么不能直接复制。
2. `scripts/linux/im_stack.sh`：重点看服务表、`write_service_flag_file()`、`start_stack()` 和 `status_stack()`；这些是当前已验证的配置与启动语义，下一步会映射为 Compose。
3. 七个 `services/*/src/main.cpp`：重点看 gflags、监听地址和 Etcd 注册地址；理解容器 DNS 为什么必须替换 `127.0.0.1`。
4. `scripts/sql/*.sql` 与 `common/es/`：核对权威数据结构和索引创建责任；之后才能设计全新命名卷的初始化。
5. `docs/linux-im-stack.md`：理解现有宿主机进程栈的操作与回滚路径；Docker-1 不能破坏这条已验收路径。
6. 本文第 6～8 节：确认四组语义、文件边界和验收矩阵，再创建部署功能分支。
