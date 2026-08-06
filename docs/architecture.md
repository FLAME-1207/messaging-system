# 系统架构基线

本文按老师课程仓库 `code/server/` 的最终实现整理，核对基线为 `master` 提交 `0238559`。课程主线、当前项目位置和分阶段执行顺序见 [course-roadmap.md](course-roadmap.md)。

## 服务关系

老师项目最终包含 1 个网关和 6 个业务子服务。HTTP 与 WebSocket 只出现在客户端和网关之间；网关与业务服务、业务服务之间使用 brpc；6 个业务子服务注册到 Etcd，网关和其他 RPC 调用方通过 Etcd 发现它们。

```mermaid
flowchart LR
    Client["Qt 桌面客户端"]
    Gateway["网关服务<br/>HTTP + WebSocket"]
    User["用户管理服务"]
    Friend["好友管理服务"]
    File["文件存储服务"]
    Storage["消息存储服务"]
    Transmit["消息转发服务"]
    Speech["语音识别服务"]

    Redis[("Redis")]
    MySQL[("MySQL")]
    ES[("Elasticsearch")]
    MQ[("RabbitMQ")]
    Etcd[("Etcd")]
    Files[("本地文件存储")]
    ASR["外部 ASR 平台"]
    DMS["外部短信 DMS 平台"]

    Client -->|"HTTP POST + Protobuf"| Gateway
    Gateway -->|"WebSocket + Protobuf 通知"| Client

    Gateway -->|"brpc"| User
    Gateway -->|"brpc"| Friend
    Gateway -->|"brpc"| File
    Gateway -->|"brpc"| Storage
    Gateway -->|"brpc"| Transmit
    Gateway -->|"brpc"| Speech
    Gateway -->|"会话鉴权"| Redis

    User -->|"用户数据"| MySQL
    User -->|"用户搜索索引"| ES
    User -->|"验证码/登录状态"| Redis
    User -->|"头像"| File
    User -->|"短信验证码"| DMS

    Friend -->|"好友/会话关系"| MySQL
    Friend -->|"用户搜索"| ES
    Friend -->|"用户信息"| User
    Friend -->|"最近消息"| Storage

    Transmit -->|"会话成员"| MySQL
    Transmit -->|"发送者信息"| User
    Transmit -->|"发布待持久化消息"| MQ

    MQ -->|"消费消息"| Storage
    Storage -->|"消息元数据"| MySQL
    Storage -->|"文字消息索引"| ES
    Storage -->|"图片/语音/文件"| File
    Storage -->|"补全用户信息"| User

    File --> Files
    Speech --> ASR

    Gateway -.->|"仅服务发现"| Etcd
    User -.->|"注册/发现"| Etcd
    Friend -.->|"注册/发现"| Etcd
    File -.->|"注册/发现"| Etcd
    Storage -.->|"注册/发现"| Etcd
    Transmit -.->|"注册/发现"| Etcd
    Speech -.->|"注册/发现"| Etcd
```

图中的箭头表示主要依赖，不代表所有类级调用。RabbitMQ 只连接消息转发与消息存储链路，不直接把消息交给文件服务。

## 七个服务的边界

| 服务 | 老师默认端口 | 负责 | 不负责 |
|---|---:|---|---|
| 网关 | HTTP 9000 / WS 9001 | HTTP 路由、Redis 会话鉴权、RPC 转发、WebSocket 连接与通知 | 业务数据持久化、向 Etcd 注册自身 |
| 用户管理 | 10003 | 注册、登录、验证码、用户资料、头像关联 | 好友关系和聊天消息 |
| 好友管理 | 10006 | 用户搜索、好友申请、好友关系、聊天会话 | 登录鉴权和消息持久化 |
| 消息转发 | 10004 | 组织完整消息、查询会话成员、计算接收目标、发布 RabbitMQ | 长期保存和历史搜索 |
| 消息存储 | 10005 | 消费 RabbitMQ、持久化、最近/历史/关键字查询 | 维护在线 WebSocket 连接 |
| 文件存储 | 10002 | 头像、图片、语音和普通文件的上传下载 | 解释聊天业务 |
| 语音识别 | 10001 | 把语音数据提交给 ASR 并返回文字 | 保存语音文件和聊天消息 |

## 三条核心链路

### 注册与登录

1. Qt 客户端把 Protobuf 请求通过 HTTP POST 发给网关；
2. 网关调用用户服务的 brpc 接口；
3. 正式注册由用户服务在 MySQL/ODB 中查重并写入用户，再同步 Elasticsearch 用户索引；
4. 登录成功后由用户服务生成会话信息并写入 Redis；
5. 后续请求由网关使用 `session_id` 在 Redis 中鉴权。

当前仓库的 `InMemoryUserRepository` 只替代了第 3 步中的持久化部分，用于验证 RPC 分层，不代表正式注册已经完成。

### 发送与实时推送

1. 客户端向网关提交消息，网关先做会话鉴权；
2. 网关调用消息转发服务；
3. 转发服务查询会话成员和发送者信息，生成完整 `MessageInfo`；
4. 转发服务把消息发布到 RabbitMQ，并把完整消息及推送目标返回给网关；
5. 网关通过 WebSocket 向在线目标推送通知；
6. 消息存储服务异步消费 RabbitMQ：通用元数据写 MySQL，文字内容进入 Elasticsearch，二进制内容交给文件服务。

因此 RabbitMQ 解决的是“实时转发不被持久化耗时阻塞”，WebSocket 解决的是“服务器主动通知在线客户端”，两者职责不同。

### 历史消息查询

1. 客户端经网关调用消息存储服务；
2. 最近/历史消息主要从 MySQL 查询，文字关键字从 Elasticsearch 检索；
3. 图片、语音或文件内容按需从文件服务读取；
4. 用户信息由用户服务补全后返回客户端。

## 协议边界

- `proto/` 中先整理课程公共数据结构，再分别定义各业务服务 RPC 和网关协议。
- 客户端只依赖公开的请求、响应和通知消息，不依赖 brpc 控制器、ODB 实体或服务实现类。
- 网关负责 HTTP/WebSocket 与内部 RPC 的协议转换，不能让 Qt 客户端直接调用内部服务。
- 自动生成的 Protobuf、ODB 和第三方代码不手工修改。
- 每次修改公共协议后，都要执行干净配置、完整编译和成功/失败/边界测试。

## 当前项目位置

项目已经验证 CMake、GTest、spdlog、gflags、Protobuf 和 brpc 基础链路，并完成用户注册 RPC 原型；尚未正式接入 Etcd、MySQL/ODB、Redis、Elasticsearch、RabbitMQ、HTTP 网关或 WebSocket。

用户协议已合并到 `master@cec1d62`，文件服务 RPC 协议已合并到 `master@0d7b8a5`，语音识别 RPC 协议已合并到 `master@f99112a`。消息转发 RPC 协议代码 `9cdff2e` 在 Ubuntu 22.04 通过 CTest 66/66 并已合并；消息存储 RPC 代码 `1487057` 在 Ubuntu 22.04 通过 CTest 73/73、0 失败、总耗时 0.70 秒、脚本退出码 0，并随 `888629e` fast-forward 合并；当前进入 `friend` 好友管理协议学习阶段。尚未搭建文件/语音/消息转发/消息存储/好友服务、Etcd 或新的业务服务，也未接入 RabbitMQ 和真实语音 SDK。
