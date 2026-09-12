# Qt-10 会话列表与群聊学习说明

> 审计日期：2026-09-10，语义冻结日期：2026-09-11。课程事实以老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 为准；项目事实以审计节点 `master@3cee2f8`、当前客户端协议、好友服务和网关实现为准。用户已确认 `1A + 2A + 3A`，可以进入统一功能分支实现。

## 1. Qt-10 在完整链路中的位置

Qt-9 已经完成好友关系闭环。好友申请被同意时，服务器会创建一条单聊会话；Qt-10 负责让用户真正看到并选择这条会话，同时补上群聊创建和成员查看：

```text
登录并完成 WebSocket 鉴权
  -> HTTP 拉取当前账号的会话快照
  -> 展示单聊与群聊摘要
  -> 选择会话并查看会话详情
  -> 群聊按需查询成员资料

选择好友创建群聊
  -> HTTP 返回完整 ChatSessionInfo
  -> 当前客户端立即加入会话列表
  -> 在线成员收到 CHAT_SESSION_CREATE_NOTIFY
  -> 离线成员下次登录由会话快照恢复
```

Qt-10 只建立会话目录和群聊管理入口。消息列表、最近消息主动查询、文字发送、新消息通知、未读数和按活跃度置顶都属于 Qt-11，不在本阶段提前实现。

## 2. 三条受保护 HTTP 路由

| 用户动作 | 路由 | Qt 请求关键字段 | 当前服务端结果 |
|---|---|---|---|
| 获取会话列表 | `/service/friend/get_chat_session_list` | `session_id` | 返回当前用户参与的单聊与群聊 `ChatSessionInfo` |
| 创建群聊 | `/service/friend/create_chat_session` | `session_id`、群名、成员 ID 列表 | 成功时 HTTP 响应保留完整新会话摘要 |
| 获取会话成员 | `/service/friend/get_chat_session_member` | `session_id`、`chat_session_id` | 返回去重、稳定排序后的完整成员资料 |

三条路由都由网关使用 Redis Session 解析可信 `user_id`，Qt 不能自行声明当前用户身份。创建群聊时，当前服务端按已经冻结的课程 `2B` 语义原样接收成员列表：不会自动补入创建者，也不会移除重复成员。因此 Qt 必须为正常界面交互自动加入当前账号、按用户 ID 去重，并只允许从当前好友列表选择成员；这只是客户端输入约束，不能替代服务端授权。

当前服务端还保留两项已知边界：创建会话和写入成员是两个步骤，第二步失败可能留下无成员会话；成员查询不验证调用者是否属于目标会话。它们属于服务端既有 `1B + 2B` 选择，Qt-10 不擅自修改，也不能把客户端约束描述成安全修复。

## 3. `ChatSessionInfo` 的字段语义

| 字段 | 单聊 | 群聊 | Qt-10 用法 |
|---|---|---|---|
| `chat_session_id` | 必需 | 必需 | 会话稳定键、选择状态和成员缓存键 |
| `chat_session_name` | 对方昵称 | 群名称 | 列表标题与详情标题 |
| `single_chat_friend_id` | 设置为对方用户 ID | 不设置 | 区分单聊/群聊，不能只靠头像或名称猜测 |
| `avatar` | 对方头像，可为空 | 通常不设置 | 单聊展示或默认头像；群聊使用本地群头像 |
| `prev_message` | 可选 | 可选 | 只映射成一行摘要，不加载消息列表 |

协议中的 `optional` 必须保留“未设置”和“设置为空”的差别。会话类型以 `single_chat_friend_id` 是否存在为准；新会话允许没有上一条消息。Qt-10 可以把 `prev_message` 映射为文本、`[图片]`、`[文件]`、`[语音]` 或“暂无消息”，但不保存或展示完整消息正文集合。

## 4. 老师客户端调用链

