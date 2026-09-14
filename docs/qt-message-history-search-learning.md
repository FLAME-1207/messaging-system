# Qt-12 历史消息与关键词搜索学习说明

## 1. 本阶段到底做什么

Qt-12 在 Qt-11 已经完成的“最近消息 + 实时通知 + 文字发送”旁边增加一条独立查询链：用户为当前会话选择时间范围，或输入关键词，客户端向消息存储服务查询并在独立结果窗口中展示结果。

这一阶段只做：

- 当前会话的时间范围历史查询；
- 当前会话的文字关键词搜索；
- 独立的查询状态、结果模型和结果窗口；
- 成功、空结果、失败、非法输入、迟到响应和较大结果集测试。

这一阶段明确不做：

- 不新增服务器分页、游标、总数或排序协议；
- 不新增离线数据库或本地历史缓存；
- 不下载、预览或保存图片、文件、语音正文；
- 不把查询结果并入 Qt-11 的实时消息集合；
- 不顺带修改消息服务的会话成员授权边界。

审计基线：当前项目 `master@6669321`；课程仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。

## 2. 先建立三个核心概念

### 2.1 查询结果不是实时会话状态

Qt-11 的 `MessageController` 保存最近消息、实时通知覆盖层、发送同步状态和未读联动。历史查询却是一次带条件的快照：同一条消息可能因时间范围或关键词不同而出现或消失。

因此 Qt-12 需要独立的 `MessageHistoryController` 和结果模型。历史窗口收到结果时，只更新自己的快照；不能调用 `MessageController::applyNotification()`，也不能替换实时消息列表。这样关闭历史窗口后，主会话仍保持原来的最近消息、草稿、滚动位置和未读状态。

### 2.2 异步完成必须识别“这是哪一次查询”

用户可能先搜索“旧词”，马上又搜索“新词”。即使新请求先完成，旧请求也可能稍后到达。如果回调只写一个共享列表，旧结果会覆盖新结果。

本阶段应为每次提交增加递增修订号，并同时记录窗口绑定的账号、会话和查询条件。回调只有在这些身份仍与当前请求一致时才能落地。关闭窗口、切换账号或重新查询都会使旧回调失效。这是“最后一次查询生效”，不是取消网络请求。

### 2.3 协议没有分页，就不能在客户端假装有完整分页

`GetHistoryMsgReq` 只有 `start_time` 与 `over_time`；`MsgSearchReq` 只有 `search_key`。两者都没有 `limit`、`cursor`、`offset` 或 `total`。

时间范围查询会把闭区间中的全部消息装进一个响应。关键词查询的 Elasticsearch 请求没有显式 `size` 和 `sort`，当前实际表现是 Elasticsearch 默认数量上限与相关性顺序。客户端只能如实展示本次响应，不能声称已经拿到全部关键词命中，也不能显示虚假的总页数。

## 3. 课程固定实现：事实与不足

课程客户端的调用链是：

```text
MessageEditArea 的历史按钮
  -> HistoryMessageWidget::exec()
  -> 关键词模式：DataCenter::searchMessage(...)
     时间模式：DataCenter::getHistoryMessage(...)
  -> NetClient POST Protobuf
  -> 两种响应都写入 DataCenter 的同一个 searchMessageResult
  -> 同一个信号触发 HistoryMessageWidget 刷新列表
```

课程实现的明确事实：

- 历史窗口是固定 `600 x 600` 的模态 `QDialog`；当前会话 ID 为空时不打开。
- 默认关键词模式；关键词为空时直接返回，不发请求。
- 时间控件格式是 `yyyy-MM-dd hh:mm`；课程客户端拒绝 `开始时间 >= 结束时间`。
- 关键词请求发送到 `/service/message_storage/search_history`；时间请求发送到 `/service/message_storage/get_history`。
- 两种查询共用一个结果指针和一个完成信号，响应顺序即显示顺序。
- 课程结果项支持文字、图片、文件、语音，并会为附件继续请求文件服务。

不能直接照搬的地方：

- 网络、反序列化或业务失败只写日志，没有给窗口独立失败状态；旧结果可能仍留在界面上。
- 空结果只是空白列表，没有“没有找到消息”的明确反馈。
- 两种查询共用结果容器，没有请求修订号；迟到响应可能覆盖新结果。
- `Qt::UniqueConnection` 只能避免重复连接，不能识别响应属于哪次查询。
- 窗口直接依赖全局当前会话 ID，缺少“打开时绑定哪个会话”的稳定边界。
- 附件下载已经跨入 Qt-13/Qt-14，不属于本阶段。

课程源文件可对照：[historymessagewidget.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/historymessagewidget.cpp)、[datacenter.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/model/datacenter.cpp)、[NetClient.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/network/NetClient.cpp)。

## 4. 当前项目：从 Qt 到存储的真实链路

### 4.1 公共协议

`client/qt/proto/message_storage.proto` 已生成以下 Qt 协议：

