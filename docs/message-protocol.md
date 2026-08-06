# 消息存储 RPC 协议学习说明

> 核对基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。学习阶段以 `master@c05e7d0` 和 Ubuntu 22.04 CTest 66/66 为基线，只读核对协议和真实调用链；学习验收记录已提交为 `e23fedd`，当前实现状态见第 15 节。

## 1. 它在聊天链路中的位置

`transmite` 解决“现在把消息组织好并转发给谁”，`message` 解决“把消息异步保存，并在以后查询回来”。两者通过 RabbitMQ 解耦，实时发送结果和持久化结果不是同一个结果。

```mermaid
flowchart LR
    QtSend["Qt 发送消息"] --> Gateway["网关鉴权"]
    Gateway --> Transmit["消息转发服务"]
    Transmit -->|"GetTransmitTargetRsp"| GatewayReturn["网关响应与推送"]
    GatewayReturn -->|"HTTP NewMessageRsp / WebSocket"| QtReceive["Qt 发送方/接收方"]
    Transmit -->|"发布完整 MessageInfo"| MQ["RabbitMQ"]
    MQ --> StorageWrite["消息存储服务异步消费"]
    StorageWrite --> MySQL["MySQL 消息元数据及文本内容"]
    StorageWrite --> ES["Elasticsearch 文本索引"]
    StorageWrite --> File["文件服务二进制内容"]

    QtQuery["Qt 查询最近/历史消息"] --> Gateway
    Gateway -->|"brpc 查询"| StorageRead["消息存储服务"]
    StorageRead --> MySQL
    StorageRead --> ES
    StorageRead --> File
    StorageRead --> User["用户服务补发送者资料"]
    StorageRead --> Gateway
    Gateway --> QtQuery
```

这里最容易混淆的是：

- `NewMessageRsp.success == true` 只表示转发服务已经组织消息且本地 RabbitMQ `publish` 调用返回成功，不证明 Broker 已确认接收或持久化，也不表示 MySQL、Elasticsearch 和文件服务已经写入成功；
- 这个成功同样不保证 WebSocket 已送达：离线用户或没有可用连接时，课程网关会跳过推送，而且没有客户端送达确认；
- `message.proto` 中的三个 RPC 都用于读取，不存在“保存消息”RPC；
- 消息写入由 RabbitMQ 消费入口接收 `base.proto` 的 `MessageInfo`，不由 Qt 直接调用。

## 2. 原始资料与权威版本

| 用途 | 固定提交中的路径 | 结论 |议 | `code/server/proto/message.proto` | 本项目实现时的 canonical |
| Qt 协议 | `code/client/ChatClient/proto/message_storage.proto` | 与服务端核对客户端 wire 契约 |
| 公共消息 | 两端各自的 `proto/base.proto` | 提供响应中的 `MessageInfo` |
| 服务实现 | `code/server/message/source/message_server.hpp` | 证明查询、MQ 消费和依赖关系 |
| 网关调用 | `code/server/gateway/source/gateway_server.hpp` | 证明 HTTP 鉴权后再调用 brpc |
| 内部调用 | `code/server/friend/source/friend_server.hpp` | 证明好友服务也会查询最近一条消息 |
| Qt 网络层 | `code/client/ChatClient/network/NetClient.cpp` | 证明 Qt 使用 HTTP，不创建 brpc Stub |
| Qt 数据/UI | `model/datacenter.cpp`、`historymessagewidget.cpp`、`mainwidget.cpp` | 证明异步回调、缓存和界面更新链 |

去掉注释和空白后，两份主协议完全一致：

- package：`bite_im`；
- import：`base.proto`；
- option：`cc_generic_services = true`；
- 6 个 message、29 个字段；
- 7 个 proto3 optional、3 个 repeated、0 个 map；
- 1 个 service、3 个 RPC；
- 本文件自身没有 oneof，但响应嵌套的 `MessageInfo` 最终会使用 `base.proto` 中的 `MessageContent.oneof`。

文件名不同不代表协议不同：服务端叫 `message.proto`，Qt 叫 `message_storage.proto`。Qt 文件顶部的服务发现注释写 `/service/message_storage`，但课程配置中的实际 Etcd 服务名是 `/service/message_service`；HTTP 路径才使用 `/service/message_storage/...`。后续不能只凭注释猜运行时服务名。

