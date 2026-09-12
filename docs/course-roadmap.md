# 课程主线与项目执行路线

## 1. 文档用途

本文用于回答三个固定问题：

1. 老师最终项目由哪些服务组成；
2. 当前仓库已经走到哪里；
3. 下一次只允许完成哪一个可验收任务。

课程仓库、老师 PDF 和板书是功能、接口与技术选型的首要依据。本项目会重新实现并补充测试、配置和安全边界，不直接复制老师的完整最终代码，也不复制其中的密码、Token 或外部平台密钥。

- 课程仓库：<https://gitee.com/bitedu-tech/cpp-chatsystem>
- 本次核对基线：`master` 分支提交 `0238559`（“全部代码完成”）
- 课程最终服务端目录：`code/server/`

## 2. 一句话架构

Qt 客户端通过 HTTP 向网关发起请求，通过 WebSocket 接收通知；网关通过 brpc 调用 6 个业务子服务；业务服务借助 Etcd 进行注册与发现，并按职责访问 MySQL、Redis、Elasticsearch、RabbitMQ 和文件存储。

详细服务关系与消息链路见 [architecture.md](architecture.md)。

## 3. 老师项目的 7 个服务

| 服务 | 对外职责 | 主要协作对象与数据组件 |
|---|---|---|
| 网关服务 | HTTP 请求入口、会话鉴权、WebSocket 通知 | Redis、Etcd、全部业务子服务 |
| 用户管理服务 | 注册、登录、验证码、个人资料 | MySQL/ODB、Elasticsearch、Redis、文件服务、短信 DMS |
| 好友管理服务 | 用户搜索、好友申请、好友关系、聊天会话 | MySQL/ODB、Elasticsearch、用户服务、消息服务 |
| 消息转发服务 | 组织完整消息、查询会话成员、计算推送目标 | MySQL/ODB、用户服务、RabbitMQ |
| 消息存储服务 | 异步持久化、最近消息、历史消息、关键字搜索 | RabbitMQ、MySQL/ODB、Elasticsearch、文件服务、用户服务 |
| 文件存储服务 | 图片、语音、普通文件和头像的上传下载 | 本地文件存储、Etcd |
| 语音识别服务 | 将语音数据转换为文字 | 外部 ASR 平台、Etcd |

## 4. 组件在架构中的位置

| 组件 | 解决的问题 | 何时正式接入 |
|---|---|---|
| gflags | 解析服务端口、依赖地址和运行参数 | 所有服务 |
| spdlog | 输出统一的服务日志和请求链路信息 | 所有服务 |
| Protobuf | 定义客户端正文、内部 RPC 和通知数据 | 公共协议阶段 |
| brpc | 网关与业务服务、业务服务之间的同步调用 | 所有业务服务 |
| Etcd | 服务实例注册、发现和上下线通知 | 第一个正式服务开始前 |
| MySQL + ODB | 保存用户、好友、会话和消息元数据 | 用户服务正式持久化开始时 |
| Redis | 保存登录会话、在线状态和验证码 | 用户登录与网关鉴权阶段 |
| Elasticsearch | 搜索用户和文字消息 | 用户搜索与消息搜索阶段 |
| cpp-httplib | 网关接收客户端 HTTP POST 请求 | 网关阶段 |
| websocketpp | 网关向在线客户端主动推送二进制 Protobuf 通知 | 网关阶段 |
| RabbitMQ + AMQP-CPP | 将实时转发与消息持久化解耦 | 消息转发、消息存储阶段 |
| 第三方短信 DMS/语音 ASR SDK | 手机验证码和语音转文字 | 核心聊天闭环稳定后 |

“已学习组件接口”不等于“组件已经正式接入项目”。正式接入必须同时具备配置、封装、成功/失败/边界测试和 Linux 验证。

## 5. 老师的参考实现顺序

根据老师服务端板书编号和最终仓库，参考顺序为：

1. 需求分析、功能列表和微服务拆分；
2. 分别学习并封装 spdlog、Etcd、brpc、Elasticsearch、cpp-httplib、websocketpp、ODB、RabbitMQ、短信和语音组件；
3. 定义公共数据结构、各子服务 RPC 和网关 HTTP 路径；
4. 实现语音识别服务；
5. 实现文件存储服务；
6. 实现用户管理服务；
7. 实现消息转发服务；
8. 实现消息存储服务；
9. 实现好友管理服务；
10. 实现网关服务；
11. 使用 Docker Compose 联调部署；
12. 完成 Qt 客户端接入和整体演示。

