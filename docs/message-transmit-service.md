# 消息转发服务课程调用链核对

> 权威基线：老师课程仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。本说明只总结调用顺序、当前差距和待确认设计，不复制课程完整实现，不记录课程配置中的账号或密码。

## 1. 本阶段解决什么

消息转发服务位于“网关收到新消息”和“消息存储服务异步持久化”之间：

```text
Qt
  -> HTTP NewMessageReq
网关
  -> Session 映射可信 user_id
  -> brpc GetTransmitTarget
消息转发服务
  -> 用户服务补全发送者资料
  -> MySQL 查询会话成员
  -> 生成 message_id 与服务端时间戳
  -> RabbitMQ 发布完整 MessageInfo
  -> 返回 MessageInfo + target_id_list
网关
  -> WebSocket 通知在线目标
  -> HTTP NewMessageRsp 返回发送者
消息存储服务
  -> 稍后消费 RabbitMQ 并持久化
```

本阶段先核对并设计 `MsgTransmitService.GetTransmitTarget`。暂不实现网关 HTTP/WebSocket、RabbitMQ 消费、消息历史查询或 Qt 页面。

## 2. 课程固定提交的真实顺序

### 2.1 网关 `GatewayServer::NewMessage`

1. 把 HTTP body 反序列化为 `NewMessageReq`；
2. 用客户端提交的 `session_id` 查询 Redis Session；
3. 用查询结果覆盖请求中的 `user_id`，不信任客户端自报身份；
4. 通过 Etcd/Channel 选择消息转发服务并调用 `GetTransmitTarget`；
5. RPC 成功且业务 `success == true` 时遍历 `target_id_list`；
6. 跳过发送者本人和当前没有 WebSocket 连接的用户，向其余在线成员发送 `CHAT_MESSAGE_NOTIFY`；
7. 把内部响应的 `success/errmsg` 转成 `NewMessageRsp` 返回 Qt。

离线成员不影响本次 HTTP 成功；即时通知和异步持久化是两条不同结果。

### 2.2 转发服务 `TransmiteServiceImpl::GetTransmitTarget`

课程实现依次执行：

1. 直接读取 `request_id`、`user_id`、`chat_session_id` 和 `message`；
2. 调用户服务 `GetUserInfo(user_id)` 补全发送者资料；
3. 用课程 `uuid()` 生成消息 ID，用 `time(nullptr)` 生成 Unix 秒级时间戳；
4. 组装完整 `MessageInfo`；
5. 直接查询 `ChatSessionMemeberTable::members(chat_session_id)`；
6. 调 `MQClient::publish(exchange, serialized_message, routing_key)`；
7. 本地 `publish` 返回 true 后，把完整消息和所有成员 ID 返回网关。

目标列表包含发送者，由网关负责跳过；课程数据库只给 `session_id` 建普通索引，没有 `(session_id, user_id)` 唯一约束。

### 2.3 RabbitMQ 边界

课程 `MQClient` 使用 AMQP-CPP + libev：

- 启动时异步声明 direct exchange、queue 和 binding；
- `publish()` 只检查 `_channel->publish(...)` 的同步布尔返回；
- 没有 Publisher Confirm、确认超时、mandatory return 或明确的持久消息属性；
- 消息存储服务通过 `consume()` 收到消息，课程封装在业务回调返回后无条件 ACK。

所以课程发送成功最多表示“转发服务本地接受了发布调用”，不能证明 Broker 已确认，更不能证明消息存储服务已经持久化。

## 3. 课程实现中需要正视的边界

### 3.1 身份与会话成员授权

网关能够证明 `user_id` 来自有效 Session，但转发服务没有验证该用户是否属于 `chat_session_id`。只要知道另一个会话 ID，已登录用户就可能尝试向该会话发布消息。

成员查询还把“会话不存在”“会话确实没有成员”和“MySQL 查询异常”都折叠为空列表。转发服务仍会发布消息并返回成功，只是网关没有通知目标。

### 3.2 请求正文没有业务校验

课程实现没有拒绝以下合法 wire、非法业务组合：

- 缺失或空的可信 `user_id`、`request_id`、`chat_session_id`；
- 没有设置 `message`；
- `message_type` 与 oneof 分支不一致；
- 不合理的文件声明大小、空文本或缺失二进制正文；
- 客户端预填的 `file_id`。

Protobuf 能解析不等于消息可以发送，正式服务需要独立校验。

### 3.3 用户资料和头像成为同步依赖

课程先调用用户服务，再查询成员和发布 MQ。当前项目的 `GetUserInfo` 会严格补全头像，因此用户服务、文件服务或头像下载失败都会使消息发送失败。这样能避免推送残缺发送者资料，但扩大了发送链的同步故障面。

### 3.4 消息 ID 与时间

课程和当前项目的 `Uuid()` 只明确保证进程内唯一；多转发实例存在概率碰撞。消息 ID 后续同时承担 RabbitMQ 重试去重、MySQL 主键和 Elasticsearch 文档标识，不能只依赖进程内保证。