老师客户端仍采用 `Widget -> DataCenter -> NetClient -> HTTP/WS -> DataCenter -> signal -> Widget`：

### 4.1 初始会话快照

```text
MainWidget::loadSessionList
  -> DataCenter::getChatSessionListAsync
  -> NetClient::getChatSessionList
  -> POST /service/friend/get_chat_session_list
  -> DataCenter::resetChatSessionList
  -> MainWidget::updateChatSessionList
```

`ChatSessionInfo::load` 根据 `single_chat_friend_id` 区分单聊与群聊，根据 `prev_message` 生成预览，并为空头像选择本地默认图标。点击会话后，老师实现进入消息加载；Qt-10 在同一位置只切换详情，不调用消息存储服务。

### 4.2 创建群聊

老师的 `ChooseFriendDialog` 从好友列表选择成员，自动加入本人，并要求“本人 + 至少两位好友”。随后 `NetClient::createGroupChatSession` 把群名固定为“新的群聊”，成功后只显示提示，不使用 HTTP 响应中的会话信息，而是等待 WebSocket 通知更新列表。

### 4.3 群成员详情

老师的 `GroupSessionDetailWidget` 打开后调用 `get_chat_session_member`，把结果缓存为 `chat_session_id -> QList<UserInfo>`，再展示成员头像和昵称。单聊详情直接从好友缓存读取对端资料。

### 4.4 新会话通知

`NetClient::handleWsSessionCreate` 把通知中的会话直接插到列表头部并刷新界面。好友申请被同意产生的单聊、主动创建的群聊和被别人拉入的群聊共用这一通知类型。

## 5. 课程实现不能直接照搬的地方

1. **创建者依赖通知才能看到结果。** WebSocket 没有 ACK、重试和离线补发；当前网关已经保留 HTTP 响应中的完整会话，Qt 应利用它，而不是把成功结果交给旁路通知决定。
2. **通知只在列表已加载时生效。** 老师代码发现本地列表为空便丢弃通知，初始快照稍慢时可能永久漏掉新会话。
3. **快照会无条件清空列表。** 请求在途期间先到的新会话通知，会被较早生成、较晚返回的快照覆盖。
4. **重复通知会生成重复行。** 老师按值头插，没有按 `chat_session_id` 幂等更新。
5. **网络与协议校验不足。** 老师公共响应处理没有检查 Protobuf 反序列化结果；会话通知也没有同时核对枚举、oneof 和必需字段。
6. **列表只加载一次。** 本地指针存在后不再查询，离线期间新增的会话无法在重新打开标签时校准。
7. **群名固定。** 所有群都叫“新的群聊”，真实使用时难以区分。
8. **裸指针缓存与动态连接较多。** 当前项目继续使用可注入服务、值语义状态和固定信号连接，不复制巨型单例。

## 6. 当前 Qt 基线与拟扩展边界

| 层 | Qt-9 已有能力 | Qt-10 建议新增 |
|---|---|---|
| transport | 可替换 HTTP/WebSocket 原始传输 | 不修改 |
| api | `ProtobufHttpClient`、`FriendApi` | 独立 `SessionService/SessionApi` 接三条会话路由 |
| state | `FriendController` 的代际、增量与墓碑 | `SessionController` 管快照、选择、创建和成员请求 |
| realtime | `FriendNotificationRouter` 已识别并暂缓会话通知 | `SessionNotificationRouter` 严格解析并分派新会话 |
| model | `UserListModel` | `ChatSessionListModel`，稳定键为会话 ID |
| ui | 个人侧栏 + 好友内容区 | 顶层会话/好友导航、会话双栏、群聊创建对话框与详情 |
| assembly | Ready 后加载资料与好友 | 同时启动会话快照，Session 失效时清空会话状态 |

