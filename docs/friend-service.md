# 好友管理服务课程调用链核对

> 权威基线：老师课程仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。用户已确认本阶段采用课程最小的 `1B + 2B`；完整 `1A + 2A` 改进方案转入根目录 `improve.md`。本说明不复制课程完整实现，也不记录课程配置中的账号或密码。

## 1. 本阶段解决什么

好友管理服务把好友关系、好友申请和聊天会话组织在一起，并通过内部 brpc 调用补齐用户资料与最近消息：

```text
Qt -> 网关
  -> Redis Session 解析可信 user_id
  -> 好友服务 9 个 RPC
       -> MySQL：好友关系、好友申请、会话、会话成员
       -> Elasticsearch：搜索候选用户
       -> 用户服务：批量补齐用户资料与头像
       -> 消息存储服务：为会话列表读取最近 1 条消息
  -> 网关：好友申请、处理结果、删好友、新会话 WebSocket 通知
```

好友服务本身不生产或消费 RabbitMQ 消息。RabbitMQ 属于“消息转发 -> 消息存储”链路；本阶段只是通过 `GetRecentMsg` 读取已经持久化的最近消息。

审计阶段先完成只读核对和语义选择；用户确认后已创建 `feature/friend-service` 实现好友服务，仍不提前编码网关或 Qt，也不修改公共协议。协议的 9 个 RPC、字段和 Qt 缓存流向已在 [好友协议说明](friend-protocol.md) 中逐项登记，本文件不重复枚举全部字段。

## 2. 老师固定提交的真实调用链

### 2.1 九个 RPC

| RPC | 课程顺序 | 课程结果边界 |
|---|---|---|
| `GetFriendList` | 查双向关系中的对端 ID，再批量调用户服务 | 使用无序容器，返回顺序不稳定；查询异常可能伪装成空列表 |
| `FriendRemove` | 先删双向关系，再删对应单聊会话及成员 | 两个独立事务，前者成功、后者失败时会部分完成；重复删除通常失败 |
| `FriendAdd` | 查是否已是好友，再查同方向申请，最后插入申请事件 | 不校验自己加自己、目标用户存在性和反向申请；同一用户对可并存重复申请 |
| `FriendAddProcess` | 按申请人/处理人找申请并删除；同意后依次写关系、单聊会话和两名成员 | 请求中的 `notify_event_id` 未参与定位；先删申请、后续多事务失败会丢失申请并留下半成品 |
| `FriendSearch` | 排除自己和现有好友，ES 按 ID/手机号/昵称搜索，再批量补用户资料 | ES/关系查询故障可能伪装成成功空列表；结果顺序不稳定 |
| `GetPendingFriendEventList` | 查当前用户收到的申请人 ID，再批量补资料 | 响应只填申请人，不填事件 ID；重复申请无法形成可精确处理的事件闭环 |
| `GetChatSessionList` | 分别查单聊/群聊；单聊批量补对端资料；逐会话调用 `GetRecentMsg(count=1)` | 最近消息调用失败或成功空结果都只表现为没有 `prev_message`，会话列表仍成功；存在 N+1 RPC |
| `ChatSessionCreate` | 先创建群聊会话，再批量插入客户端提供的成员 | 两个独立事务；不自动加入/校验创建者，不校验空成员、重复成员或用户存在性 |
| `GetChatSessionMember` | 按会话 ID 查成员，再批量补用户资料 | 不验证请求者是否属于目标会话；数据库异常可能伪装成空列表 |

### 2.2 网关身份和通知

课程网关的 9 条好友路由都先用 Redis Session 解析用户身份，并覆盖客户端自报的 `user_id`，因此公网入口的当前用户 ID 是可信的。好友 ID、申请事件、会话 ID 和群成员列表仍来自客户端，好友服务必须决定是否再次校验。

业务 RPC 成功后，网关以 WebSocket 尽力通知在线用户：

- `FriendAdd` 通知被申请人；
- `FriendAddProcess` 通知申请人，若同意则再通知双方新单聊会话；
- `FriendRemove` 通知被删除的一方；
- `ChatSessionCreate` 通知请求中列出的群成员。

这些通知没有 ACK、重试或事务回滚。用户离线或通知失败不应撤销已经提交的 MySQL 业务结果。课程还存在事件 ID 没有完整进入通知、群创建响应被网关清空等协议闭环问题，正式实现不能依赖这些偶然行为。

### 2.3 课程数据模型

