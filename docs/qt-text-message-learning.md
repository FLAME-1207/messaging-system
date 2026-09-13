# Qt-11 文字消息实时闭环学习说明

## 1. 阶段目标与审计结论

Qt-11 在 Qt-10 已完成的稳定会话目录上加入文字消息发送、最近消息展示、实时新消息、未读数和会话置顶。本阶段只处理 `STRING` 文字消息；历史区间、关键词搜索、图片、文件和语音继续留在 Qt-12～Qt-14。

2026-09-12 已完成课程固定提交与当前全链路的只读审计，尚未创建功能分支，也没有修改消息生产代码。最重要的结论是：

- 当前公开 `NewMessageRsp` 只返回成功或失败，不含服务端生成的 `message_id`、时间戳和发送者资料；
- 网关会主动排除发送者，不向发送端回推自己的 `CHAT_MESSAGE_NOTIFY`；
- 转发成功只表示消息已被 RabbitMQ 客户端接受，消息存储服务仍需异步消费并写入 Elasticsearch/MySQL；
- 因此发送端不能把本地生成的 ID 和时间当成服务端权威消息，也不能假设 HTTP 成功后立刻查询就一定可见。

Qt-11 必须显式处理“已提交但尚未可查询”的短暂状态，并把通知、最近消息快照和重复事件合并成同一个稳定消息集合。

## 2. 固定基线

### 2.1 课程基线

- 课程仓库固定提交：`0238559de87edc8abf2206df2144abecde98c8b3`（`全部代码完成`）。
- 本次只读核对 `Message`、`DataCenter`、`NetClient`、`MainWidget`、`MessageEditArea`、`MessageShowArea` 和 `SessionFriendArea`。
- 课程源码只用于个人学习和行为核对，不复制完整实现，也不把课程仓库设置为本项目 `origin`。

### 2.2 当前项目基线

- 当前 Git 基线：`master@bb8710a`，与 `origin/master` 同步。
- Qt-10：Windows Qt 6.8.3 + MSVC 19.44，CTest 20/20；三账号云端会话、群聊、通知与离线恢复已通过。
- 服务端：Ubuntu 正式稳定基线 CTest 241/241。
- Qt-10 已建立 `SessionService -> SessionApi -> SessionController -> ChatSessionListModel/SessionPage` 分层，以及按稳定会话 ID 合并通知和 HTTP 快照的状态模型。

## 3. 老师实现事实

以下内容只描述固定课程提交的真实行为，不代表本项目直接采用：

1. `DataCenter` 以 `QHash<chat_session_id, QList<Message>>` 缓存最近消息；首次选择会话时请求固定 50 条，缓存存在后不再自动刷新。
2. `NetClient::sendMessage` 调用 `/service/message_transmit/new_message`；响应成功后只发出本地信号，不从响应取得权威 `MessageInfo`。
3. `MessageEditArea::sendTextMessage` 在网络结果返回前清空编辑框；成功后用本地 UUID、当前时间和本人资料构造消息，立即追加到缓存和界面。
4. 收到 `CHAT_MESSAGE_NOTIFY` 时，若对应会话缓存尚未加载，先拉取最近消息，再把列表最后一项当作新消息；缓存已加载时直接尾插通知消息。
5. 当前会话的新消息直接追加并滚动到底；非当前会话增加本地未读数；两者都会更新会话摘要。
6. 会话行用文字前缀显示 `[未读N条]`，点击会话后立即把未读清零；未读数写入本地 JSON。
7. 消息展示区直接创建 QWidget 消息气泡并用 `paintEvent` 计算尺寸；滚动到底通过 500 ms 定时器等待布局完成。

这些做法清楚展示了课程业务链，但把网络、全局缓存和具体控件强耦合，并存在失败丢草稿、本地伪造权威消息、重复通知重复追加、快照覆盖在途通知、相同秒级时间不稳定排序等问题。

## 4. 当前项目事实

### 4.1 Qt-10 客户端边界