`FriendNotificationRouter` 继续负责好友域，不把会话状态塞入 `FriendController`。新的会话分派器可以与好友分派器同时监听已经鉴权的原始通知：只处理 `CHAT_SESSION_CREATE_NOTIFY`，对其他合法业务类型静默跳过；类型与 oneof 不匹配、会话 ID 或名称缺失时报告协议错误，但不主动断开实时连接。

## 7. 推荐状态模型

### 7.1 会话列表

- `chat_session_id` 是唯一键；相同 ID 的 HTTP 结果和通知必须合并而不是重复追加。
- 初始加载、手动刷新和重试都带账号代际；注销、Session 失效或切换账号后，迟到回调不得污染新账号。
- 快照请求发出后收到的新会话保存为本代增量；快照返回时先建立基底，再覆盖这些增量。
- 通知或创建响应缺少 `prev_message/avatar` 时保留已有可选字段，不能用较稀疏的新对象抹掉更完整摘要。
- 当前服务端按会话 ID 返回稳定顺序；Qt-10 保留快照顺序，新创建会话临时放在顶部。按最后消息时间排序和收到消息后置顶留到 Qt-11。
- 当前选中项以会话 ID 保存；模型刷新后重新定位同一 ID，不保存可能失效的模型索引或对象地址。

### 7.2 创建群聊

- 提交期间禁用重复点击；业务失败不新增本地会话并保留对话框输入以便重试。
- 正常界面只提交当前好友列表中的唯一用户 ID；本人由控制器自动加入一次。
- HTTP 成功且响应包含合法 `ChatSessionInfo` 后，立即幂等加入本地列表。
- 随后到达的本机通知、其他成员通知或重复通知使用同一 upsert 入口。
- 群创建成功不自动进入消息页面；只选中新会话并展示详情，消息区留给 Qt-11。

### 7.3 成员查询

- 只允许从当前账号自己的会话列表发起查询，不能提供任意会话 ID 输入框。
- 每个会话记录 `Idle/Loading/Ready/Failed` 与请求代际；失败保留详情页和重试按钮。
- 成员按用户 ID 去重；空成员响应必须显示为空态，不能误报网络错误。
- 切换会话后，旧请求可以写入对应会话缓存，但不能覆盖当前选择的详情状态。

## 8. 单一阶段的真实代码预算

路线原估计 `500～600` 行，只足够做一张静态会话列表，无法同时容纳三条 API、会话控制器、通知合并、selection model、群聊创建、详情与成员查询。Qt-10 仍保持一个完整阶段，不拆成子阶段，但按依赖顺序推进：

1. `SessionService/SessionApi` 与协议映射；
2. `SessionController` 的快照、选择、创建、成员状态和跨账号清理；
3. `ChatSessionListModel` 与会话/好友顶层导航；
4. 单聊/群聊详情及群聊创建对话框；
5. `SessionNotificationRouter` 与快照增量合并；
6. 四组高价值测试、CMake、Windows 构建和云端三账号验收。

预计新增 **1,300～1,700 行手写生产代码**，测试、文档和自动生成代码不计入。若实现预计超过 1,800 行，先说明增长来源，由用户决定是否收缩交互；不自动拆分 Qt-10。

## 9. 冻结前的最小测试计划

1. **API 契约**：会话列表成功/空结果、单聊与群聊字段映射、非法会话摘要；创建群聊成功/业务失败/缺少响应会话；成员空结果与资料缺项。
2. **控制器状态**：加载失败重试、过期响应、跨账号清理、创建失败不更新、HTTP 成功立即 upsert、重复 ID 不重复。
3. **通知与乱序**：通知先于快照、快照先于通知、本机 HTTP 与通知重复、稀疏通知不抹掉完整摘要、枚举与 oneof 不匹配。
4. **选择与成员**：刷新后保持有效选择、选中项消失时清空、成员请求失败重试、切换会话后的迟到成员响应不串页。
5. **界面闭环**：空会话、单聊/群聊详情、群名校验、少于两位好友、重复选择、提交 busy 和失败保留输入。