服务端时间应保持 Unix 秒并允许测试注入固定时钟；不能信任客户端时间。

### 3.5 发布结果不确定

即使采用 Publisher Confirm，也存在“Broker 已接收，但确认响应在网络中丢失”的不确定结果。此时不能换一个新消息 ID 自动重发，否则可能产生两条逻辑消息；应保留同一消息 ID，并由后续幂等消费/查询处理重复。

## 4. 当前项目已经具备什么

| 能力 | 当前状态 | 对转发服务的作用 |
|---|---|---|
| `transmite.proto` 与 `base.proto` | 已通过 Linux 契约测试 | 请求、完整消息和目标列表结构已稳定 |
| 用户服务 `GetUserInfo` | 已通过 Linux 164/164 | 按可信用户 ID 补全资料和头像 |
| Etcd 与 `ServiceManager` | 已验收 | 发现并选择用户服务节点 |
| `im::id::Uuid()` | 已验收但仅进程内唯一 | 可作课程参考，不能直接声称跨实例全局唯一 |
| ODB/MySQL 工厂 | 已验收 | 稳定基线无会话成员表；功能分支已新增实体、分型查询与建表脚本 |
| 统一服务骨架 | 已验收 | 可复用 brpc 启停、注册发现和配置模式 |
| RabbitMQ/AMQP-CPP | 已接入 CMake 与 2B 发布器；服务器为 RabbitMQ 4.3.4、AMQP-CPP 4.3.27 | 服务启动、ping 与真实投递均已通过 Linux 验收 |
| 网关与 Qt | 只有协议/路线说明 | 本阶段不实现 |

核对时的稳定 `master@048cdc7` 还没有 `services/transmit/`、会话成员仓储、RabbitMQ 客户端抽象、AMQP-CPP CMake 开关或消息转发业务测试；这些正在 `feature/message-transmit` 按已确认语义实现。

## 5. 推荐的最小实现边界

用户已确认 `1B + 2B`，实现位于独立 `feature/message-transmit` 分支。业务依赖拆为可替换接口，避免 RPC 单元测试依赖真实外部进程：

- `MessagePublisher`：按已选 2B 发布序列化后的 `MessageInfo`，只区分本地 accepted / rejected；
- `ChatSessionMemberRepository`：按已选 1B 返回成员列表并区分 storage error，不承担发送者成员授权；
- `UserProfileReader`：通过 brpc 用户服务获取发送者资料；
- `MessageIdGenerator` 与 `Clock`：生产实现生成跨实例低碰撞 ID 和 Unix 秒，测试可固定；
- `MsgTransmitServiceImpl`：校验请求与网关注入的用户 ID，组织消息、发布并返回目标列表；不额外校验发送者成员关系；
- `services/transmit/main.cpp`：只负责装配配置、RabbitMQ、MySQL、用户服务发现和 brpc Server。
- `scripts/sql/create_chat_session_member.sql`：为已有数据库创建与 ODB 映射对应的课程会话成员表。

第一轮不实现 RabbitMQ consumer、消息存储、网关和 Qt；`target_id_list` 保持课程兼容，返回去重后的全部成员并包含发送者（若数据库中存在），由未来网关跳过发送者。

## 6. 已选择的失败语义

| 场景 | 是否发布 | RPC 结果 |
|---|---:|---|
| 缺失字段、正文类型与 oneof 不一致 | 否 | 参数错误 |
| 用户服务无节点、RPC/业务失败或资料缺项 | 否 | 用户资料暂不可用 |
| 会话不存在或无成员 | 是 | 按 1B 作为空目标列表发布成功 |
| 发送者不是成员 | 是 | 按 1B 发布成功；明确保留越权风险 |
| MySQL 查询失败 | 否 | 会话服务暂不可用 |
| AMQP-CPP 本地 `publish()` 返回 false | 否 | 消息队列发布失败 |
| 本地 `publish()` 返回 true 后 Broker/路由故障 | 客户端已本地接受 | 按 2B 仍返回成功；不承诺 Broker 确认、路由、消费或持久化 |
| 目标用户离线 | 已接受 | 不属于转发 RPC 失败；未来网关跳过即时通知 |

## 7. 两项选择说明（已确认）

### 问题 1：转发服务是否再次校验会话成员关系？

- **1A（推荐）：必须校验。** 网关只证明“这个 Session 属于谁”，转发服务再证明“此人属于这个会话”。MySQL 故障与会话不存在分型，数据库用 `(chat_session_id, user_id)` 唯一约束防止重复成员。
- **1B：保持课程最小行为。** 只信任网关注入的用户 ID，不验证会话成员。实现更少，但知道会话 ID 的已登录用户可能越权发送，不适合作为简历项目的默认安全边界。

### 问题 2：什么时刻对发送者返回成功？

