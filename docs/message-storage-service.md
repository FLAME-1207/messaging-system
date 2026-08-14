# 消息存储服务课程调用链核对

> 核对基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`；本项目实现节点为 `32e9620`，Ubuntu 22.04 已通过 CTest 192/192。本文件记录课程事实、已确认的 1B + 2B 语义、原创实现边界和正式验收结果。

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

## 4. 当前 1B + 2B 的最小实现结构

用户已确认本阶段采用课程最小的 1B + 2B。请求校验、存储故障分型、稳定排序、严格批量补全和可替换依赖仍属于工程质量修正；处理结果驱动 ACK 与成员授权不会混入当前实现，统一延期到根目录 `improve.md`。

### 4.1 消费入口

新增可替换消费者接口，但按 1B 保持 `void` 业务回调。AMQP 适配器在收到 delivery 的同一 Channel 上调用业务处理；回调正常返回后无条件 ACK。解析、索引、文件或数据库失败只记录并返回，不执行 `nack/requeue`，也不配置当前阶段的重试队列或 DLX。

业务处理必须捕获异常，避免异常越过 AMQP 回调边界导致进程终止；这只是进程稳定性修正，不改变“失败也 ACK”的 1B 语义。

### 4.2 MySQL 消息仓储

MySQL 作为历史/最近查询的数据来源，仓储至少需要区分：

- 插入成功；
- 相同 `message_id` 已存在；
- 查询成功但无记录；
- 存储故障。

当前消费者即使遇到重复或存储故障也会在回调返回后 ACK。唯一索引保证不会出现两条相同 `message_id` 的 MySQL 行，但不声称文件和 ES 副作用已经幂等；仓储应把重复与一般故障分开记录，便于测试和后期升级 1A。

历史与最近查询建议显式冻结稳定顺序：`create_time ASC, message_id ASC`。最近消息可先按同一键倒序取 N 条再反转；`msg_count` 必须有正数和上限校验。第一版继续登记但不实现课程未使用的 `cur_time`，不能在文档或测试中声称已经分页。

### 4.3 Elasticsearch 消息索引

只索引文本消息，并区分“无匹配”和“ES 故障”。按课程顺序，文本先写 ES，再插入 MySQL；任一步失败都结束业务回调并由 1B 消费器 ACK。当前阶段不实现补偿任务，因此必须明确保留搜索侧写与 MySQL 不一致风险。

### 4.4 文件服务适配器

图片、文件和语音必须先成功上传，MySQL 才能保存其 `file_id`。当前文件服务每次上传都会生成新 ID：如果上传成功后 MySQL 失败，重投会再次上传并留下更多孤立文件。

第一版明确接受课程边界：文件上传或 MySQL 失败后仍 ACK；上传成功但 MySQL 失败会留下孤立文件。当前不扩展文件协议，也不实现重试和清理。

### 4.5 三条查询

统一执行以下规则：

1. 校验 request ID、会话 ID、时间范围、数量或搜索词；
2. 按 2B 忽略 `user_id/session_id`，不执行会话成员授权；
3. 仓储故障返回 `success = false`，真实空结果才返回成功空列表；
4. 没有附件时不调用文件服务；
5. 用户/文件批量补全必须严格全命中，缺项即整批失败；
6. 任何失败都清空不完整的 `msg_list`；
7. 日志只保留必要 ID，不记录二进制正文或敏感内容。

`MsgSearch` 只返回文本消息。历史/最近查询返回四种消息，并按 MySQL 记录中的 `file_id` 从文件服务补内容。

## 5. 失败与补偿矩阵

| 阶段 | 当前 1B + 2B 边界 |
|---|---|
| Protobuf 解析失败 | 不写下游；业务回调返回后 ACK，不重投 |
| 消息字段或 oneof 非法 | 校验后终止；业务回调返回后 ACK，不重投 |
| 文本 ES 写入失败 | 不进入 MySQL；回调返回后 ACK |
| 文件上传失败 | 不进入 MySQL；回调返回后 ACK |
| ES/文件成功、MySQL 失败 | 回调返回后 ACK；保留搜索侧写或孤立文件 |
| 相同消息重复投递 | MySQL 唯一索引阻止重复行；ES 可能覆盖，附件可能再次上传；最后 ACK |
| 处理成功但 ACK 未到 Broker | 可能再次投递；当前只保证 MySQL 不产生重复 ID 行，不保证全部副作用幂等 |
| MySQL 查询故障 | RPC 明确失败，不伪装成成功空列表 |
| ES 查询故障 | RPC 明确失败，不伪装成成功空列表 |
| 用户/文件服务失败或缺项 | 整批 RPC 失败且不返回部分列表 |
| 非成员或缺少身份 | 2B 不检查成员资格；只要能调用内部 RPC 即按会话 ID 查询 |
| 真正没有结果 | 成功空列表 |

处理结果驱动 ACK、受限重试、死信、完整幂等、附件治理和成员授权已登记到 `improve.md`，当前阶段不得声称这些能力已经完成。

## 6. 首个可验收范围（数量已冻结）

用户确认后，首个功能分支覆盖：

- 消息 ODB 实体、MySQL 仓储、唯一冲突和稳定排序；
- 文本消息 ES 索引与“空结果/故障”分型；
- 可替换用户资料、文件读写和 RabbitMQ 消费接口；
- 四种消息消费成功路径；
- 解析失败、正文非法、依赖故障、重复投递和 1B 无条件 ACK 路径；
- 三条真实 brpc 查询的成功、成功空列表、非法参数、仓储故障、补全缺项与 2B 不授权边界；
- 真实 MySQL、Elasticsearch、RabbitMQ 和必要的文件服务集成测试；
- Linux 干净配置、完整编译与全量 CTest。

暂不包含：

- 网关 HTTP 路由、WebSocket 或 Qt；
- 好友业务服务；
- Publisher Confirm/Outbox；
- 文件删除、垃圾回收或跨存储分布式事务；
- `cur_time` 分页；
- RabbitMQ 集群高可用。

已从 `master@ee8633c` 创建 `feature/message-storage`，冻结新增 19 项：消息持久化/三条 RPC/生产适配器 11 项、ODB/MySQL 3 项、Elasticsearch 3 项、RabbitMQ 1B 消费 2 项。正式目标为 CTest 192/192，其中 `brpc` 86 项、`odb` 9 项、`es` 7 项、`rabbitmq` 3 项。

## 7. 用户选择（已确认）

2026-08-14，用户确认阶段六采用 `1B + 2B`；`1A + 2A` 的完整改进目标与验收条件转入根目录 `improve.md`，待项目主体基本结束后再单独实施。

### 选择 1：消费者什么时候 ACK

- **1A（延期）— 处理结果驱动**：成功或同内容重复后才 ACK，临时故障受限重投，永久故障进入隔离路径。
- **1B（本阶段采用）— 回调返回即 ACK**：保留课程 `void` 回调和无条件 ACK；解析、文件、ES 或 MySQL 失败都可能永久丢失消息。

### 选择 2：消息查询是否校验会话成员

- **2A（延期）— 存储服务强制成员授权**：用户查询前验证其属于目标会话，并为好友服务建立独立可信内部边界。
- **2B（本阶段采用）— 信任网关，不做成员授权**：消息存储服务忽略 `user_id/session_id`，任何能直连 brpc 的调用者只要知道会话 ID 就能查询；明确保留越权风险。

## 8. 学习自检

在实现前请先想一遍：

1. 为什么“durable queue”不能单独证明消息在 RabbitMQ 重启后仍存在？
2. 为什么消费者可能收到同一消息两次，而 `message_id` 唯一索引仍不足以完成安全幂等？

答案线索：队列耐久性、消息持久属性、Publisher Confirm、未 ACK 自动重投，以及“相同 ID、不同正文”的冲突都属于不同层次的问题。

## 9. 项目实现与正式验收

- 实现节点：`15773b2 feat(message): 实现1B与2B消息存储`；Linux 编译依赖修复节点：`32e9620`。
- 正式命令：设置 `IM_ES_HOST`、`IM_MYSQL_*`、`IM_RABBITMQ_URI` 并刷新 `sudo` 凭据后，执行 `IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`。
- Ubuntu 22.04 结果：CTest 192/192，0 失败，总耗时 46.77 秒，退出码 0。
- 标签结果：`brpc` 86 项、`config` 8 项、`es` 7 项、`etcd` 3 项、`odb` 9 项、`rabbitmq` 3 项、`redis` 9 项；真实 MySQL/ES 与 RabbitMQ 投递、消费均实际执行。
- 阶段边界：1B 的失败后 ACK 与 2B 的无成员授权属于已知课程取舍，不得表述为可靠消费或查询鉴权；1A + 2A 已保留在 `improve.md`。

## 10. 来源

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