预计新增 `session_api_test`、`session_controller_test`、`session_notification_router_test`、`session_ui_test` 四个测试程序，Windows 正式基线由 CTest 16/16 增至 20/20。服务端和公共协议不变时不重复宣称新的 Linux 编译验收，继续沿用已通过的 Ubuntu CTest 241/241，并用真实云端服务补充端到端证据。

## 10. 云端验收设计

1. 准备三个测试账号，使创建者与另外两个账号均建立好友关系。
2. 好友申请同意后，双方会话列表出现对应单聊且 ID 一致。
3. 创建者选择两个不同好友创建群聊；HTTP 成功后本机立即出现，两个在线成员实时出现同一会话。
4. 打开群聊详情，三名成员资料完整且无重复；单聊详情能区分并显示对端资料。
5. 重复通知不产生重复会话；创建失败不提前新增会话。
6. 让一名成员离线后创建另一群聊；该成员重新启动并登录后，通过 HTTP 会话快照恢复遗漏的群聊。

验收记录不保存密码、Session、验证码或完整消息正文。

## 11. 明确不做

- 不修改公共 Protobuf、好友服务、网关和已经闭环的好友通知语义。
- 不读取或编辑项目后期改进清单中的受保护内容。
- 不加载最近/历史消息，不发送文字或富媒体消息，不处理 `CHAT_MESSAGE_NOTIFY`。
- 不实现未读数、消息搜索、会话删除、退群、改群名、邀请/移除成员或群管理员。
- 不把客户端成员去重和本人补入当作服务端授权或事务修复。
- 不实现通知 ACK、离线队列或透明无损重连；离线恢复仍依赖下次登录后的 HTTP 快照。

## 12. 已确认的三项选择

### 选择 1：会话页面结构

- **1A（已选择）**：保留现有个人侧栏，在右侧增加“会话 / 好友”顶层导航；会话页使用左侧会话列表、右侧常驻详情的双栏结构。选择单聊显示对端资料，选择群聊显示成员和重试状态，Qt-11 再把详情区域扩展为消息区。
- **1B（课程外形）**：改成老师的窄导航 + 中间列表 + 右侧消息壳，并用模态窗口查看详情。更接近课程截图，但会重做现有主界面，Qt-10 在没有消息功能时会留下较多空壳。

### 选择 2：创建群聊入口与群名

- **2A（已选择）**：会话页提供“创建群聊”按钮；对话框允许输入群名，默认“新的群聊”，去除首尾空白后要求 1～32 个 Unicode 字符，并选择至少两位不同好友；本人自动加入且不可取消。
- **2B（课程行为）**：只从单聊详情进入，当前好友预选，群名固定为“新的群聊”。代码较少，但多个群难以区分，也不便于直接选择任意两位好友。

### 选择 3：创建结果与实时通知如何合并

- **3A（已选择）**：HTTP 成功后本机立即幂等加入；WebSocket 通知负责其他在线成员；在途快照与通知按会话 ID 合并，重启/刷新恢复权威状态。
- **3B（课程行为）**：HTTP 成功只提示，所有客户端都等待 WebSocket 通知；快照直接覆盖列表。实现更短，但通知丢失或乱序时会出现已创建却暂时看不到的会话。

2026-09-11 用户确认 `1A + 2A + 3A`。Qt-10 使用一个 `feature/qt-session-group` 分支一次性完成，不拆成子阶段；其余候选行为仅保留为审计对照，不进入生产实现。

## 13. 2026-09-11 实现与 Windows 自动验收