老师先实现语音和文件服务，是因为这两个服务依赖较少，适合验证统一的“参数解析 → 依赖构造 → brpc Server → Etcd 注册”搭建方式。

## 6. 当前仓库的真实位置

当前已完成基础设施、三个独立数据层和用户服务全部 11 个 RPC：

- CMake、GTest、spdlog、gflags 基础封装；
- Protobuf 生成和序列化测试；
- brpc 1.16.0 与 Protobuf 3.12.4 的官方 Echo 验证；
- 项目内 brpc 成功、失败和超时测试；
- 用户名/手机号注册与登录、资料查询修改、头像和手机号换绑，以及对应 ODB/MySQL、Redis、Elasticsearch、文件服务适配与真实集成测试；
- 1B + 2B 消息转发、会话成员查询、完整消息组织与 RabbitMQ 真实投递。
- 1B + 2B 消息存储、RabbitMQ 消费、MySQL/ES/文件持久化及三条查询 RPC。
- 1B + 2B 好友管理、用户搜索、申请/关系/会话持久化及用户/最近消息组合 RPC。
- 1A + 2A 网关、28 条 HTTP 路由、Redis Session 鉴权、六服务转发、单连接所有权与五类 WebSocket 通知。

`InMemoryUserRepository` 现在只作为快速 RPC 测试替身；正式用户服务已经组装 `DatabaseFactory -> UserTable -> OdbUserRepository`，并接入 Elasticsearch 尽力同步、Redis B1 登录与验证码原子状态层、资料元数据、头像文件适配器和可替换模拟短信。消息转发服务已接入 ODB 会话成员、用户资料 brpc 读取与 RabbitMQ/AMQP-CPP 发布；消息存储服务已接入 RabbitMQ 消费、ODB/MySQL、Elasticsearch 与用户/文件 brpc 读取；好友服务已接入 ODB/MySQL、Elasticsearch 与用户/最近消息 brpc 读取；网关已接入 cpp-httplib、websocketpp、Redis、Etcd 与六个业务服务。Qt-0 至 Qt-4 已形成可运行客户端、HTTP/Protobuf 用户认证和 WebSocket 首帧鉴权闭环；真实短信 SDK 与其余 Qt 业务页面仍未接入。

> 七个服务器服务已形成课程最小业务闭环；网关在 Ubuntu 22.04 通过 CTest 240/240，Qt-3/Qt-4 已通过云端真实网关联调，下一步完成 Qt-5 个人资料只读并关闭首条最小纵向链路。

## 7. 从当前状态继续执行的顺序

为保留已经验证的工作，同时回到课程主线，后续严格按下列顺序推进。

### A. 关闭当前原型

1. 在 Ubuntu 22.04 对提交 `aad1ccc`（业务代码基线 `cdf7053`）执行干净构建；
2. 运行全部 CTest；
3. 将准确命令和结果记录到 `TASKS.md`；
4. 在验证完成前不修改公共协议或引入新组件。

完成结果：CTest 30/30 通过，0 失败，总耗时 0.53 秒，验证脚本退出码为 0。本门槛已于 2026-08-04 关闭。

### B. 对齐公共协议

1. 新增课程 `base.proto`，只定义 `UserInfo`、`ChatSessionInfo`、`MessageType`、`MessageContent`、`MessageInfo` 和文件数据结构；
2. 为公共结构补充序列化成功、截断数据失败和可选字段边界测试；
3. 再扩充 `user.proto`，不在同一任务中实现全部用户业务；
4. 依次整理 file、speech、transmite、message、friend、notify、gateway 协议。

