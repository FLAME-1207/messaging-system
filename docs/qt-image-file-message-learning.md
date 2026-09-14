# Qt-13 图片与文件消息学习说明

## 1. 本阶段到底做什么

Qt-13 在 Qt-11 已完成的“最近消息、实时通知、权威文字气泡和可靠发送回查”上，补齐图片与普通文件两种消息。用户可以为当前会话选择本地图片或文件；接收端能够显示图片缩略图或文件元信息，并在需要时预览图片、把文件安全保存到用户选择的位置。

这一阶段只做：

- 图片与普通文件的本地选择、输入校验和发送；
- 图片缩略图、预览与保存；
- 文件名、大小、下载状态和另存为；
- 最近消息、实时通知和 Qt-12 时间历史中的附件展示；
- 正文缺失但存在 `file_id` 时的单文件懒加载；
- 成功、失败、取消、零字节、畸形响应、超限、迟到回调和保存失败测试。

这一阶段明确不做：

- 不实现录音、播放、语音识别或语音转文字；
- 不新增分块上传、断点续传、秒传、进度协议或云盘；
- 不预先调用文件服务上传，再把 `file_id` 当成新消息发送；
- 不新增服务端附件成员授权、病毒扫描、内容审核或存储事务补偿；
- 不改变 Qt-12 的查询条件、结果顺序或独立窗口边界；
- 不为了大文件提高网关已有的 16 MiB 请求体上限。

只读审计基线：项目 `master@f4dc858`；Qt-13 实现分支基于 `master@e45dfec`；课程仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。

## 2. 先建立五个核心概念

### 2.1 “发送附件消息”不是“先上传文件”

当前 `MessageTransmitServiceImpl` 对图片和文件的输入规则很明确：客户端发送时不能携带 `file_id`，必须携带内联正文；文件还必须携带非空文件名和与正文字节数完全一致的声明大小。

转发服务生成消息 ID、服务端时间和发送者资料后，把完整消息发布到 RabbitMQ。消息存储消费者稍后才调用文件服务保存正文、得到 `file_id`，最后写入 MySQL。因此 Qt-13 应继续 POST `/service/message_transmit/new_message`，不能自行改成“先调用 `/service/file/put_single_file` 再发 ID”。后者不仅改变课程链路，当前服务还会把这种消息判为非法。

### 2.2 HTTP 成功不等于附件已经持久化

公开 `NewMessageRsp` 只有 `request_id + success + errmsg`，没有权威 `MessageInfo`。网关也不会把发送者加入 WebSocket 推送目标。RabbitMQ 消费、文件服务写入和 MySQL 写入又发生在 HTTP 成功之后。

所以图片和文件必须复用 Qt-11 的可靠发送语义：HTTP 成功后进入“已提交，正在同步”，再轮询最近消息，直到发现本次提交对应的新权威消息。不能在响应成功时自行制造最终气泡，否则会伪造消息 ID、时间和 `file_id`，也会掩盖附件持久化失败。

### 2.3 内联正文和 `file_id` 是两种合法来源

实时转发消息包含内联正文但还没有 `file_id`；当前消息存储查询会根据数据库中的 `file_id` 批量读取文件服务，并把 `file_id` 与正文一起返回。为了兼容课程链路及未来可能只返回元数据的响应，Qt 域模型应接受：

- 有内联正文：立即显示或保存，`file_id` 可以暂时为空；
- 没有内联正文：必须有非空 `file_id`，由用户操作触发单文件下载；
- 二者都没有：畸形消息，拒绝整次响应或该条实时通知。

文件还必须有非空文件名、非负大小；内联正文存在时，实际字节数必须等于声明大小。零字节文件是当前协议允许的边界，不能用 `QByteArray::isEmpty()` 代替“字段是否存在”。

### 2.4 压缩文件大小不等于图片解码内存

一张很小的压缩图片仍可能声明极大的像素尺寸。只检查磁盘字节数，随后直接 `QPixmap::loadFromData()`，可能造成远大于文件大小的内存分配。