两端导入的 `base.proto` 仍有已经记录过的差异：Qt 的 `FileMessageInfo.file_size` 和 `file_name` 没有 optional，字段编号和 wire type 不变，但 Qt 无法保留服务端的 presence 区分；Qt 还多一个本链路未使用的 `Message` 包装消息。本项目继续采用服务端 `base.proto` 作为 canonical。

## 3. 三组请求的精确字段

### 3.1 `GetHistoryMsgReq`：按时间区间查询

| 字段 | 编号 | 类型 | presence | 作用 |
|---|---:|---|---|---|
| `request_id` | 1 | `string` | 隐式 | 请求追踪 ID |
| `chat_session_id` | 2 | `string` | 隐式 | 要查询的聊天会话 |
| `start_time` | 3 | `int64` | 隐式 | 开始时间 |
| `over_time` | 4 | `int64` | 隐式 | 结束时间 |
| `user_id` | 5 | `optional string` | 显式 | 网关鉴权后补充的用户 ID |
| `session_id` | 6 | `optional string` | 显式 | Qt 提交的登录会话 ID |

课程 Qt 使用 `QDateTime::toSecsSinceEpoch()` 填写时间。服务实现把它们解释为 Unix 秒，并在 MySQL 中查询闭区间 `[start_time, over_time]`。这些语义来自调用点和实现，不是 Protobuf `int64` 自动保证的。

### 3.2 `GetRecentMsgReq`：查询最近 N 条

| 字段 | 编号 | 类型 | presence | 作用 |
|---|---:|---|---|---|
| `request_id` | 1 | `string` | 隐式 | 请求追踪 ID |
| `chat_session_id` | 2 | `string` | 隐式 | 要查询的聊天会话 |
| `msg_count` | 3 | `int64` | 隐式 | 希望返回的消息数量 |
| `cur_time` | 4 | `optional int64` | 显式 | 为“指定时间前的 N 条”预留的游标 |
| `user_id` | 5 | `optional string` | 显式 | 网关鉴权后补充的用户 ID |
| `session_id` | 6 | `optional string` | 显式 | Qt 提交的登录会话 ID |

课程 Qt 固定设置 `msg_count = 50`，不设置 `cur_time`。固定提交中的网关和消息存储实现也完全没有读取 `cur_time`，因此当前只有字段契约和 presence，没有“按游标翻页”的实际功能。后续契约测试应锁定字段，业务实现不能假装分页已经完成。

课程 MySQL 查询先按时间倒序取得最近 N 条，再反转成时间正序返回。这个排序来自当前实现，不是 `repeated` 自带的规则。

### 3.3 `MsgSearchReq`：按关键词搜索

| 字段 | 编号 | 类型 | presence | 作用 |
|---|---:|---|---|---|
| `request_id` | 1 | `string` | 隐式 | 请求追踪 ID |
| `user_id` | 2 | `optional string` | 显式 | 网关鉴权后补充的用户 ID |
| `session_id` | 3 | `optional string` | 显式 | Qt 提交的登录会话 ID |
| `chat_session_id` | 4 | `string` | 隐式 | 限定搜索的聊天会话 |
| `search_key` | 5 | `string` | 隐式 | 文本搜索关键词 |

课程实现只把文本消息内容写入 Elasticsearch，因此 `MsgSearch` 只搜索文本消息，不搜索图片、文件名或语音内容。

## 4. 三组响应与 RPC

三种响应具有相同字段形状，只是消息类型名称不同：

| 响应 | 字段 1 | 字段 2 | 字段 3 | 字段 4 |
|---|---|---|---|---|
| `GetHistoryMsgRsp` | `string request_id` | `bool success` | `string errmsg` | `repeated MessageInfo msg_list` |
| `GetRecentMsgRsp` | `string request_id` | `bool success` | `string errmsg` | `repeated MessageInfo msg_list` |
| `MsgSearchRsp` | `string request_id` | `bool success` | `string errmsg` | `repeated MessageInfo msg_list` |

对应的内部 brpc 接口为：

```proto
service MsgStorageService {
    rpc GetHistoryMsg(GetHistoryMsgReq) returns (GetHistoryMsgRsp);
    rpc GetRecentMsg(GetRecentMsgReq) returns (GetRecentMsgRsp);
    rpc MsgSearch(MsgSearchReq) returns (MsgSearchRsp);
}
```

