# 消息存储服务课程调用链核对

> 核对基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`；当前项目稳定基线为 `master@e208f98`，Ubuntu 22.04 已通过 CTest 173/173。本文件只冻结课程事实、当前差距和待确认语义，不表示消费者或消息存储业务已经实现。

## 1. 本阶段到底要做什么

消息转发服务负责组织完整 `MessageInfo` 并发布到 RabbitMQ；消息存储服务负责异步消费、持久化，并提供三个读取 RPC。发送成功、Broker 接收成功和消息最终可查询是三个不同结果。

```text
转发服务
  -> RabbitMQ 中的序列化 MessageInfo
  -> 消息存储消费者
       -> MySQL：消息权威记录
       -> Elasticsearch：文本搜索侧写
       -> 文件服务：图片、文件、语音二进制

网关/内部服务
  -> GetHistoryMsg / GetRecentMsg / MsgSearch
  -> MySQL 或 Elasticsearch
  -> 用户服务补发送者资料
  -> 文件服务补二进制正文
```

本轮只读核对，不创建功能分支，不实现 RabbitMQ consumer、网关或 Qt，也不修改公共协议。

## 2. 老师固定提交的真实调用链

### 2.1 服务装配

课程消息服务同时依赖：

- MySQL `MessageTable`；
- Elasticsearch `ESMessage`；
- RabbitMQ `MQClient`；
- Etcd/Channel 管理器，用于发现用户服务和文件服务；
- brpc `MsgStorageService`，提供三条查询 RPC。

构造服务时会调用 `ESMessage::createIndex()`，但没有检查返回结果。Builder 先启动 RPC 服务，再给 RabbitMQ 绑定 `MessageServiceImpl::onMessage` 并开始消费。

### 2.2 RabbitMQ 消费与四类消息写入

`onMessage` 的顺序如下：

1. 把 RabbitMQ body 解析成 `MessageInfo`；解析失败直接返回。
2. 根据 `message_type` 分支处理正文：
   - `STRING`：先把文本写入 Elasticsearch；
   - `IMAGE`：把图片上传文件服务，取得 `file_id`；
   - `FILE`：把文件名、大小和内容上传文件服务，取得 `file_id`；
   - `SPEECH`：把语音内容上传文件服务，取得 `file_id`；
   - 未知类型：直接返回。
3. 组织 ODB `Message`，最后插入 MySQL。

课程实现没有跨 MySQL、Elasticsearch、文件服务的事务或补偿：

- 文本已经进入 ES、MySQL 却失败时，搜索可能看得到，历史查询却看不到；
- 二进制已经上传、MySQL 却失败时，会留下没有消息引用的孤立文件；
- `file_size` 只在 `FILE` 分支赋值，文本、图片和语音路径最后仍写入这个未初始化局部变量，存在未定义行为；
- 消费入口没有完整校验消息 ID、会话 ID、发送者、时间戳、oneof 分支和正文元数据。

### 2.3 课程 ACK 语义

课程 `MQClient::consume` 的回调类型是 `void(const char*, size_t)`。`onReceived` 调用业务回调后，无论业务回调是成功还是因解析、ES、文件或 MySQL 失败而提前返回，都会执行 `ack(deliveryTag)`。

因此课程行为实际是：

> 只要业务回调返回，消息就被确认；业务失败不会自动重投。

这不是“至多一次处理已经成功”，而是“失败也可能被当成完成”。RabbitMQ 官方说明，手动 ACK 用于确认消费者已经处理完成；连接在未 ACK 时断开，Broker 会自动重新入队，因此消费者必须按可重投和幂等方式设计。

### 2.4 三条查询 RPC

| RPC | 课程主数据源 | 补全依赖 | 课程结果语义 |
|---|---|---|---|
| `GetHistoryMsg` | MySQL：会话 + 时间闭区间 | 用户服务、文件服务 | 空结果返回成功；没有明确排序 |
| `GetRecentMsg` | MySQL：时间倒序取 N 条后反转 | 用户服务、文件服务 | 最终按时间正序；忽略 `cur_time` |
| `MsgSearch` | Elasticsearch：会话精确过滤 + 文本匹配 | 用户服务 | 只返回文本消息；搜索排序未冻结 |

`GetHistoryMsg` 和 `GetRecentMsg` 会收集非空 `file_id`，批量调用文件服务，再批量调用用户服务。课程实现有三个重要边界：

- 即使一批消息全是文本、待下载文件集合为空，仍会调用文件服务；
- 用户或文件批量响应整体成功但缺少某个 key 时，`unordered_map::operator[]` 会产生默认空对象，RPC 仍可能返回不完整消息；
- 未知消息类型发生在响应已经设为成功之后，可能得到部分列表。

课程 MySQL 和 ES 封装还会把部分查询异常折叠为空 `vector`，所以 `success == true` 且空列表既可能是“确实无结果”，也可能掩盖存储故障。正式实现必须区分这两者。

### 2.5 MySQL 与 Elasticsearch 细节

课程 ODB `Message` 的 `message_id` 有唯一索引，`session_id` 有普通索引；正文、`file_id`、文件名和大小是 nullable。它没有乐观版本，也没有 `(session_id, create_time, message_id)` 复合排序索引。

`MessageTable::recent` 使用字符串拼接构造 `session_id` 与 `LIMIT` 条件，再按 `create_time DESC` 查询并反转；`range` 使用 ODB 条件，但没有明确 `ORDER BY`。查询异常只记录日志并返回空列表。

课程 ES `message` 索引保存：

- `user_id`；
- `message_id`；
- `create_time`；
- `chat_session_id`；
- 文本 `content`。

只有文字消息进入这个索引。ES 查询异常或解析异常同样可能表现为空结果。

### 2.6 网关与好友服务的身份边界

课程网关的三个 HTTP 路径是：

- `/service/message_storage/get_history`；
- `/service/message_storage/get_recent`；
- `/service/message_storage/search_history`。

网关先用客户端 `session_id` 查询 Redis，再覆盖可信 `user_id` 后调用消息存储 RPC。可是课程 `MessageServiceImpl` 不读取身份字段，也不检查该用户是否属于目标会话。

好友服务还会在构造会话列表时内部调用 `GetRecentMsg(msg_count = 1)` 来补上一条消息，并且不设置 `user_id/session_id`。因此如果本项目把成员授权放进消息存储服务，就必须为这种内部调用另设可信边界，不能简单地把“缺少用户 ID”自动当作可信。

## 3. 当前项目已经具备什么

| 能力 | 当前状态 | 对消息存储阶段的含义 |
|---|---|---|
| `proto/rpc/message.proto` | 三条 RPC 和全部消息已通过协议测试 | 不需要重写协议；`cur_time` 仍只是保留字段 |
| `base.proto::MessageInfo` | 转发服务已经生成完整消息 | RabbitMQ 消费体可以直接解析这个结构 |
| 消息转发服务 | 1B 信任网关身份、2B 本地 `publish()` 成功 | 上游没有 Publisher Confirm，成功不等于 Broker 确认 |
| RabbitMQ | 有可替换 `MessagePublisher` 和真实发布器 | 只有生产者，没有消费者抽象、ACK 结果和重投策略 |
| RabbitMQ 队列 | 固定共享队列已改为 durable | 当前发布代码未显式设置 persistent message；durable queue 单独不足以保证重启后保留消息 |
| ODB/MySQL | 有数据库工厂、用户表和会话成员表 | 没有 `Message` 实体、消息表、仓储和排序索引 |
| Elasticsearch | 只有 `UserIndex` | 没有消息索引、文本写入和故障分型搜索接口 |
| 文件服务 | `PutSingleFile`、`GetMultiFile` 已验收 | 可保存附件，但每次 Put 都生成新 ID，不能幂等重放，也没有删除 RPC |
| 用户服务 | 严格 `GetMultiUserInfo` 已验收 | 可以补发送者；消息服务仍需检查批量结果完整性 |
| 会话成员 | 已有 ODB 表和故障分型读取 | 可以扩展成查询授权依据，但当前只被转发服务使用 |
| 消息 ID | 当前 `Uuid()` 仅保证进程内唯一 | MySQL 唯一索引仍是重复 ID 的最终裁决，跨实例碰撞需显式处理 |

这里还有一个端到端边界：RabbitMQ 官方可靠性指南要求重要消息同时使用 durable queue 和 persistent message；当前项目只完成了前者，而且用户已为转发阶段选择 2B、不等待 Publisher Confirm。消息存储消费者即使做得可靠，也不能反向证明从未到达 Broker 的消息会被保存。

## 4. 推荐的最小实现结构

以下是设计建议，必须等用户确认第 7 节选项后才进入功能分支。

### 4.1 消费入口

新增可替换消费者接口，业务回调不再返回 `void`，而是返回明确结果，例如：

- `stored`：权威记录已提交；
- `duplicate`：相同 `message_id` 已存在且语义一致；
- `retryable_failure`：临时依赖或存储故障；
- `permanent_failure`：无法解析、类型/正文非法或 ID 冲突且内容不一致。

AMQP 适配器必须在收到 delivery 的同一 Channel 上根据结果执行 ACK、重投或拒绝；业务层不直接操作 delivery tag。

只依靠 `redelivered` 布尔值不能精确统计次数。RabbitMQ 4.x 对不同队列类型和 `nack/reject` 的投递计数规则不同，若采用重试，需要用明确的重试头/重试队列/DLX 或受控策略限制次数，避免毒消息高速循环。

### 4.2 MySQL 消息仓储

MySQL 作为消息权威来源，仓储至少需要区分：

- 插入成功；
- 相同 `message_id` 已存在；
- 查询成功但无记录；
- 存储故障。

重复 ID 不能一律当成功：应读取已有记录并校验会话、发送者、类型、时间和正文/文件引用是否一致；同 ID 不同内容属于永久冲突。

历史与最近查询建议显式冻结稳定顺序：`create_time ASC, message_id ASC`。最近消息可先按同一键倒序取 N 条再反转；`msg_count` 必须有正数和上限校验。第一版继续登记但不实现课程未使用的 `cur_time`，不能在文档或测试中声称已经分页。

### 4.3 Elasticsearch 消息索引

只索引文本消息，并区分“无匹配”和“ES 故障”。MySQL 中仍保留文本正文，因此 ES 是可重建的搜索侧写，不应成为历史消息的权威来源。

每次消费或重复投递都可以按 `message_id` 覆盖同一 ES 文档；MySQL 已存在的重复消息仍可再次尝试补索引。若采用 MySQL 权威方案，ES 最终失败应记录待补偿状态或至少记录可检索日志，不能把 MySQL 已提交伪装成整体回滚。

### 4.4 文件服务适配器

图片、文件和语音必须先成功上传，MySQL 才能保存其 `file_id`。当前文件服务每次上传都会生成新 ID：如果上传成功后 MySQL 失败，重投会再次上传并留下更多孤立文件。

第一版可以明确接受“消息不丢优先，孤立文件后续清理”的边界；更完整的方案是增加按业务键幂等写入、删除/回收能力或待提交状态。未确认前不扩展文件协议。

### 4.5 三条查询

统一执行以下规则：

1. 校验 request ID、会话 ID、时间范围、数量或搜索词；
2. 按第 7 节选择执行成员授权；
3. 仓储故障返回 `success = false`，真实空结果才返回成功空列表；
4. 没有附件时不调用文件服务；
5. 用户/文件批量补全必须严格全命中，缺项即整批失败；
6. 任何失败都清空不完整的 `msg_list`；
7. 日志只保留必要 ID，不记录二进制正文或敏感内容。

`MsgSearch` 只返回文本消息。历史/最近查询返回四种消息，并按 MySQL 记录中的 `file_id` 从文件服务补内容。

## 5. 失败与补偿矩阵

| 阶段 | 课程行为 | 推荐边界 |
|---|---|---|
| Protobuf 解析失败 | 回调返回后仍 ACK | 永久失败；拒绝且不重投，配置 DLX 时进入死信 |
| 消息字段或 oneof 非法 | 基本未校验，最后仍可能 ACK | 永久失败；不写任何下游 |
| 文件上传失败 | 返回后 ACK | 可重试失败；受限重投 |
| 文件成功、MySQL 失败 | 孤立文件并 ACK | 重投保证消息优先；登记孤立文件风险，后续回收 |
| 文本 MySQL 成功、ES 失败 | 课程实际是 ES 先写，顺序相反 | MySQL 保持权威；ES 记录待补偿，不伪装回滚 |
| 相同消息重复投递 | MySQL 唯一冲突被当通用失败，随后 ACK | 内容一致则幂等成功；内容冲突则永久失败 |
| 处理成功但 ACK 丢失 | 未定义 | Broker 可能重投；依靠消息 ID 幂等处理 |
| MySQL 查询故障 | 可能成功空列表 | RPC 明确失败 |
| ES 查询故障 | 可能成功空列表 | RPC 明确失败 |
| 用户/文件服务失败或缺项 | 失败或补出默认空对象 | 整批失败且不返回部分列表 |
| 真正没有结果 | 成功空列表 | 继续成功空列表 |

如果没有 DLX，`reject(requeue = false)` 会直接丢弃永久失败消息；如果对所有失败无限 `requeue = true`，毒消息会形成重投循环。二者都不能被写成“可靠重试已经完成”。

## 6. 首个可验收范围（数量暂不冻结）

用户确认后，首个功能分支建议覆盖：

- 消息 ODB 实体、MySQL 仓储、唯一冲突和稳定排序；
- 文本消息 ES 索引与“空结果/故障”分型；
- 可替换用户资料、文件读写和 RabbitMQ 消费接口；
- 四种消息消费成功路径；
- 解析失败、正文非法、依赖故障、重复投递、同 ID 冲突和 ACK 结果路径；
- 三条真实 brpc 查询的成功、成功空列表、非法参数、仓储故障、补全缺项与授权选择；
- 真实 MySQL、Elasticsearch、RabbitMQ 和必要的文件服务集成测试；
- Linux 干净配置、完整编译与全量 CTest。

暂不包含：

- 网关 HTTP 路由、WebSocket 或 Qt；
- 好友业务服务；
- Publisher Confirm/Outbox；
- 文件删除、垃圾回收或跨存储分布式事务；
- `cur_time` 分页；
- RabbitMQ 集群高可用。

正式新增测试数量、分支名和目标 CTest 数必须在选择确认后统计并冻结。

## 7. 请用户确认的两项语义

### 选择 1：消费者什么时候 ACK

- **1A（推荐）— 处理结果驱动**：MySQL 权威记录已提交或确认同内容重复后才 ACK；临时故障受限重投，永久非法消息拒绝；ES 失败按可重建侧写补偿，不回滚 MySQL。文件成功而 MySQL 失败时优先保住消息，接受并登记孤立文件风险。
- **1B（课程最小）— 回调返回即 ACK**：保留课程 `void` 回调和无条件 ACK；实现最简单，但解析、文件、ES 或 MySQL 失败都可能永久丢失消息。

### 选择 2：消息查询是否校验会话成员

- **2A（推荐）— 存储服务强制成员授权**：面向用户的请求必须带可信 `user_id`，并验证其属于目标会话；缺少身份直接拒绝。以后为好友服务设计独立的可信内部读取边界，不能把匿名 RPC 自动视为内部调用。
- **2B（课程最小）— 信任网关，不做成员授权**：消息存储服务忽略 `user_id/session_id`，任何能直连 brpc 的调用者只要知道会话 ID 就能查询；与当前转发阶段 1B 风格一致，但明确保留越权风险。

你可以直接回复 `1A 2A`、`1A 2B`、`1B 2A` 或 `1B 2B`。确认后才创建独立功能分支、冻结测试数并编码。

## 8. 学习自检

在选择前请先想一遍：

1. 为什么“durable queue”不能单独证明消息在 RabbitMQ 重启后仍存在？
2. 为什么消费者可能收到同一消息两次，而 `message_id` 唯一索引仍不足以完成安全幂等？

答案线索：队列耐久性、消息持久属性、Publisher Confirm、未 ACK 自动重投，以及“相同 ID、不同正文”的冲突都属于不同层次的问题。

## 9. 来源

课程固定提交：

- [消息服务实现](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/message/source/message_server.hpp)
- [消息服务入口与装配](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/message/source/message_server.cc)
- [RabbitMQ 封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/rabbitmq.hpp)
- [MySQL 消息表封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/mysql_message.hpp)
- [ODB 消息实体](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/odb/message.hxx)
- [Elasticsearch 消息索引](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/data_es.hpp)
- [网关消息查询路由](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.hpp)
- [好友服务内部最近消息调用](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/friend/source/friend_server.hpp)

RabbitMQ 官方资料：

- [Consumer Acknowledgements and Publisher Confirms](https://www.rabbitmq.com/docs/confirms)
- [Negative Acknowledgements](https://www.rabbitmq.com/docs/nack)
- [Reliability Guide](https://www.rabbitmq.com/docs/reliability)
- [Dead Letter Exchanges](https://www.rabbitmq.com/docs/dlx)

课程源码只用于个人学习核对；本项目只提交原创说明与后续独立实现，不复制课程完整实现，也不记录课程配置中的凭据。