第一项 `base.proto` 已合并到 `master@bc1afe6`。用户、文件、语音、消息转发、消息存储、好友和通知协议已分别完成 Linux 验收与合并；通知协议代码 `4b3f884` 通过 Linux CTest 80/80 后随验收记录 fast-forward 合并到 `master@d897e2e`。网关整理随 `master@3c0ab70` 收尾，Qt 公共协议生成入口随 `master@678a1ad` 收尾，UUID/ID 生成模块随 `master@a7e325f` 收尾（CTest 83/83），Etcd 注册发现模块随 `master@a248049` 收尾（CTest 86/86），brpc Channel 管理模块随 `master@5994da4` 收尾（CTest 89/89），统一服务骨架随 `master@667ed71` 收尾（CTest 93/93），可替换语音识别模拟服务随 `master@114e32b` 收尾（CTest 98/98），文件存储服务随 `master@4ebeac3` 收尾（CTest 103/103），ODB/MySQL 用户数据层随 `master@42d4139` 收尾（CTest 107/107），Elasticsearch 客户端与用户索引随 `master@8bef145` 收尾（CTest 111/111），Redis 临时状态数据层通过 CTest 115/115 收尾，ODB/MySQL 真实注册通过 CTest 124/124 收尾，注册后 Elasticsearch 尽力同步通过 CTest 126/126 收尾，B1 + A 用户登录通过 CTest 133/133 收尾，1A + 2A 用户资料元数据通过 CTest 140/140 收尾，1A + 2A 用户头像通过 CTest 148/148 收尾，1A + 2A 手机号链路通过 CTest 164/164 收尾，1B + 2B 消息转发服务通过 CTest 173/173 收尾，1B + 2B 消息存储服务通过 CTest 192/192 收尾，1B + 2B 好友管理服务通过 CTest 216/216 收尾，1A + 2A 网关服务通过 CTest 240/240 收尾。阶段 2 公共模块、阶段 3 低依赖服务和七个服务器服务均已闭环。

### C. 按使用点建立公共模块

1. 第一个正式服务前：ID/UUID、Etcd 注册发现、brpc Channel 管理和统一服务骨架；
2. 用户服务前：ODB 编译链路、MySQL 连接池、用户实体、Elasticsearch 用户索引、Redis 会话与状态；
3. 消息转发与存储：RabbitMQ/AMQP-CPP 发布、消费和 ACK 边界已通过 Linux 验收；
4. 网关：cpp-httplib HTTP 路由和 websocketpp 连接管理基础封装已通过 CTest 240/240。

每个模块先做独立成功、失败和边界测试，再交给紧随其后的业务服务使用。这里的顺序不是要求先一次性搭完全部依赖。

### D. 正式实现服务

1. 可替换的语音识别模拟服务；
2. 文件存储服务；
3. 用户服务：真实注册 → 登录/会话 → 资料 → 头像 → 手机号；
4. 消息转发服务：组织消息、查询成员、发布 RabbitMQ（1B + 2B 已通过 CTest 173/173）；
5. 消息存储服务：消费 RabbitMQ、写 MySQL/ES/文件服务、历史查询（1B + 2B 已通过 CTest 192/192）；
6. 好友服务：好友关系、申请处理、会话管理（1B + 2B 已通过 CTest 216/216）；
7. 网关服务：HTTP 路由、Redis 鉴权、RPC 转发、WebSocket 通知（1A + 2A 已通过 CTest 240/240）；
8. Qt 客户端按已打通的网关业务逐项接入。

### E. 部署与简历增强

1. Docker Compose 一键联调；
2. 统一健康检查、配置与日志；
3. 密码摘要、幂等消费、Publisher Confirm、失败重试等增强单独记录；
4. 压测数据、故障演示和架构说明整理为简历材料。

## 8. 当前唯一任务

阶段 2 公共模块、阶段 3 低依赖服务、三项独立数据层、六个业务子服务和网关已全部闭环，最近 Linux 稳定基线为 241/241；Qt-0 至 Qt-10 已完成 Windows 自动验证和真实云端验收。当前唯一允许推进的任务是：

> 阶段 8 Qt 客户端：进入 Qt-11 文字消息实时闭环前的只读审计，先核对老师实现、当前网关/转发/存储/RabbitMQ 链路与 Qt-10 会话状态，再由用户确认交互和一致性选择。

完整十五阶段路线见 [qt-client-roadmap.md](qt-client-roadmap.md)。当前不提前编码 Qt-11，不并行实现图片、文件、语音、Docker 或后期可靠性增强；真实短信 SDK、头像删除/垃圾回收、Session/Status TTL + 网关心跳续约、好友 1A + 2A、可靠消费与 Transactional Outbox 都保留为后续任务。