从协议语义看，`success == true` 且 `msg_list` 为空可以合法表示“查询成功但没有匹配结果”，不能仅凭空列表判为失败。`repeated` 没有 presence，允许空列表和重复元素，并保留生产者给出的顺序；但 schema 没有规定历史查询、关键词搜索的排序语义。

课程固定实现还有一个必须警惕的区别：MySQL/Elasticsearch 封装会把部分查询异常折叠成空 `vector`，RPC 随后仍可能返回 `success == true` 和空列表。因此“成功空列表”是合法结果形状，却不能反过来证明后端真的正常；正式实现应保留“无结果”和“后端故障”的区别。

## 5. 写入链与查询链必须分开理解

### 写入链：没有 RPC

1. Qt 把 `NewMessageReq` 通过 HTTP 发给网关；
2. 网关鉴权后调用 `transmite.GetTransmitTarget`；
3. 转发服务生成完整 `MessageInfo`，调用 RabbitMQ `publish`；课程封装只检查本地调用返回值，没有 Publisher Confirm；
4. 网关立即返回发送结果并通过 WebSocket 通知在线目标；
5. 消息存储服务稍后消费 RabbitMQ 中的 `MessageInfo`：
   - 文本内容写入 Elasticsearch；
   - 图片、文件、语音内容上传文件服务并获得 `file_id`；
   - 公共元数据、文本内容或 `file_id` 写入 MySQL。

所以发送端看到成功时，持久化可能仍在进行，也可能随后失败。RabbitMQ 是写入入口，`MsgStorageService` 的三个 RPC 只是查询入口。

课程固定实现的可靠性边界也要单独记住：

- 消费封装在回调返回后无条件 ACK；解析、Elasticsearch、文件上传或 MySQL 写入中途失败时，回调只是返回，消息仍会被确认且不会自动重投；
- Elasticsearch/文件服务写入和 MySQL 插入之间没有跨资源事务或补偿，后一步失败可能留下“搜索可见但历史不可见”的文本，或没有 MySQL 引用的孤立文件；
- 写入实现中的局部变量 `file_size` 在部分消息类型路径上未初始化，最后仍会被写入记录，存在未定义行为；本项目后续实现不能复制这个缺陷。

这些是课程源码的当前行为，不是 Protobuf schema 的要求。本阶段只记录边界，不在协议任务中提前接入 RabbitMQ 或修复业务服务。

### 查询链：HTTP 到 brpc

```text
Qt 请求消息
→ HTTP POST 网关
→ 网关用 session_id 查询 Redis
→ 网关补充可信 user_id
→ MsgStorageService brpc Stub
→ MySQL 或 Elasticsearch 查询
→ 用户服务补 sender
→ 文件服务补二进制内容
→ repeated MessageInfo
→ 网关 HTTP 返回 Qt
```

从设计目的看，只有图片、文件和语音需要文件服务补二进制；但课程固定实现的 `GetHistoryMsg`/`GetRecentMsg` 只要查询结果非空就会调用文件服务，即使这一批全是文本、待查询的文件 ID 集合为空。后续实现时应区分设计职责和这一具体实现行为。

好友服务也是内部调用者：它直接调用 `GetRecentMsg(msg_count = 1)`，用结果补充会话列表中的 `prev_message`，而且不会设置 `session_id` 或 `user_id`。

## 6. 身份字段、鉴权和课程实现边界

| 调用边界 | `session_id` | `user_id` | 实际目的 |
|---|---|---|---|
| Qt → 网关 | Qt 设置 | Qt 不设置 | 用登录会话证明“我是谁” |
| 网关 → 消息存储服务 | 保留 | 网关从 Redis 补充 | 向内部服务传递可信身份 |
| 好友服务 → 消息存储服务 | 不设置 | 不设置 | 按课程调用方式，内部查询最近一条消息 |

optional 使同一请求类型可以跨这些边界复用，但它只描述字段是否出现在 wire 中，不表示请求已经授权。

课程固定提交中的 `MessageServiceImpl` 实际没有读取 `user_id/session_id`，也没有校验用户是否属于目标会话；brpc 入口同样没有强制服务间身份认证。因此 optional presence 不能把好友服务自动变成“可信调用者”。这是业务实现边界，不是修改 schema 的理由。

本项目进入业务实现前需要单独确定会话成员授权落在哪一层。若放在消息存储服务，还必须同时为好友服务这类不携带用户身份的内部调用设计服务身份或可信调用机制；这属于课程基线外的安全增强，不能在协议阶段擅自决定。