- `ChatSessionSummary` 当前包含会话 ID、名称、类型、单聊对端、头像和最新消息摘要，尚无未读数与最新活动时间。
- `SessionController` 用账号代际、请求版本和通知增量保护会话快照；选择以稳定会话 ID 保存，不持有易失效的模型索引。
- `SessionPage` 当前右侧是成员详情区；Qt-11 可在不重做个人侧栏和顶层“会话/好友”导航的前提下，将详情区演进为聊天工作区。
- `RealtimeController` 只在 WebSocket 鉴权成功后转交原始业务帧；好友和会话路由器各自只消费所属通知，其他合法业务类型静默跳过。

### 4.2 公共协议与网关

- `NewMessageReq` 携带登录 Session、会话 ID 和 `MessageContent`；网关会用 Session 解析出的可信用户 ID 覆盖客户端身份。
- `NewMessageRsp` 只有 `request_id/success/errmsg`，没有完整消息。
- `GetRecentMsgReq` 支持 `msg_count` 1～100；当前服务端忽略预留的 `cur_time`，返回稳定正序的最近消息。
- `NotifyNewMessage` 携带完整 `MessageInfo`；`message_id` 是消息去重的唯一权威键。
- 网关从内部 `GetTransmitTargetRsp` 取得完整消息和目标列表，向去重后的在线目标尽力发送通知，但明确跳过发送者。

### 4.3 转发、RabbitMQ 与存储

文字发送链路为：

```text
Qt 编辑区
  -> HTTP NewMessageReq
  -> 网关校验 Session 并注入 user_id
  -> 消息转发服务生成 message_id / timestamp / sender
  -> RabbitMQ 发布成功
  -> 网关向其他在线成员发送 CHAT_MESSAGE_NOTIFY
  -> 消息存储服务异步消费
  -> Elasticsearch 文字索引
  -> MySQL 权威记录
```

选择会话或发送后校准链路为：

```text
Qt MessageApi -> HTTP GetRecentMsg -> 网关 -> 消息存储服务 -> MySQL/用户服务 -> 完整 MessageInfo 列表
```

当前 `1B + 2B` 服务端语义还意味着：

- RabbitMQ 本地发布被接受即可返回发送成功，未启用 Publisher Confirm；
- 消费回调正常返回即 ACK，解析或存储失败不重试；
- 网关与消息服务尚未再次校验“当前用户是否属于目标会话”，Qt 只能限制正常界面入口，不能把客户端限制当作服务端授权。

上述可靠性和服务端会话授权属于已知后续增强，不在 Qt-11 偷改课程架构。

## 5. 不能直接照搬的风险

### 5.1 发送端没有权威消息回执

课程客户端在 HTTP 成功后本地生成消息 ID 和时间。该对象无法与 MySQL 中的服务端消息一一对应；刷新快照后可能重复、跳变或错误覆盖。Qt-11 必须区分“发送请求成功”和“权威消息已经可查询”。

### 5.2 存储可见性存在短暂延迟

发送成功后立即请求 `GetRecentMsg` 可能仍得到旧快照。若只请求一次，发送者会看到成功提示却看不到消息；若无限轮询，会制造请求风暴。需要有界重试、明确状态和手动刷新兜底。

### 5.3 通知与快照会乱序

最近消息请求发出后可能先收到新消息通知。快照返回时若直接替换缓存，会抹掉请求发出后的通知；反过来，快照已经包含同一消息时再追加通知会重复显示和重复计未读。

### 5.4 会话列表和消息列表必须原子联动

新消息会同时改变消息集合、会话摘要、未读数和会话顺序。四处分别修改容易出现“消息已显示但摘要没更新”或“重复通知多加一次未读”。应由消息控制器先完成幂等接纳，再产生一次会话活动事件。

### 5.5 未知会话和暂不支持的消息类型

消息通知可能早于新会话通知或会话快照。此时只有 `chat_session_id`，没有足够信息创建完整会话行；应暂存消息并触发会话刷新。图片、文件和语音通知不能被当成坏 Protobuf，也不能提前加载媒体正文；本阶段只保留类型占位摘要，不渲染富媒体内容。

## 6. 推荐分层

### 6.1 消息领域与 API

新增独立消息域，不把网络请求继续塞入 `SessionController`：