Qt-13 应先用 `QImageReader` 检查格式和尺寸，再限制总像素数并按展示尺寸解码缩略图。发送仍保留原始字节，不能把缩略图误当作原图上传。Qt 官方文档说明了图片读取器的格式探测、尺寸与分配限制：[QImageReader](https://doc.qt.io/qt-6/qimagereader.html)。

### 2.5 保存文件必须避免残缺目标

如果下载或写入中途失败，目标路径不应留下看似完整的半文件。Qt-13 应让用户先通过 `QFileDialog` 选择位置，再使用 `QSaveFile` 写入并只在全部成功后 `commit()`；失败时报告原因，不自动打开文件，也不覆盖任何未确认路径。相关 Qt API：[QFileDialog](https://doc.qt.io/qt-6/qfiledialog.html)、[QSaveFile](https://doc.qt.io/qt-6/qsavefile.html)。

## 3. 课程固定实现：事实与不足

课程发送链路是：

```text
MessageEditArea 图片/文件按钮
  -> QFileDialog 选择本地文件
  -> loadFileToByteArray 整体读入内存
  -> DataCenter::sendImageMessageAsync / sendFileMessageAsync
  -> NetClient::sendMessage
  -> POST /service/message_transmit/new_message
  -> sendMessageDone
  -> 客户端自行构造本人消息并立即加入界面
```

课程接收与展示链路是：

```text
MessageInfo -> DataCenter 的 Message 模型
  -> 图片：MessageImageLabel
     有正文则直接 QImage 解码；无正文则按 file_id 请求 get_single_file
  -> 文件：MessageContentLabel 显示“[文件] 文件名”
     无正文则按 file_id 请求 get_single_file
     正文就绪后点击气泡 -> QFileDialog -> 写入目标文件
```

课程实现的明确事实：

- 图片选择只过滤 PNG/JPG/JPEG；文件选择允许任意文件。
- 图片和文件都一次性读入 `QByteArray`，再作为新消息正文发送。
- 文件消息携带 `file_size`、`file_name` 和 `file_contents`；发送阶段的 `file_id` 为空。
- 图片正文缺失时先显示固定图片图标，异步下载后再刷新；文件正文缺失时后台请求，点击过早只提示“尚未加载”。
- 多个消息控件订阅同一个全局下载完成信号，再用 `file_id` 过滤属于自己的结果。
- 文件点击后允许另存为；课程图片按钮只承担显示，没有完整预览、另存为和失败重试状态。

不能直接照搬的地方：

- 课程已明确注明没有处理几百 MiB 或 GiB 的大文件，却没有给整块读取设置上限。
- 文件打开失败、短读、图片解码失败等输入错误没有形成稳定 UI 状态。
- 发送成功后本地构造消息，会绕过本项目 Qt-11 已确认的服务端权威消息边界。
- 全局下载完成信号缺少请求修订号、账号代际、明确失败回调和同 ID 去重，控件销毁/账号切换时边界薄弱。
- 图片直接按原数据解码，没有像素上限；异常图片可能放大内存占用。
- 普通 `QFile` 写入没有原子提交，打开、短写或落盘失败也没有可恢复反馈。

课程源文件可对照：[messageeditarea.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/messageeditarea.cpp)、[messageshowarea.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/messageshowarea.cpp)、[datacenter.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/model/datacenter.cpp)、[NetClient.cpp](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/network/NetClient.cpp)。

## 4. 当前项目：端到端真实链路

### 4.1 公共协议与 Qt 副本边界

`proto/base.proto` 已定义 `IMAGE`、`FILE`、`ImageMessageInfo` 和 `FileMessageInfo`；`client/qt/proto/message_transmit.proto` 已能生成新消息请求，`client/qt/proto/file.proto` 已包含单文件下载请求。因此最小 Qt-13 不需要新增字段或改服务器 wire 契约。

但审计发现 Qt 副本保留了课程差异：

- Qt `FileMessageInfo.file_size/file_name` 不是 `optional`，无法像服务器 canonical 协议一样区分“字段缺失”和“显式零/空值”；
- Qt `GetMultiFileRsp.file_data` 是 `repeated`，服务器 canonical 协议是 `map`。

本阶段只需要单文件下载，第二项不会进入运行链，也不在 Qt-13 顺带实现或改造批量接口；第一项会削弱零字节文件的严格 presence 校验。建议本阶段只把 Qt `base.proto` 中涉及的文件字段 presence 与 canonical 定义对齐并增加生成/往返测试，不改变字段号、wire type 或服务器协议；批量响应副本的历史漂移继续登记，等真正进入批量能力时单独处理。

### 4.2 发送与可信身份

```text
Qt MessageApi
  -> POST /service/message_transmit/new_message
  -> GatewayHttpProcessor::ProcessNewMessage
  -> Redis 用 session_id 解析可信 user_id，并覆盖客户端 user_id
  -> MsgTransmitService::GetTransmitTarget
  -> 生成服务端 message_id / timestamp / sender
  -> 发布 RabbitMQ 完整消息
  -> 对非发送者在线成员推送完整 MessageInfo
  -> 给发送者返回不含 MessageInfo 的 NewMessageRsp
```

网关会注入可信用户身份；Qt 只提交内存 Session 和稳定会话 ID。当前转发服务仍未检查发送者属于目标会话，这是既有服务端授权缺口，Qt-13 不会把本地“只能选择已加载会话”描述成安全修复。

### 4.3 异步持久化

```text
RabbitMQ MessageInfo
  -> MessagePersistenceHandler
  -> 图片/文件正文上传 FileService
  -> 得到 file_id
  -> MySQL message 表保存类型、file_id、文件名、大小
```

文件服务成功而 MySQL 写入失败时，当前没有事务或补偿删除，可能留下孤立文件。HTTP 已成功但后续持久化失败时，发送者的有限回查最终会停在“等待同步”，这与 Qt-11 的诚实语义一致。

### 4.4 最近消息与历史消息

当前 `MessageStorageServiceImpl::BuildMessageInfos()` 会为每次最近/时间历史查询批量读取全部附件正文，然后把它们内联到 `MessageInfo`。因此通常不需要再次调用文件服务；Qt-13 的 `get_single_file` 是兼容缺正文响应和显式重试的后备链，而不是每条附件都先下载一次。

这个服务器行为也带来风险：最近 50 条或大时间范围内如果包含多个接近上限的附件，响应与客户端内存可能很大。没有服务端元数据分页协议前，Qt 无法彻底消除该放大；本阶段会限制本客户端新发送附件的大小，并让 `QByteArray`/模型尽量保持隐式共享，不伪造“流式下载”。

### 4.5 单文件下载

```text
Qt FileApi::fetchSingle(session_id, file_id)
  -> POST /service/file/get_single_file
  -> 网关校验 Session 并注入可信 user_id
  -> FileService::GetSingleFile
  -> LocalFileStorage::Get
  -> 校验 request_id、success、file_data 和回显 file_id
```

当前文件服务按 ID 读取数据，但不检查该文件属于哪个用户或会话。知道有效 `file_id` 的任意已登录用户理论上都可请求正文。这是服务端对象级授权缺口，不应通过 Qt 缓存或隐藏按钮来掩盖。

### 4.6 网关和客户端传输上限

网关 `HttpServer` 设置的最大请求体为 `16 * 1024 * 1024` 字节。Protobuf 请求除原始文件外还有消息、会话 ID 和长度前缀开销，所以客户端附件上限必须显著低于 16 MiB，不能把 16 MiB 原文件直接塞入请求。

当前 `ProtobufHttpClient` 的统一总超时是 5 秒。经 SSH 隧道上传或下载数 MiB 内容时可能过紧；建议只为附件请求使用更长总期限，文字、会话和资料请求继续保持 5 秒。

## 5. 当前 Qt 可复用与必须新增的部分

可以复用：

- `MessageApi`、`MessageController` 的请求 ID、错误映射和权威回查框架；
- `MessageNotificationRouter` 的严格通知入口、账号代际和消息 ID 去重；
- `MessageListModel` + `MessageItemDelegate` 的虚拟化列表、左右方向和固定高对比度颜色；
- Qt-12 `MessageHistoryController` 的独立查询快照和结果窗口；
- `ProfileEditDialog::loadAvatarFile()` 已验证的“先检查大小、再读取、再解码”模式；
- `SessionController::applyMessageActivity()` 的摘要、活动时间和未读联动。

当前缺口：

- `ChatMessage` 只保存文字正文，图片/文件映射时会丢掉 `file_id`、文件名、大小、字段 presence 和二进制正文；
- `MessageController::visibleMessages()` 明确只返回文字，图片/文件通知虽然能映射类型，却不会进入聊天气泡；
- `MessageApi` 只有 `sendText()`，没有图片/文件构造和单文件下载；
- `containsPendingAuthoritative()` 只按本人、文字类型和正文匹配发送结果；
- `MessageListModel` 没有消息类型、附件元数据、正文或加载状态角色；
- `MessageItemDelegate` 只绘制文字，`SessionPage` 也没有图片/文件按钮与附件点击处理；
- Qt-12 历史列表目前只显示 `[图片]`、`[文件]` 占位。

## 6. 建议实现结构

```text
SessionPage 选择图片/文件
  -> AttachmentInput 预检大小、名称、图片格式与像素
  -> MessageController::sendImage / sendFile
     -> MessageService / MessageApi
        -> new_message（附件专用总超时）
     -> HTTP 成功后复用最近消息有限回查
     -> 以新消息 ID + 本人 + 类型 + 内容摘要识别权威结果

最近消息 / 历史结果 / WebSocket 通知
  -> mapMessageInfo 严格保留附件元数据与正文 presence
  -> MessageListModel 附件角色
  -> MessageItemDelegate 图片缩略图或文件卡片
  -> 点击附件
     -> 已有正文：预览或保存
     -> 只有 file_id：AttachmentController 去重下载
        -> FileService::GetSingleFile
        -> 验证账号代际、请求修订、file_id 与大小
        -> 内存缓存 -> 预览或 QSaveFile 原子保存
```

建议职责：

1. `ChatMessage` 增加附件字段和明确的正文 presence，不能靠“字节数组为空”判断零字节文件是否存在。
2. `mapMessageInfo()` 按类型校验 `oneof`、`file_id`/正文二选一、文件名、声明大小及正文长度，并保留原始字节。
3. `MessageService/MessageApi` 增加图片、文件发送和单文件下载；下载响应必须回显请求的 `file_id`。
4. `MessageController` 将同会话文字/图片/文件统一串行化；pending 只保存匹配所需的类型、文件名、大小和 SHA-256 摘要，继续用新消息 ID 基线识别权威结果。
5. `AttachmentController` 维护按 `file_id` 的 `Idle/Loading/Ready/Failed` 状态、同 ID 请求合并、账号代际和重试；退出登录时清空内存正文。
6. `MessageListModel` 暴露附件类型、名称、大小、正文和状态；`MessageItemDelegate` 继续统一绘制，避免每条消息创建永久 QWidget。
7. `SessionPage` 负责文件选择器、发送入口和点击动作；保存路径选择属于 UI，下载与数据校验属于控制器/API。
8. Qt-12 历史窗口复用同一附件展示/点击语义，但历史查询状态仍与主聊天完全隔离。

## 7. 状态与可靠性边界

### 7.1 发送状态

同一会话沿用 Qt-11 状态：

| 状态 | 附件语义 |
|---|---|
| `Idle` | 没有发送任务 |
| `Submitting` | 正在提交包含附件正文的 HTTP 请求 |
| `Syncing` | 网关已接受，正在等待文件服务和消息库形成权威消息 |
| `Synced` | 最近消息出现新的、匹配本次摘要的权威消息 |
| `Waiting` | 有限回查耗尽；不伪造气泡，允许人工刷新 |
| `Failed` | 本地读取、网络、超时、PB 或业务失败；不清空选择结果 |

发送匹配不应只比较文件名或大小，因为不同文件可能相同；也不能只比较 `file_id`，因为发送响应阶段还没有 ID。建议对原始正文计算 SHA-256，并连同类型、文件名/大小和 Qt-11 的基线消息 ID 集合一起匹配。

### 7.2 附件正文状态

| 状态 | 界面含义 |
|---|---|
| `InlineReady` | 响应/通知已经包含正文，可立即预览或保存 |
| `RemoteIdle` | 只有 `file_id`，尚未请求；显示明确加载入口 |
| `Loading` | 正在按 ID 下载；同一 ID 不重复发请求 |
| `Ready` | 下载校验成功并暂存在当前账号内存 |
| `Failed` | 下载、PB、ID/大小校验失败；显示原因并允许点击重试 |

窗口关闭不必丢弃当前账号缓存；退出登录、鉴权失效或切换账号必须递增代际并清空正文，迟到回调不得恢复旧账号附件。

### 7.3 文件保存状态

- 用户取消路径选择是正常取消，不显示红色失败；
- 下载失败、目标无法打开、短写或 `commit()` 失败都显示可读错误；
- 失败时不产生最终目标文件或以旧文件内容保持不变；
- 远端文件名只作为建议名，去除路径成分与控制字符；最终路径永远由用户确认；
- 零字节文件可以成功保存为长度 0 的文件。

## 8. 输入、大小与展示边界

建议的安全默认值：

- 图片原始文件：非空、最多 8 MiB，仅接受 Qt 实际可解码格式；宽高均为正且总像素不超过 16 MP；
- 普通文件：允许零字节，最多 12 MiB；基础文件名非空且最多 255 个 Unicode 字符；
- 附件 HTTP 总超时：30 秒；其他 API 继续 5 秒；
- 图片缩略图：按气泡最大宽高等比解码，不拉伸；点击后打开独立非模态预览，可另存原始图片；
- 文件卡片：显示安全文件名和友好大小，正文使用绿色高对比度卡片与黑色文字，延续已验收的深色系统调色板修复。

12 MiB 给 Protobuf 元数据和长度前缀保留了约 4 MiB 余量；这只是当前整块传输架构的保护线，不代表系统已经支持大文件。若未来需要更大附件，应单独设计分块、校验和、重试、进度和服务端限额，而不是继续抬高本阶段常量。

## 9. 成功、失败与边界测试

### 9.1 协议与 API

- 图片发送 oneof、原始二进制、Session、会话 ID 和请求 ID 正确；
- 文件发送保留 Unicode 文件名、零字节、声明大小与正文一致；
- 拒绝空图片、超限输入、空文件名、大小不一致和错误 oneof；
- 单文件下载覆盖成功、零字节、业务失败、超时、畸形 PB、请求 ID 不匹配、缺少 `file_data` 和回显 `file_id` 不匹配；
- Qt `base.proto` 对齐后覆盖文件字段 optional presence；单文件响应继续覆盖对象 presence 与零字节正文。

### 9.2 控制器与竞态

- 图片/文件 HTTP 成功后不立即伪造气泡，最近消息出现权威记录后才进入 `Synced`；
- 相同名称、相同大小或相同内容的连续发送仍由基线消息 ID 正确区分；
- 同一会话的文字/图片/文件不能重复并发提交，不同会话互不阻塞；
- 存储延迟、回查失败和耗尽进入 `Waiting`，手动刷新后可恢复；
- 同 `file_id` 多个可见位置只发一次下载，失败可重试；
- 新请求、会话切换、控件关闭、退出登录和账号切换均拒绝迟到回调。

### 9.3 模型与 UI

- 本人/对端图片缩略图方向、比例和深色调色板可读性；
- 文件卡片显示 Unicode 名称、零字节与 MiB 大小，长名称省略但工具提示完整；
- 内联正文立即可用，只有 ID 时显示加载/重试状态，二者皆无时拒绝；
- 图片解码失败或像素超限不会进入发送；接收端异常图片显示失败占位，不崩溃；
- 用户取消选择、取消保存都保持安静；目标不可写、短写/提交失败显示错误且无残缺目标；
- Qt-12 时间历史中的图片/文件可使用相同预览与保存动作，关键词搜索仍只接受文字结果；
- 大列表使用模型/委托，不因附件数量创建大量永久子控件。

### 9.4 验证门槛

- Windows Qt 6.8.3 全新配置、完整 Release 构建与全部 Qt CTest；
- 检查 9 份协议生成、客户端 EXE 和新增测试程序；若修改 Qt Protobuf 副本，必须验证生成 API 和往返兼容；
- 云端至少双账号验证图片实时接收、发送端权威回查、文件零字节/普通文件保存、取消与一个失败恢复路径；
- 服务器 C++ 与 canonical 协议不变时沿用 Linux CTest 241/241；若实际实现触及服务器或公共协议，则改为重新干净构建和全量 Linux 验收。

## 10. 已知风险与诚实边界

1. **对象级授权缺口**：网关只证明“谁登录了”，文件服务不证明“该用户是否有权读取这个 `file_id`”。Qt-13 不能修复服务端授权。
2. **持久化无事务补偿**：附件已进文件服务、MySQL 失败时可能形成孤立文件；发送端只会表现为长期不同步。
3. **整块内存放大**：本地原始字节、Protobuf 请求、网络缓冲、存储查询响应和图片解码可能同时占用内存；大小限制只能约束，不能变成流式传输。
4. **最近/历史响应放大**：服务器会补齐范围内所有附件正文，50 条最近消息或大历史范围仍可能很大。
5. **无上传/下载进度协议**：30 秒总超时和 Loading 状态不能显示可靠百分比，也不能断点续传。
6. **通知是尽力推送**：接收端离线或 WebSocket 推送失败后依赖刷新最近消息恢复，不能声称已送达。
7. **课程 Qt 协议副本漂移**：未同步 optional/map 差异前，部分严格校验能力受限；本阶段应显式关闭这项技术债。

## 11. 工作量修正

路线图原估算 `500～600` 行生产代码，没有计入富媒体域模型、图片安全解码、权威发送匹配、单文件下载状态机、原子保存、历史窗口复用和竞态测试。按本项目现有质量门槛，更现实的冻结范围是：

- 手写生产代码约 `1,050～1,450` 行；
- 测试代码约 `800～1,150` 行；
- 预计新增附件 API/控制器测试，并扩展消息 API、控制器、通知、模型、主会话 UI、历史 UI 和协议往返测试；
- 不修改服务器业务代码；Qt `base.proto` 只对齐本阶段涉及的字段 presence 并验证生成，不实现批量文件接口。

## 12. 已确认的实现选择

用户于 2026-09-14 确认 `1A2A3A`，以下语义作为 Qt-13 的实现与验收基线。

### 1. 发送并发与权威结果

- **1A（已采用）**：文字、图片、文件共用现有“每个会话最多一个提交/同步任务”；HTTP 成功后按“新消息 ID + 本人 + 类型 + SHA-256/元数据”回查权威消息，不制造临时最终气泡。

### 2. 展示、下载与保存交互

- **2A（已采用）**：图片显示等比缩略图，点击打开非模态预览并可另存；文件显示名称/大小卡片，点击选择路径后按需下载并用 `QSaveFile` 原子保存；缺正文时明确加载、失败和重试，同 `file_id` 去重缓存到当前账号内存。

### 3. 大小与超时保护

- **3A（已采用）**：图片最多 8 MiB 且不超过 16 MP；文件最多 12 MiB 并允许零字节；附件请求总超时 30 秒，其他 API 保持 5 秒。

## 13. 实现与自动验证记录

Qt-13 在 `feature/qt-image-file-message` 完成了以下闭环：

- `ChatMessage`、严格 Protobuf 映射和列表模型保留附件类型、`file_id`、名称、大小、正文以及零字节 presence；Qt `base.proto` 只对齐相关 optional presence，字段号和服务器 wire 契约未变。
- `MessageApi` 以内联 oneof 提交图片/文件，`MessageController` 统一同会话串行状态，并以新 ID 基线、本人、类型、SHA-256 和文件元数据等待权威最近消息。
- `FileApi` 与 `AttachmentController` 提供 30 秒单文件后备下载、账号代际、请求修订、同 ID 去重、严格回显/大小校验、失败状态和点击重试。
- 本地输入先做字节上限、图片格式和 16 MP 像素预检；图片按受限尺寸解码缩略图并支持非模态预览/另存，文件卡片使用绿色气泡与黑字，并通过 `QSaveFile` 原子保存。
- 主会话与 Qt-12 历史窗口复用相同附件模型和点击动作；关键词查询仍只接受文字消息，语音仍不进入本阶段可见列表。

Windows 正式门槛命令：

```powershell
scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-image-file-message-final -BuildJobs 2
```

结果：Qt 6.8.3 + MSVC 19.44 全新配置和完整 Release 构建通过；CTest `30/30`、0 失败、总测试 `10.49` 秒；30 个测试程序、9 份协议生成文件和 `im_qt_client.exe` 均通过脚本检查。新增附件 API、控制器和工具 3 个独立测试程序，并扩展消息 API、发送状态机、通知、模型、主会话与历史窗口测试，覆盖正常、失败、零字节、超限、畸形、迟到回调、去重和深色调色板可读性。

服务器 C++ 和 canonical 协议未修改，因此不重复运行 Linux 全量构建，继续继承已验收的服务器基线 CTest `241/241`。

### 13.1 云端双账号人工验收

用户与 Codex 于 2026-09-14 使用云端完整微服务栈、Windows SSH 隧道和两个 Qt 客户端完成以下验证：

- `qt0904b` 与 `qt0907d` 完成图片双端链路：发送端只在权威消息回查成功后显示缩略图和“消息已同步”，接收端无需刷新即收到实时图片和 `[图片]` 会话摘要。
- 图片在主会话与独立历史窗口均能打开非模态预览；历史查询返回的图片、文件方向、顺序、名称、大小与缩略图均正确，且不污染主会话状态。
- `.docx` 文件实时到达，显示原名称和 `21.2 KiB`，另存后可打开且内容完整；零字节 `.bin` 显示 `0 B`，另存后长度仍为 0；取消另存不会留下文件或破坏界面状态。
- 内容并非图片的 `.png` 在发送前显示明确错误且不产生消息；随后不重启客户端即可正常发送合法图片，验证失败后的恢复能力。
- 当前云端最近/历史查询会直接补齐附件正文，因此没有自然触发按 `file_id` 懒加载；这条后备链路及重复点击去重、下载失败重试、超限和保存失败均由 Windows 自动测试覆盖，不记为云端人工覆盖。

人工验收首次发现“另存原图”只沿用无后缀 `file_id`，导致 Windows 把成功保存的图片显示为未知文件。修复后 `suggestedImageFileName()` 优先保留已有合法扩展名，否则使用 `QImageReader` 检出的真实格式补充 `.png`/`.jpg` 等后缀；重新构建、部署和人工另存后，Windows 能正确识别并显示图片缩略图。对应修复提交为 `30cf9bf`。

修复后的增量复验为 CTest `30/30`、0 失败、总测试 `7.26` 秒。对 `windeployqt` 生成目录执行测试时，还发现它默认只部署生产所需的 `qwindows.dll`，而 CTest 设置 `QT_QPA_PLATFORM=offscreen`；补入同一 Qt 安装中的官方 `qoffscreen.dll` 后全部测试通过。这是便携部署目录缺少测试插件造成的环境问题，不是产品代码失败，也不影响正式 EXE 使用 Windows 平台插件。

至此 Qt-13 的 Windows 自动门槛与可自然触发的云端真实验收均已完成，可以在核对提交祖先关系后 fast-forward 合并。

## 14. 建议阅读路线

1. 先读 `proto/base.proto`、`proto/rpc/transmite.proto` 和 `proto/rpc/file.proto`，确认发送正文、持久化后 `file_id` 与单文件下载的协议角色。
2. 再读 `services/transmit/src/message_transmit_service_impl.cpp`，重点看 `HasValidMessageContent()` 和 `GetTransmitTarget()`，理解为什么客户端不能先传 `file_id`。
3. 接着读 `services/message/src/message_persistence_handler.cpp` 与 `message_storage_service_impl.cpp`，串起“RabbitMQ -> 文件服务 -> MySQL”和“查询时补正文”。
4. 再读 `services/gateway/src/http_processor.cpp` 与 `http_server.cpp`，确认可信身份注入、实时推送和 16 MiB 上限。
5. 回到 Qt 的 `message_service.h`、`message_proto_mapper.cpp`、`message_api.cpp` 和 `file_api.cpp`，理解附件域模型、严格映射和两条 HTTP 链路。
6. 再读 `message_controller.cpp` 与 `attachment_controller.cpp`，区分“发送后等待权威消息”和“只有 file_id 时下载正文”两套状态机。
7. 最后读 `attachment_utils.cpp`、`message_list_model.cpp`、`message_item_delegate.cpp`、`session_page.cpp` 和 `message_history_dialog.cpp`，串起安全解码、绿色富媒体气泡、预览与原子保存。