## 7. 三个查询分别依赖什么

| RPC | 主查询来源 | 额外依赖 | 当前结果特点 |
|---|---|---|---|
| `GetHistoryMsg` | MySQL 时间区间 | 用户服务、文件服务 | 时间闭区间；没有显式排序保证 |
| `GetRecentMsg` | MySQL 最近 N 条 | 用户服务、文件服务 | 当前实现返回时间正序；`cur_time` 未使用 |
| `MsgSearch` | Elasticsearch 文本索引 | 用户服务 | 只返回文本消息；排序由搜索实现决定 |

查询时返回的是完整 `MessageInfo`，所以不仅要找到消息元数据，还要补全发送者资料以及图片、文件、语音数据。合理的正式实现应在依赖失败或批量结果缺项时返回失败，而不是悄悄伪造一条不完整消息。

这不是课程固定实现已经保证的行为：批量用户/文件响应即使整体 `success == true`，缺少某个 key 时仍可能通过 `unordered_map::operator[]` 得到默认空对象并继续返回。后续测试要明确覆盖依赖失败和结果缺项。

## 8. Qt 初学者阅读指南

### 8.1 `.proto` 如何变成 Qt C++ 类型

老师 Qt 工程用：

```cmake
file(GLOB PB_FILES "./proto/*.proto")
qt_add_protobuf(ChatClient PROTO_FILES ${PB_FILES})
```

生成的 `message_storage.qpb.h` 提供 Qt 风格接口，例如 `setRequestId()`、`msgList()`、`serialize()` 和 `deserialize()`。服务端 Google Protobuf 则使用 `set_request_id()`、`msg_list()` 和 `SerializeAsString()`。API 写法不同，但字段编号和 wire type 对齐时可以交换同一份二进制。

Qt 没有创建 `MsgStorageService_Stub`。它只使用请求/响应消息发 HTTP；网关才创建 brpc Stub。

Qt 使用的三组 HTTP POST 路径是：

| 用途 | 请求/响应 | HTTP 路径 |
|---|---|---|
| 最近消息 | `GetRecentMsgReq` / `GetRecentMsgRsp` | `/service/message_storage/get_recent` |
| 时间区间历史 | `GetHistoryMsgReq` / `GetHistoryMsgRsp` | `/service/message_storage/get_history` |
| 关键词搜索 | `MsgSearchReq` / `MsgSearchRsp` | `/service/message_storage/search_history` |

### 8.2 最近消息的异步链

```text
MainWidget 发现当前会话尚未缓存
→ DataCenter::getRecentMessageListAsync
→ NetClient::getRecentMessageList
→ QNetworkAccessManager::post
→ 事件循环稍后触发 QNetworkReply::finished
→ 检查 QNetworkReply::error
→ 解析 GetRecentMsgRsp
→ 检查 rsp.success 和字段组合
→ DataCenter 更新 QHash<QString, QList<model::Message>> 缓存
→ emit getRecentMessageListDone
→ MainWidget 重新绘制消息列表
```

DataCenter 中“没有这个 key”表示尚未加载或本次加载失败；“有 key 但列表为空”表示已经成功加载，只是会话没有消息。这与 Protobuf 响应中的“成功 + 空 repeated”相互对应。课程 Qt 在网络错误或业务失败时会在 `resetRecentMessageList()` 之前返回，因此不会创建 key，也不会发出 `getRecentMessageListDone`。

### 8.3 历史搜索的异步链

历史窗口是 `QDialog`。`QDialog::exec()` 会阻塞打开它的那段调用代码，但同时运行一个嵌套 Qt 事件循环，所以网络事件、`QNetworkReply::finished` 和信号槽仍然能够执行。用户点击搜索按钮后：

- 关键词模式构造 `MsgSearchReq`，调用 `/service/message_storage/search_history`，期待 `MsgSearchRsp`；
- 时间模式构造 `GetHistoryMsgReq`，调用 `/service/message_storage/get_history`，期待 `GetHistoryMsgRsp`；
- 两者都在 `QNetworkReply::finished` 后先检查网络错误，再解析 Protobuf，最后检查业务 `success`；
- 成功时把 `msg_list` 转成 Qt 的 `QList<model::Message>`，写入 DataCenter 的搜索结果，再发出本地 `searchMessageDone` 信号刷新窗口；
- 当前失败路径只写日志，不发出 `searchMessageDone`，也不会刷新搜索结果界面。