- 好友关系保存为两条有向记录；课程表只有 `user_id`、`peer_id` 的普通索引，没有用户对唯一约束；
- 好友申请的 `event_id` 唯一，但申请人/被申请人用户对不唯一；删除和处理按用户对而不是事件 ID；
- 会话 ID 唯一，类型分 `SINGLE` 与 `GROUP`；
- 会话成员只有会话 ID 普通索引，没有 `(chat_session_id, user_id)` 唯一约束；
- 好友处理同意时的“关系、会话、成员”跨多个事务，群创建的“会话、成员”也是两个事务；
- 删除好友不会删除历史消息，课程只删除好友关系、单聊会话和会话成员。

这些是课程实现事实，不等于本项目必须保留的数据库缺陷。

## 3. 当前项目已经具备什么

| 能力 | 当前状态 | 对好友服务的含义 |
|---|---|---|
| `proto/rpc/friend.proto` | 9 个 RPC 已通过协议契约测试 | 不需要重写协议；应把现有 `event_id` 真正用于申请闭环 |
| 通知与网关协议 | 通知 oneof、HTTP 路径和身份流向已整理 | 本阶段不实现网关，但服务响应必须给未来通知留下完整数据 |
| 用户服务 | `GetMultiUserInfo` 已按去重、严格全命中语义验收 | 好友列表、申请列表、成员列表可直接复用；头像补全失败会使整批调用失败 |
| Elasticsearch 用户索引 | 支持按用户 ID、手机号和昵称搜索并排除 ID | 功能分支新增 `TrySearch()`，在保持旧接口兼容的同时区分真实空结果与索引故障 |
| 会话成员 ODB 表 | 已有插入和“空结果/存储故障”分型读取 | 缺少成员删除、批量原子写和复合唯一约束；实体当前与用户 ODB 输入共存 |
| 消息存储服务 | `GetRecentMsg` 已验收，成功空列表与 RPC 失败可区分 | 会话列表可把成功空结果视为无预览；依赖故障是否降级需冻结 |
| MySQL/ODB 基础设施 | 数据库工厂、事务和真实集成测试已稳定 | 功能分支新增关系、申请、会话实体和 1B 分步仓储，成员继续复用现有实体 |
| Etcd/Channel | 用户、消息等服务发现模式已验收 | 可复用为好友服务的两个内部 brpc 适配器 |
| RabbitMQ | 转发与存储阶段已验收 | 好友服务不直接依赖 RabbitMQ |
| 服务目录 | 功能分支新增 `services/friend/` | 9 个 RPC、生产适配器和服务装配已落盘，并通过 Linux 正式验证 |

## 4. 课程风险与工程修正

### 4.1 事件身份必须闭环

申请事件应由 `FriendAdd` 生成并返回，在待处理列表和 WebSocket 通知中携带，`FriendAddProcess` 必须按这个事件 ID 精确处理，同时校验该事件确实属于当前处理人。课程按用户对处理会把重复申请混在一起，也使协议已有的 `event_id` 失去意义。

这是协议正确性修正，建议作为两种实现方案的共同基线，不把课程漏用字段视为需要保留的架构选择。

### 4.2 存储故障不能伪装成空结果

关系、申请、会话、成员和 ES 搜索接口都需要至少区分：成功有结果、成功无结果、唯一冲突、存储故障。否则登录用户会把数据库或 ES 故障误认为“没有好友/没有申请/没有成员/没有候选用户”。

### 4.3 输出与并发

列表应按稳定键排序，测试和 Qt 不依赖 `unordered_map` 的偶然顺序。数据库唯一约束才是并发最终裁决；但用户本阶段选择 1B，因此当前只对协议已有的事件 ID、会话 ID 保留唯一约束，用户对、活动申请和成员复合唯一性随 1A 延期：

- 好友关系应约束同一有向关系不重复；
- 申请策略必须和用户对唯一键或活动状态一致；
- 单聊会话应保证同一无序用户对最多一个活动会话；
- 会话成员应约束同一用户在同一会话只出现一次。

### 4.4 跨服务失败

MySQL 是好友、申请、会话和成员的权威数据。用户资料与最近消息是读取时补全：

- 用户资料失败会造成列表缺少必要主体，建议整批 RPC 明确失败；
- 最近消息只是会话预览，建议成功空结果和消息服务故障都降级为“不带 `prev_message`”，但日志中必须区分；
- WebSocket 是提交后的尽力通知，不参与数据库事务，也不能反向决定 RPC 是否成功。

## 5. 推荐的最小实现结构

用户确认后，第一版包含：