- `MessageService`：定义最近消息和文字发送的异步接口。
- `MessageApi`：组装 Qt Protobuf 请求，调用现有两条网关路径，校验响应和 `MessageInfo` 字段。
- `ChatMessage`：保存权威消息 ID、会话 ID、时间戳、发送者、消息类型和文字正文；不使用界面对象。
- `MessageProtoMapper`：严格校验 `message_type` 与 oneof，一处完成 Qt Protobuf 到领域对象的映射。

### 6.2 消息状态控制器

`MessageController` 按会话维护：

- `Idle/Loading/Ready/Failed` 最近消息状态；
- 消息 ID 去重集合和稳定正序列表；
- 请求发出时的事件修订号、请求版本和账号代际；
- 未读数与当前选中会话；
- 每会话发送状态和最近一次发送反馈；
- 通知早于会话目录时的孤儿消息缓冲。

所有异步回调都核对账号代际和请求版本。注销、Session 失效或切换账号后，旧 HTTP 响应和旧通知不得污染新账号。

### 6.3 通知路由

新增 `MessageNotificationRouter` 与现有好友、会话路由器并列监听原始业务帧：

- 只消费 `CHAT_MESSAGE_NOTIFY`；
- 严格核对枚举、oneof、完整 `MessageInfo` 和会话 ID；
- 按 `message_id` 幂等接纳，重复通知不重复显示、不重复增加未读；
- 非文字类型只更新类型占位摘要，不进入文字消息展示；
- 协议错误只报告拒绝，不主动断开已经鉴权的 WebSocket。

### 6.4 视图模型与页面

- `MessageListModel` 只暴露消息角色，`MessageItemDelegate` 负责左右气泡、头像、昵称、时间、换行和尺寸计算；不为每条消息创建整套 QWidget。
- `ChatSessionListModel` 增加未读角色，使用自定义 delegate 绘制名称、摘要、未读徽标和选中态。
- `SessionPage` 保留左侧会话列表；右侧改为会话头、消息列表、状态/重试入口和多行文字编辑区。成员详情通过头部入口查看，避免长期占用消息空间。
- 发送快捷键建议固定为 `Enter` 发送、`Shift+Enter` 换行，同时保留明确的“发送”按钮；空白消息不提交。
- 滚动只在首次加载、用户原本位于底部或本人成功同步消息时到底；用户正在阅读上方内容时不强行抢走位置。

## 7. 快照、通知和会话活动的合并规则

1. `message_id` 是唯一去重键；排序键为 `(timestamp, message_id)`，解决同一秒多条消息的稳定顺序。
2. 最近消息请求发出时记录当前事件修订号。响应成功后以权威快照为基底，再合并请求发出后收到且快照未包含的通知。
3. 重复通知、重复快照和手动刷新都走同一 upsert 入口；只有首次接纳的消息才能增加未读或触发会话置顶。
4. 当前会话的有效新消息不增加未读；非当前会话首次接纳后未读加一并置顶。
5. 选中会话后发起最近 50 条加载；加载失败保留原缓存、未读与重试入口，不把失败误显示为空会话。
6. 新消息先于会话目录到达时，按会话 ID 暂存并请求会话刷新；会话出现后再一次性合并，仍按消息 ID 去重。
7. `SessionController` 提供单一“应用消息活动”入口，负责更新摘要、最新活动时间、未读数和稳定 ID 选中后的置顶；消息控制器不直接操作 QListView。

## 8. 真实代码预算与内部实现顺序

原路线估计 500～650 行，只能覆盖简单 HTTP 请求和静态消息列表，无法包含通知/快照乱序、存储延迟、消息与会话跨模型更新、未读、delegate 和可测试状态机。Qt-11 仍保持一个完整阶段，建议修正为 **1,400～1,900 行手写生产代码**，测试、文档和自动生成代码不计入。

内部按依赖顺序推进：

1. `MessageService/MessageApi` 与严格协议映射；
2. `MessageController` 的账号代际、每会话快照、发送和未读状态；
3. `MessageNotificationRouter` 与快照增量合并；
4. 会话活动入口、会话排序和未读角色；
5. 消息列表模型、两个 delegate、聊天工作区与编辑区；
6. 自动测试、Windows 全新构建、运行库部署和云端多账号验收。