`finished` 只表示网络请求已经进入终态，成功和失败都会触发；它不等于网络无错误，更不等于 Protobuf 一定解析成功或 `success == true`。Qt 当前代码还忽略了 `deserialize()` 的返回值，也没有良好的失败提示和并发搜索防乱序处理；这些属于未来 Qt 接入阶段，不在当前协议学习任务中修改。

## 9. Protobuf 能编码不等于业务合法

下面这些请求都可能成功序列化和解析，但仍应由业务层决定是否拒绝：

- 空 `request_id` 或空 `chat_session_id`；
- `start_time > over_time`；
- `msg_count <= 0` 或数量过大；
- 显式设置为空的 `session_id/user_id`；
- 空搜索词；
- 未加入会话的用户查询该会话历史；
- `success == false` 却携带非空 `msg_list`；
- `success == true` 却携带错误文本；
- repeated 中出现重复消息 ID；
- 把 `cur_time` 当成已实现分页功能。

Qt 异步请求至少要区分四层结果：

1. `QNetworkReply::finished` 已触发：请求进入终态，失败也会触发；
2. `reply->error() == QNetworkReply::NoError`：网络/HTTP 层没有被 Qt 报错；
3. Protobuf `deserialize()` 成功；课程代码目前忽略这个返回值；
4. 业务响应 `success == true`，并且字段组合合理。

截断的非空嵌套消息可能在第 3 层直接解析失败；合法 wire 但不合理的时间、数量、权限和响应组合应在第 4 层拒绝。

## 10. 后续契约测试应锁定什么

学习验收通过后，协议实现阶段至少需要考虑：

- 6 个消息、29 个字段、7 个 optional、3 个 repeated 和 3 个 RPC 的描述符契约；
- `base.proto` import 与三个响应的 `MessageInfo` 类型；
- optional 身份字段与 `cur_time` 的未设置、显式默认值和非默认值；
- success + 空列表、正常失败、完整嵌套消息列表的往返；
- repeated 的空列表、顺序和重复元素行为；
- Protobuf 可编码但业务非法的时间、数量、身份和响应组合；
- 含二进制消息的嵌套往返及截断载荷解析失败。

测试只能证明 wire 契约和生成 API 稳定，不能把未实现的分页、权限、数据库、搜索、文件下载或 RabbitMQ 持久化伪装成已经完成。

## 11. 理解题

1. 为什么 `MsgStorageService` 没有“保存消息”RPC？请从 `transmite`、RabbitMQ 和消息存储服务三者的关系说明真实写入路径，并解释为什么发送成功不等于持久化完成。
2. `GetHistoryMsg`、`GetRecentMsg` 和 `MsgSearch` 分别解决什么问题？为什么 `success == true` 且 `msg_list` 为空是合法结果？`cur_time` 在当前课程实现中又处于什么状态？
3. Qt、网关和好友服务分别如何设置 `session_id/user_id`？为什么 optional presence 既不能替代登录鉴权，也不能证明用户有权查看目标会话？
4. 从 Qt 初学者视角，分别说明关键词模式和时间模式使用的请求、响应及 HTTP 路径，再简述请求如何经过 DataCenter、NetClient、`QNetworkReply::finished` 和本地信号回到界面。`finished` 后还要依次检查哪三层结果？当前失败路径为什么不会刷新界面？

## 12. 学习验收门槛

实现前需要能够：

- 区分实时转发、异步持久化和历史查询三条职责；
- 准确说明 3 个 RPC、7 个 optional、3 个 repeated 及 `cur_time` 的真实状态；
- 解释 Qt → 网关的 HTTP 与网关 → 服务的 brpc 边界；
- 区分 `finished`、网络无错误、Protobuf 解析成功、业务成功以及成功空列表；
- 用 Qt 初学者语言复述异步查询与界面更新链。

完成上述理解题后，才创建独立功能分支并确定协议与契约测试实现范围。

## 13. 本轮只读核对记录

2026-08-06，Codex 对固定提交完成只读审计：

- 服务端与 Qt 主协议归一化后完全一致；
- 静态统计为 6 个消息、29 个字段、7 个 optional、3 个 repeated、0 个 map、3 个 RPC；
- 三个 Qt HTTP 路径、三个网关 brpc 调用和好友服务内部调用均已定位；
- RabbitMQ 写入链、MySQL/Elasticsearch/文件服务存储职责和用户服务补全链均已核对；
- `cur_time` 仅有协议声明，固定提交中没有实际使用；
- 未修改协议、CMake、测试、业务代码或 Qt 工程，未安装依赖，未读取或修改 `myrealize.md`。