- **2A（推荐）：Broker Publisher Confirm 成功后返回。** exchange/queue 明确 durable，消息标记 persistent，并设置有限确认超时。成功表示 Broker 已确认接收，但仍不表示消费者持久化完成。
- **2B：保持课程本地 `publish()` 返回值。** 延迟更低、实现简单，但 Broker 拒绝、连接随后失败或路由错误仍可能被误报成功。

两种选择都不解决消费者最终持久化失败；该问题属于下一阶段消息存储服务与后续幂等/Outbox 增强。

## 8. 已冻结的高价值测试

用户已确认 `1B + 2B`。本阶段在 164 项稳定基线上新增 9 项，正式目标为 CTest **173/173**：1 项真实 RabbitMQ 投递测试、6 项消息转发 RPC 测试、2 项真实 MySQL 会话成员测试；2026-08-14 已在 Ubuntu 22.04 全部通过。

1. RabbitMQ：真实 Broker 下本地 publish 接受且消息可从测试队列取得；不把该结果写成 Publisher Confirm；
2. RPC 成功：固定 ID/时钟，发送者资料、成员去重、完整 `MessageInfo` 和发布内容一致；
3. 1B 边界：发送者不在成员列表时仍按课程语义发布成功；空成员列表也允许发布；
4. 请求边界：缺失可信用户、会话 ID、正文或类型/oneof 不一致时不得发布；
5. 依赖失败：用户资料读取、成员查询或本地 publish 失败均返回失败；
6. 真实 MySQL：按会话读取成员并保留 1B 所需的普通成员数据语义，以及查询故障分型；
7. 回归：Ubuntu 22.04 完整测试不得 Skip RabbitMQ、MySQL、用户服务 RPC 或 Etcd 集成。

Linux 正式验收使用以下环境核对：

```bash
sudo -v
sudo rabbitmqctl version
systemctl is-active rabbitmq-server
pkg-config --modversion amqpcpp
```

## 9. 已确认语义

- **1B（已选择）**：只信任网关注入的用户 ID，不在转发服务校验其是否属于会话。网关 Session 鉴权仍是必要前置，但它只证明身份，不证明会话权限。该选择保留已登录用户凭已知会话 ID 越权发送的风险，后续可作为独立安全增强升级到 1A。
- **2B（已选择）**：AMQP-CPP 本地 `publish()` 返回 true 即认为本次转发成功，不等待 Broker Confirm。因此成功只表示客户端库本地接受发布调用，不表示 Broker 确认、消息已路由、消费者收到或持久化完成。

共同实现边界为：保留协议不变；由网关注入可信 `user_id`；服务端生成 ID 与 Unix 秒时间；校验正文结构；用户资料和成员查询失败不得发布；目标列表去重；本地 publish 失败则 RPC 失败。RabbitMQ consumer、Publisher Confirm、成员授权、Outbox 和消费幂等不进入本次实现。

## 10. 当前实现状态

`feature/message-transmit` 已完成 ODB 会话成员、用户资料 brpc 读取、可替换发布器、AMQP-CPP/libev 生产适配器、转发 RPC 和正式服务装配。RabbitMQ URI 默认不写入配置文件，可通过未入库的 `IM_RABBITMQ_URI` 提供。服务器使用 RabbitMQ 4.3.4 与 AMQP-CPP 4.3.27；课程 3.9.13 与当前服务器版本的差异已登记并通过 CTest 173/173 兼容性验证。

首次 Linux 运行达到 172/173，唯一失败是 RabbitMQ 4.3.4 默认拒绝课程式“非持久、非独占”命名队列，错误为 `transient_nonexcl_queues is deprecated`。固定共享队列不能使用绑定单连接的 exclusive 语义，因此生产发布器和真实消费者测试均改为声明 durable queue；不通过 Broker 配置重新放开已弃用功能。该变更只调整队列生命周期属性，不改变已确认的 2B 本地发布成功语义。

2026-08-14 在 Ubuntu 22.04 完成正式验收：CTest **173/173**、0 失败、总耗时 **38.26 秒**、退出码 **0**；`brpc` 75 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 6 项、`rabbitmq` 1 项、`redis` 9 项，真实 MySQL 会话成员和真实 RabbitMQ 投递均未 Skip。

## 11. 固定提交来源

- [老师消息转发实现](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/transmite/source/transmite_server.hpp)
- [老师消息转发入口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/transmite/source/transmite_server.cc)
- [老师网关 `NewMessage`](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.hpp)
- [老师 RabbitMQ 封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/rabbitmq.hpp)
- [老师会话成员 MySQL 封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_chat_session_member.hpp)
- [老师消息存储消费入口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/message/source/message_server.hpp)
- [老师消息转发协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/proto/transmite.proto)
- [老师公共消息结构](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/proto/base.proto)
- [RabbitMQ 官方队列持久性与 4.3 弃用说明](https://www.rabbitmq.com/docs/queues)
- [当前已验收的消息转发协议说明](transmite-protocol.md)
- [当前已验收的消息存储协议说明](message-protocol.md)