若选择修改公共发送响应，服务端协议、网关与 Linux 测试会额外增加，不计入上述纯 Qt 预算。

## 9. 最小自动测试计划

1. **API 契约**：最近消息成功/空结果/业务失败、50 条上限、字段缺失、文字类型与 oneof 错配；文字发送成功、业务失败、网络失败和请求 ID 对应。
2. **消息状态**：首次加载、失败重试、旧请求作废、跨账号清空、重复消息 ID、同秒排序、刷新保留在途通知。
3. **发送一致性**：空白拒绝、重复点击、失败保留草稿、成功后的存储延迟、有界重试成功与超时兜底。
4. **通知与未读**：当前/非当前会话、重复通知、通知先于快照、通知已包含于快照、未知会话、暂不支持的消息类型。
5. **跨模型更新**：摘要更新、首次活动置顶、重复事件不再次置顶或计数、置顶后仍按会话 ID 保持当前选择。
6. **界面**：左右文字气泡、长文本换行、空态/失败/重试、未读徽标、滚动保持、发送 busy、深色系统调色板下文字和边框可见。

预计新增 `message_api_test`、`message_controller_test`、`message_notification_router_test`、`message_model_test` 和 `message_ui_test` 五个测试程序，Windows 基线目标由 CTest 20/20 增至 25/25。服务端与公共协议不变时沿用 Ubuntu 241/241；若选择协议扩展则必须重新执行 Linux 全量门槛。

## 10. 云端验收设计

1. 双客户端打开同一单聊，A 发送文字，B 在线实时收到；B 回复后 A 实时收到。
2. 发送失败时编辑内容仍在，恢复服务后能显式重试；连续点击不会生成意外重复消息。
3. B 停留在其他会话，A 向目标会话发送；B 的目标会话未读加一、摘要更新并置顶，打开并成功显示最近消息后清零。
4. 重放同一个通知帧，消息、未读和会话活动只应用一次。
5. 人为制造消息存储延迟，发送端先显示提交状态，随后通过有界校准看到权威消息；超时后仍保留手动刷新入口。
6. 三账号群聊互发文字，当前会话和非当前会话行为一致；重启客户端后由最近消息快照恢复，不依赖离线 WebSocket 补发。

验收记录不保存密码、Session、验证码或完整私人消息正文。

## 11. 明确不做

- 不实现历史时间范围、关键词搜索、分页或本地离线数据库。
- 不上传、下载、预览或保存图片、文件和语音，不引入 Qt Multimedia。
- 不实现消息撤回、编辑、引用、表情、已读回执、跨设备未读同步或系统托盘提醒。
- 不把客户端会话目录校验当作服务端成员授权，不在本阶段顺带重做消息服务可靠性。
- 不读取或编辑受保护的 `improve.md` 和 `myrealize.md`。

## 12. 实现前需确认的三项选择

### 选择 1：发送成功后何时显示本人消息

- **1A（推荐）**：保持公开协议不变。HTTP 成功后显示“已提交，正在同步”，按短间隔有界刷新最近消息；只在取得服务端权威 `MessageInfo` 后显示正式气泡。超时则显示“已提交，等待同步”并保留手动刷新。最一致，但存储较慢时气泡会延后出现。
- **1B**：保持公开协议不变，立即显示带“同步中”标记的本地临时气泡，再按发送顺序、发送者、正文和时间窗口与权威快照对账。体验更即时，但快速发送相同正文时只能做启发式匹配。
- **1C**：扩展公共 `NewMessageRsp`，由网关把内部完整 `MessageInfo` 返回发送端。语义最干净，但会扩大到公共协议、网关、服务端测试与 Linux 全量验收，偏离本阶段纯 Qt 范围。

### 选择 2：何时清除未读

- **2A（推荐）**：用户选中会话后，最近消息已成功加载并交付界面时清零；加载失败仍保留未读，避免“点开但什么也没看到”却丢失提醒。
- **2B（课程行为）**：点击会话时立即清零。反馈更快、实现更短，但请求失败时提醒已经消失。

### 选择 3：发送并发