```text
GetHistoryMsgReq
  request_id + chat_session_id + start_time + over_time
  + optional user_id + optional session_id

MsgSearchReq
  request_id + optional user_id + optional session_id
  + chat_session_id + search_key
```

响应都是 `request_id + success + errmsg + repeated MessageInfo msg_list`。Qt-12 无须修改公共 Protobuf。

### 4.2 网关身份与转发

```text
Qt ProtobufHttpClient
  -> POST /service/message_storage/get_history
     或 /service/message_storage/search_history
  -> GatewayHttpProcessor::Forward<true>
  -> Redis 用 session_id 解析可信 user_id
  -> 覆盖请求中的 user_id
  -> brpc MsgStorageService::GetHistoryMsg / MsgSearch
```

两条路由均要求登录。客户端不能自行相信或填写 `user_id`，只传内存中的 `session_id`；网关负责注入可信身份。

但当前消息存储 RPC 并不读取该身份，也不验证请求者是否属于目标会话。Qt 客户端只允许从本地已加载的会话进入查询，可以减少误用，却不能替代服务端授权。这个既有“网关 2B/成员授权”问题继续保留，不在 Qt-12 偷改服务器语义。

### 4.3 时间范围查询

```text
GetHistoryMsg
  -> MessageRepository::LoadHistory(chat_session_id, start, over)
  -> MySQL message 表
  -> create_time >= start AND create_time <= over
  -> create_time ASC, message_id ASC
  -> 批量补发送者资料与附件内容
  -> repeated MessageInfo
```

当前服务器允许 `start_time == over_time`，仅拒绝负数或 `over_time < start_time`。查询是秒级时间戳闭区间，结果按时间和消息 ID 稳定升序，无条数上限。历史响应可能包含文字、图片、文件和语音四类消息。

### 4.4 关键词查询

```text
MsgSearch
  -> MessageIndex::Search(key, chat_session_id)
  -> Elasticsearch：chat_session_id term + content match
  -> 按 ES 返回顺序解析命中
  -> 批量补发送者资料
  -> repeated MessageInfo
```

只有文字消息写入消息索引，因此关键词搜索只会返回文字。当前查询体没有显式 `sort` 或 `size`，客户端应保留服务器返回顺序，不应擅自改成时间顺序。当前协议也没有相关性分数和总命中数。

### 4.5 Qt-11 可复用与必须隔离的部分

可以复用：

- `MessageService` / `MessageApi` 的异步 API 分层；
- `mapMessageInfo()` 的严格消息字段映射；
- `ChatMessage`、`previewText()` 和 `MessageItemDelegate` 的展示语义；
- `ProtobufHttpClient` 已有的请求 ID、超时、反序列化和业务失败检查。

必须隔离：

- `MessageController` 的最近消息、通知覆盖层、发送同步和未读状态；
- `MessageListModel` 在主会话中的当前列表；
- 主界面的草稿、滚动和选中会话状态。

## 5. 建议实现结构

```text
SessionPage 当前会话“查找消息”入口
  -> MessageHistoryDialog（窗口绑定 session_id + 会话 ID + 会话标题）
     -> MessageHistoryController
        -> MessageService::fetchHistory / searchMessages
           -> MessageApi
              -> ProtobufHttpClient
     <- Idle / Loading / Ready / Empty / Failed
     <- 独立 MessageHistoryListModel
```

建议职责如下：

1. `MessageService` 增加时间查询和关键词查询结果类型及回调，不把它们伪装成“最近消息”。
2. `MessageApi` 共用严格消息列表映射，拒绝空 ID、重复消息 ID、跨会话消息和畸形 `MessageInfo`。
3. `MessageHistoryController` 保存窗口绑定身份、查询模式、输入、状态、结果和请求修订号；只接受仍匹配的最后一次回调。
4. `MessageHistoryListModel` 只承载当前查询快照，不引用实时 `MessageController`。
5. `MessageHistoryDialog` 切换关键词/时间表单，显式展示加载、空结果、失败和重试；较大结果使用 `QListView` 的虚拟化绘制，不一次创建大量子控件。
6. 非文字历史结果只显示 `[图片]`、`[文件]`、`[语音]` 占位及发送者/时间，不下载附件。

## 6. 时间、排序和状态边界

### 6.1 时间转换

- `QDateTimeEdit` 使用本机本地时间，只展示并选择到自然小时。
- 开始小时规范化为该小时的 `HH:00:00`，结束小时规范化为该小时的 `HH:59:59`，再用 `QDateTime::toSecsSinceEpoch()` 转成协议要求的秒级时间戳。
- 默认范围为包含当前小时在内的最近 24 个自然小时。
- 时间查询仍是闭区间；开始小时不得晚于结束小时。起止为同一小时是合法的一小时范围，不再把它当成相等时间点。
- 服务器返回的秒级时间继续交给现有消息展示格式化，不在客户端改写时区含义。

### 6.2 排序