- `FriendRepository`：关系、申请、会话、成员的分型查询和事务命令；
- 独立好友 ODB 实体与建表脚本，并与现有会话成员实体保持单一来源；
- `UserSearch`：封装 ES 并区分成功空结果与故障；
- `UserProfileReader`：通过 brpc 严格批量读取用户资料；
- `RecentMessageReader`：通过 brpc 读取每个会话最近一条消息；
- 可注入的事件 ID、会话 ID 生成器；
- `FriendServiceImpl`：实现 9 个 RPC，只接受网关注入的当前用户 ID；
- `services/friend/main.cpp`：装配 MySQL、ES、Etcd/Channel 和 brpc Server。

首次启动正式好友服务前，应先对目标 MySQL 数据库依次执行 `scripts/sql/create_friend_tables.sql` 与 `scripts/sql/create_chat_session_member.sql`。脚本使用 `CREATE TABLE IF NOT EXISTS`，缺表时补齐 `relation`、`friend_apply`、`chat_session` 和 `chat_session_member`；若遗漏，服务可以启动并注册，但首个好友列表请求会以存储故障失败。

首轮不包含网关 HTTP/WebSocket、Qt、RabbitMQ 改造、历史消息删除、头像缓存或 Docker 编排。

## 6. 已选择的失败与补偿边界

| 场景 | 当前 1B + 2B 结果 |
|---|---|
| 请求缺少课程必需字段 | 不写数据库，RPC 明确失败 |
| 自己加自己、目标用户不存在 | 2B 不主动校验；按课程请求继续执行，明确保留无效关系风险 |
| 同方向重复申请 | 1B 按课程返回“申请已存在”；不把重复请求视为幂等成功 |
| 反向待处理申请 | 1B 不自动合并或接受；仍可创建另一方向事件 |
| 申请处理事件不存在、已处理或不属于当前用户 | 不写关系/会话，RPC 明确失败 |
| 同意申请时后续写入失败 | 1B 保留课程多事务顺序，申请可能已删除，关系/会话/成员可能部分完成 |
| 拒绝申请 | 只把该事件标记处理/删除，不创建关系和会话 |
| 删除非好友或重复删除 | 1B 不保证幂等；按当前步骤结果返回失败 |
| 关系删除成功、单聊会话删除失败 | 1B 返回失败但不恢复关系 |
| 群会话成功、成员写入失败 | 1B 返回失败但不删除已创建的空/半成员会话 |
| 非成员查询会话成员 | 2B 不授权检查，只要能调用 RPC 且知道会话 ID 即可查询 |
| 群成员列表未包含创建者 | 2B 不自动加入，按客户端列表创建 |
| 用户资料服务失败或缺项 | 整批列表 RPC 失败，不返回残缺主体 |
| 最近消息成功空结果 | 会话成功返回，不设置 `prev_message` |
| 最近消息服务故障 | 会话成功返回但不设置 `prev_message`，记录降级原因 |
| ES 搜索故障 | `FriendSearch` 明确失败，不伪装成没有候选用户 |
| WebSocket 通知失败 | 不回滚 MySQL；未来网关单独记录与补偿 |

## 7. 首个测试范围（数量已冻结）

- 9 个 RPC 的最小成功路径；
- 申请事件 ID 从创建、列表到处理的完整闭环；
- 自己加自己、目标不存在、重复/反向申请、事件越权和重复处理；
- 同意申请、删除好友和群创建的 1B 调用顺序、部分成功与业务 ID 唯一冲突；
- 搜索排除自己/好友、稳定顺序、ES 空结果与故障分型；
- 用户批查失败/缺项、最近消息为空/故障的既定降级；
- 会话成员查询授权和群创建者处理，按选择 2 固化；
- 真实 MySQL、Elasticsearch、用户服务和消息存储服务 brpc 适配器测试；
- Ubuntu 22.04 干净配置、完整编译与全量 CTest。

以现有 CTest 192/192 为稳定基线，冻结新增 **24 项**，正式目标为 **216/216**：好友 RPC 16 项、真实 MySQL/ODB 4 项、Elasticsearch 搜索分型 2 项、用户/最近消息 brpc 生产适配器 2 项。`feature/friend-service` 已按此范围落盘；若 Linux 发现协议或构建层硬缺口，必须先记录原因再调整数量。

## 8. 用户选择（已确认）

2026-08-17，用户确认好友服务采用 `1B + 2B`，优先完成课程最小闭环；`1A + 2A` 的完整目标、风险和验收条件已转入 `improve.md`，待项目主体基本完成后再决定是否实施。

### 选择 1：申请与多表写入采用哪种一致性