## 14. 用户学习验收记录

2026-08-06，用户完成理解题并在纠正后准确说明：

- RabbitMQ 的消费者是消息存储服务，不是数据库或文件服务；
- 文本正文写入 Elasticsearch 和 MySQL；图片、文件、语音二进制写入文件服务，其引用和元数据写入 MySQL；
- `GetRecentMsg` 当前查询会话最近 N 条并最终按时间正序返回，`cur_time` 未使用，不能解释成已经支持分页；
- Qt 只提交 `session_id`，网关通过 Redis 补可信 `user_id`，好友服务内部调用两者都不设置；optional presence 不等于鉴权或会话成员授权；
- Qt 历史搜索能够区分 `finished`、网络无错误、Protobuf 反序列化成功和业务成功四层结果。

学习验收通过，允许进入独立 `feature/message-proto` 协议实现分支；仍不实现消息存储服务或接入正式数据组件。

## 15. 协议初版实现记录

2026-08-06，Codex 在 `feature/message-proto`（基线 `master@e23fedd`）完成初版：

- 新增 `proto/rpc/message.proto`，有效 schema 与老师服务端固定提交完全一致；
- 新增 `im_rpc_message_proto` / `im::rpc_message_proto`，显式依赖公共 `base.proto` 并使用 Protobuf 3.12.4 optional 实验开关；
- 把 `tests/message_proto_contract_test.cpp` 接入 `im_proto_tests`，新增 7 项测试；
- 覆盖 3 个 RPC、6 个消息、29 个字段、7 个 optional、3 个 repeated、三类请求、成功空列表、完整成功/失败响应、含零字节二进制与重复项、业务非法组合及截断解析失败；
- 服务端 schema/CMake、测试编译与覆盖、Qt/wire 边界三路独立静态复审均无阻塞问题；
- 归一化 schema 长度均为 1023 且内容完全一致，7 个 TEST 与 7 条简体中文函数尾注释一一对应。

Windows 当前缺少 CMake、Ninja、protoc 和生成头文件，因此尚未配置、编译或运行 CTest。预计完整测试数为 73，只能在 Ubuntu 22.04 正式运行后确认。本初版不包含 brpc 服务、数据库、Elasticsearch、RabbitMQ、文件服务、网关或 Qt 接入。

## 16. 用户代码阅读验收记录

2026-08-06，用户完成协议初版阅读并能够说明：

- 两个 `--proto_path` 分别用于定位 `rpc/message.proto` 和它导入的顶层 `base.proto`；
- `add_dependencies` 保证公共生成头先产生，`target_link_libraries` 提供公共协议和 Protobuf 运行库链接；
- 普通 `msg_count = 0` 没有 presence，而 optional `cur_time = 0` 可通过 `has_cur_time()` 区分显式设置；
- `success == true` 且空列表表示查询成功但没有结果，`repeated` 保留生产者插入顺序和重复项，却不定义数据库查询排序；
- 反向时间等合法 wire 组合由业务层校验，截断载荷由 Protobuf 解析器拒绝。

代码阅读验收通过；随后完成的 Ubuntu 22.04 正式结果见第 17 节。

## 17. Ubuntu Linux 正式验收记录

2026-08-06，用户在 `feature/message-proto@1487057` 执行正式验证：

- `bash -n scripts/linux/verify_project_brpc.sh` 通过；
- `IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh` 完成干净配置、完整编译与 CTest；
- CTest 73/73 通过，0 个失败，总测试时间 0.70 秒；
- 验证脚本退出码为 `0`；
- `brpc` 与 `config` 标签各包含 8 项测试；
- 最终 `git status --short --branch` 显示功能分支与 `origin/feature/message-proto` 同步且无工作区改动。

新增 7 项消息存储协议测试与此前 66 项回归全部通过。该结果只关闭协议、生成和契约测试阶段，不表示消息存储服务、RabbitMQ、数据库、Elasticsearch、文件服务、网关或 Qt 已实现。

验收记录提交为 `888629e`，已通过 `git merge --ff-only feature/message-proto` 纳入 `master`；未创建合并提交，也未改写历史。