- **3A（推荐）**：每个会话同一时刻只允许一个文字发送请求，发送期间禁用该会话发送入口；失败保留草稿。状态和存储校准更清楚，也能防止双击重复。
- **3B**：允许同一会话多个发送请求并发，每条维护独立请求和本地状态。连续发送更快，但结果乱序、相同正文对账和错误提示复杂度明显增加。

## 已确认语义

用户于 2026-09-12 确认 **`1A + 2A + 3A`**：不修改服务端协议，只展示权威消息；未读在最近消息成功加载并真正交付界面后清零；同一会话串行发送且失败保留草稿。Qt-11 在 `feature/qt-text-message` 分支实施。

## 实现结果

- `MessageApi` 使用既有 `ProtobufHttpClient` 接入 `/service/message_storage/get_recent` 与 `/service/message_transmit/new_message`，最近消息固定请求 50 条，严格拒绝重复 ID、跨会话数据和类型/oneof 错配。
- `MessageController` 以账号代际、每会话请求版本和通知事件版本处理迟到回调与快照竞态；消息按 `(timestamp, message_id)` 稳定排序，非文字消息只贡献摘要。
- 发送端不构造临时 `MessageInfo`。HTTP 成功后按 `0/250/750/1500 ms` 有界查询；只有快照出现基线外、本人发送且正文一致的服务器消息时才形成正式气泡。
- 会话控制器是摘要、未读和置顶的唯一写入口；消息页把成功快照写入模型后调用可见确认，因此失败加载不会提前清未读。
- Windows 新增五个测试程序，最终门槛为 CTest 25/25、9 份 Qt Protobuf 生成源和可运行客户端 EXE。公共协议与服务器未改动，Linux CTest 241/241 基线无需重跑。

## 真实验收与阶段结论

用户于 2026-09-13 在 Windows 客户端通过本地 HTTP/WebSocket 隧道连接云端服务，完成双账号单聊文字消息验收：发送端提交后由最近消息快照显示权威消息，在线对端无需手动刷新即收到相同正文，发送端连续提交短消息后仍能完成同步并保持稳定顺序。

联调期间先后发现消息表缺失、文件存储路径不一致和气泡正文继承 Windows 深色系统文字色。前两项通过修正部署数据恢复；最后一项在 `e7bfdd5` 中把本人/对端气泡分别改为绿色和浅绿色，并使用独立文本绘制上下文固定黑色正文。新增测试会主动设置白色系统文字调色板，验证双方气泡正文仍保持黑色。

最终执行 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-text-message-bubble-contrast -BuildJobs 2`，全新配置、完整 Release 构建和 CTest 25/25 通过，0 失败，总测试时间 9.68 秒；25 个测试程序、9 份协议生成和客户端 EXE 门禁通过。失败响应、畸形数据、重复通知、快照/通知乱序、存储延迟、轮询超时、跨账号迟到和未知会话由自动测试覆盖，不把这些路径误记为额外人工截图验收。

Qt-11 未修改服务端或公共 Protobuf，因此不重复运行 Linux 全量测试，服务器稳定基线仍为 CTest 241/241。历史/关键词搜索、图片、文件和语音继续分别留在 Qt-12～Qt-14；阶段下一步切换为 Qt-12 历史与搜索只读审计。

## 13. 固定课程来源与当前项目依据

课程固定提交：

- [课程消息数据结构](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/data.h)
- [课程 DataCenter](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [课程 Qt 网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- [课程主窗口最近消息加载](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/mainwidget.cpp)
- [课程消息编辑区](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/messageeditarea.cpp)
- [课程消息展示区](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/messageshowarea.cpp)
- [课程会话行与未读处理](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/sessionfriendarea.cpp)

当前项目依据：

- `client/qt/proto/base.proto`
- `client/qt/proto/message_transmit.proto`
- `client/qt/proto/message_storage.proto`
- `client/qt/proto/notify.proto`
- `services/gateway/src/http_processor.cpp`
- `services/transmit/src/message_transmit_service_impl.cpp`
- `services/message/src/message_storage_service_impl.cpp`
- `services/message/src/message_persistence_handler.cpp`
- `docs/message-transmit-service.md`
- `docs/message-storage-service.md`
- `docs/qt-session-group-learning.md`