- **1A（延期）— 事件唯一 + 原子事务。** 事件 ID 精确处理；同方向重复申请幂等返回已有事件，反向待处理申请冲突；同意申请、删好友和建群各自原子完成。
- **1B（本阶段采用）— 保留多事务顺序。** 更接近课程、代码较少，但任一步失败都可能留下关系、会话、成员或申请状态不一致，重复操作含义也不稳定。

### 选择 2：好友服务做多少授权与成员校验

- **2A（延期）— 服务端校验业务边界。** 校验目标用户、禁止自己加自己、会话成员查询要求请求者属于会话；群创建自动加入创建者并验证成员。
- **2B（本阶段采用）— 主要信任网关和客户端列表。** 只依赖网关身份，不强制会话成员授权，不自动修正群创建者和成员列表；知道会话 ID 的调用者可能越权读取成员，客户端也可能创建自己不在其中的群。

本阶段仍采用共同工程修正：事件 ID 闭环、存储故障分型、事件/会话业务 ID 唯一约束、稳定输出、严格用户资料补全、最近消息预览尽力降级，以及 WebSocket 不回滚数据库。这些修正不把 1B 多事务升级为 1A，也不把 2B 网关信任升级为 2A 服务端授权。

## 9. 学习自检

1. 为什么网关已经验证 Session，好友服务仍可能需要检查“请求者是否属于这个会话”？
2. 为什么给好友申请生成唯一 `event_id` 后，数据库仍需要用户对或活动状态约束？

答案线索：身份认证只说明“你是谁”，资源授权还要说明“你能访问什么”；事件唯一只防 ID 重复，不能自动阻止同一业务关系出现多个活动事件。

## 10. 来源

课程固定提交：

- [好友服务实现](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/friend/source/friend_server.hpp)
- [好友服务入口与装配](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/friend/source/friend_server.cc)
- [网关好友路由与通知](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.hpp)
- [好友协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/proto/friend.proto)
- [好友关系表封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_relation.hpp)
- [好友申请表封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_apply.hpp)
- [会话表封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_chat_session.hpp)
- [会话成员表封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_chat_session_member.hpp)
- [好友关系实体](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/odb/relation.hxx)
- [好友申请实体](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/odb/friend_apply.hxx)
- [会话实体](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/odb/chat_session.hxx)
- [会话成员实体](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/odb/chat_session_member.hxx)

课程源码只用于个人学习核对；本项目后续只提交原创实现。

## 11. 功能分支实现状态

- 实现提交：`7d974bc feat(friend): 实现1B与2B好友服务`；正式验收节点：`feature/friend-service@88ce917`；
- 实现范围：关系/申请/会话 ODB 映射与 1B 分步仓储、ES 用户搜索分型、用户与最近消息 brpc 适配器、9 个好友 RPC、服务装配和 SQL；
- 测试范围：新增 24 项，包括 RPC 16、生产适配器 2、真实 ODB/MySQL 4、Elasticsearch 2；
- 本地检查：敏感信息扫描、测试数量和文件存在性检查、`git diff --check`、精确暂存范围均通过；
- 首轮 Linux 构建：164 个构建步骤全部完成、CTest 注册 216 项；旧验收脚本仍期待消息存储基线 192，因数量门禁退出，不属于编译或业务测试失败；
- 门禁修复：`88ce917 fix(test): 更新好友服务验收门禁` 将总数更新为 216，并增加好友 24 项独立计数；
- 正式命令：设置 `IM_ES_HOST`、`IM_MYSQL_*`、`IM_RABBITMQ_URI` 并刷新 `sudo` 凭据后，执行 `IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`；
- Ubuntu 22.04 结果：CTest 216/216，0 失败，总耗时 67.17 秒，退出码 0；
- 标签结果：`brpc` 104 项、`config` 8 项、`es` 9 项、`etcd` 3 项、`odb` 13 项、`rabbitmq` 3 项、`redis` 9 项；
- 依赖门禁：brpc 1.16.0、Protobuf 3.12.4、Elasticsearch/IK 7.17.21、Redis 6.0.16、hiredis 0.14.1、redis-plus-plus 1.3.15、RabbitMQ 4.3.4、AMQP-CPP 4.3.27 均由同一验收脚本检查；
- 阶段结论：真实 MySQL/ES、用户/最近消息 brpc 适配器和既有 RabbitMQ/Redis/Etcd 回归均无意外 Skip；1B + 2B 好友管理服务正式闭环，并随验收记录 fast-forward 合并到 `master@88f592f`；1A + 2A 继续保留在 `improve.md`。