- 会话域以 `SessionService` 隔离进程外 HTTP，`SessionApi` 对齐三条已有网关路由；成功响应仍会校验会话 ID、名称、单聊对端、最新消息 oneof 与成员资料。
- `SessionController` 管理列表四态、稳定 ID 选中、每会话成员缓存、账号代际与请求版本；只将请求发出后到达的通知或 HTTP 新会话叠加到在途快照，后续手动刷新则恢复服务端权威结果。
- 建群对话框默认群名“新的群聊”，按 Unicode 码点限制 1～32 字符，对好友 ID 去重并至少要求两位，控制器最后自动加入当前用户一次。失败不关闭对话框，再次打开不继承上次成功态。
- 主界面保留个人侧栏，右侧新增“会话 / 好友”顶层导航；会话页使用列表 + 常驻详情双栏，列表显示名称和一行最新摘要，详情显示单聊/群聊身份、稳定 ID 和可重试成员快照。
- `SessionNotificationRouter` 仅消费类型和 oneof 严格匹配的 `CHAT_SESSION_CREATE_NOTIFY`，其他已有业务类型留给对应路由器，坏 Protobuf 与会话错配只报告拒绝而不断开 WebSocket。
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-session-group -BuildJobs 2`。Qt 6.8.3 + MSVC 19.44 完成 `--fresh` 配置和完整 Release 构建，CTest 20/20、0 失败、总测试 4.92 秒；20 个测试程序、9 份协议生成和客户端 EXE 门禁均通过。
- 服务端、公共 Protobuf 和 Linux 代码未修改，因此不重复声称新的 Linux 编译验收；正式稳定基线仍为 Ubuntu CTest 241/241，最终云端三账号结果见下一节。

## 14. 2026-09-12 云端三账号验收与缺陷闭环

- 云端文件、用户、消息存储、好友与网关服务就绪，网关 HTTP 9000/WebSocket 9001 通过 Windows SSH 本地隧道访问；三个测试账号用于单聊、群聊、通知和离线恢复，不记录密码或 Session。
- 好友关系建立后，单聊会话在两端使用相同会话身份；空会话快照后到达的在线通知能够立即更新 Ready/数量状态、选中首个会话并加载成员，不需要手动刷新。验收中发现的首屏状态缺陷由 `17a07ec` 修复并增加控制器回归。
- 创建者选择两位好友创建命名群聊后，HTTP 成功结果立即加入本机会话列表；在线成员通过 WebSocket 收到同一会话，群聊详情稳定显示 3 位去重成员。
- 一名成员离线期间创建“qt离线测试”群聊；该成员重新启动并登录后，在未点击刷新时即由 HTTP 快照恢复会话及 3 位成员，随后手动刷新仍保持 3 个会话且没有重复、消失或成员回退。
- 建群人工验收发现 Windows 原生未勾选框与浅色列表背景接近；`8666b24` 为未选状态增加独立深色描边和悬停反馈，保留已选蓝色状态，并增加正式 QSS 离屏像素对比度回归。用户使用新部署客户端确认可见性通过。
- 补充验收又发现“群聊名称”和“选择好友”提示继承深色系统文字色；`e1af5ff` 为两个字段标签建立稳定 QSS 选择器并固定深灰文字色，增加深色系统调色板回归。用户使用新部署客户端确认两个提示均清晰。
- 最终 Windows 命令为 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-group-label-contrast -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建与 CTest 20/20 全部通过，0 失败，总测试 7.87 秒。20 个测试程序、9 份协议生成、客户端 EXE 和 WebSockets/platform 运行库门槛均通过。
- 服务端、公共 Protobuf 与 Linux 代码没有变化，因此不重复运行 Ubuntu 全量测试；沿用已通过的正式服务器基线 CTest 241/241。

## 15. 固定课程来源

- [课程会话数据结构](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/data.h)
- [课程 DataCenter](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [课程 Qt 网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- [课程主窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/mainwidget.cpp)
- [课程好友选择对话框](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/choosefrienddialog.cpp)
- [课程群聊详情](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/groupsessiondetailwidget.cpp)
- [课程客户端好友协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/proto/friend.proto)
- [课程客户端通知协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/proto/notify.proto)

课程源码只用于个人学习核对；本项目后续提交保持原创分层实现。