- 时间查询：保留服务器的时间升序结果，并严格拒绝响应中的重复或跨会话数据。
- 关键词搜索：保留 Elasticsearch 返回顺序，因为那是相关性顺序；不要调用 Qt-11 的按时间排序函数。
- 同一窗口切换模式或发起新查询时，旧结果立即清空并进入 Loading，避免把旧列表误认成新条件结果。

### 6.3 状态

| 状态 | 界面含义 |
|---|---|
| `Idle` | 尚未提交合法条件，展示输入提示 |
| `Loading` | 当前请求进行中，查询按钮禁用或标记正在查询 |
| `Ready` | 响应成功且至少有一条结果 |
| `Empty` | 响应成功但结果为空，明确显示“没有找到消息” |
| `Failed` | 网络、超时、PB、业务或严格映射失败，显示原因并允许原条件重试 |

窗口关闭、账号切换、会话失效或新查询都会递增请求修订号。迟到回调只被丢弃，不能恢复窗口或污染新结果。

## 7. 已知风险与诚实边界

1. **成员授权缺口**：当前后端未检查调用用户属于目标会话；这是服务端安全边界，Qt-12 不会把客户端限制描述成安全修复。
2. **时间历史无上限**：过大区间可能产生大响应、附件批量读取和界面等待；没有协议分页前只能提示合理缩小范围并测试模型承载能力。
3. **关键词结果不完整**：ES 查询未声明 `size`，现状通常只返回默认前若干命中；客户端不能写“共 N 条全部结果”。
4. **索引最终一致性**：RabbitMQ 消费与 Elasticsearch 刷新存在延迟，刚发送的文字可能稍后才能被关键词搜索命中。
5. **富媒体边界**：时间历史会返回附件正文，但 Qt-12 只显示类型占位；下载、预览和保存留给 Qt-13/Qt-14。
6. **无服务端取消**：新查询只能使旧回调失效，不能停止已经发出的 HTTP 请求。

## 8. 实际修改范围

原路线图的 `400～550` 行低估了独立状态机、严格响应映射、窗口和失败/乱序测试。实现完成后的实际规模为：

- 手写生产代码约 `720` 行；
- 测试代码约 `470` 行；
- 不修改服务器、公共协议与 Linux CMake；
- 新增控制器和 UI 两个测试程序，并扩展 API、消息模型和既有 UI 测试，Windows 测试程序由 25 个增加到 27 个。

Windows 已完成全新配置、完整 Release 构建和 CTest 27/27；服务器与公共协议未改，Linux 维持已验证的 241/241 基线。云端真实时间查询、关键词搜索和空结果也已通过；非文字占位因云端无样本由自动测试覆盖。

## 9. 已确认的实现选择

### 1. 结果窗口交互

- **1A（已确认）**：独立非模态窗口，打开时绑定当前会话；查询期间主聊天仍可使用，重复点击只激活已有窗口。
- **1B**：课程式模态窗口，关闭前不能操作主聊天；实现更简单，但会阻塞实时聊天操作。

### 2. 时间输入规则

- **2A（已确认并细化为小时级）**：默认最近 24 个自然小时；界面选择开始小时和结束小时，分别转换为 `HH:00:00` 与 `HH:59:59` 后按秒级闭区间请求。开始小时晚于结束小时才拦截，同一小时表示完整一小时。
- **2B**：允许起止相等，按服务器能力查询同一秒；与分钟精度编辑器不匹配，通常会得到难以理解的空结果。

### 3. 结果忠实度

- **3A（已确认）**：时间结果保持服务器时间升序并显示非文字占位；关键词结果保持服务器相关性顺序；展示响应中的全部条目，不伪造分页或“全部命中”。
- **3B**：客户端统一改成时间升序且只显示文字；界面更一致，但会改变关键词相关性，也会让时间历史缺少非文字记录。

用户于 2026-09-13 确认 `1A + 2A（小时级细化）+ 3A`。本阶段据此冻结范围并进入功能分支。

## 10. 实际验收结果

- 云端基础组件与六个业务服务均处于可用状态，Windows 本地 HTTP 9000 与 WebSocket 9001 隧道连通。
- 真实关键词“测试”和“hello”分别命中已有文字消息；搜索不存在的数字关键词时进入 `Empty` 并显示“没有找到消息”。
- 自然小时范围查询真实返回两条有序消息，证明小时输入到秒级闭区间的转换链路可用。
- 首次登录后的会话快照曾短暂失败，手动刷新后恢复权威会话与最近消息，验证了主会话可恢复路径且历史窗口未污染实时列表。
- 云端没有现存图片、文件或语音消息，因此没有声称完成非文字真实样本验收；三类占位展示、非文字时间历史映射和关键词非文字拒绝由 Windows 自动测试覆盖。
- 实现提交为 `27734e9`；Windows Qt 6.8.3 + MSVC 19.44 全新 Release 构建、27/27 CTest、9 份协议生成、27 个测试程序和客户端 EXE 门禁全部通过。
