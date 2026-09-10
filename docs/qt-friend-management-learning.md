# Qt-9 好友申请处理、删除与实时通知学习说明

> 审计与实现日期：2026-09-10。课程事实以老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 为准；项目事实以 `master@f00a0b5`、当前公共协议和服务器实现为准。用户确认 `1A + 2A` 后，Qt-9 已在统一功能分支完成生产实现与 Windows 自动验收，当前等待云端双账号真实验收。

## 1. Qt-9 在完整链路中的位置

Qt-8 已经完成“看到好友、搜索陌生人、发送申请”。Qt-9 补上好友关系真正发生变化的另一半：

```text
账号 A 发送申请
  -> 账号 B 拉取或实时收到待处理申请
  -> B 同意 / 拒绝
  -> 同意时 A、B 的好友列表收敛到新关系
  -> 任一方删除好友
  -> 双方好友列表收敛到已删除状态
```

本阶段只负责好友域。服务器在同意申请时还会创建单聊会话并推送 `CHAT_SESSION_CREATE_NOTIFY`，但会话列表和群聊属于 Qt-10；Qt-9 只安全识别并暂缓该通知，不提前建立会话页面。

## 2. 三条 HTTP 路由与可信身份

Qt-9 使用三条已存在的受保护路由：

| 用户动作 | HTTP 路由 | Qt 提交 | 网关与好友服务的真实行为 |
|---|---|---|---|
| 拉取待处理申请 | `/service/friend/get_pending_friend_events` | `session_id` | 网关用 Redis Session 覆盖 `user_id`；好友服务返回事件 ID 和申请人资料 |
| 同意或拒绝 | `/service/friend/add_friend_process` | `session_id`、`notify_event_id`、`apply_user_id`、`agree` | 服务端按事件 ID、申请人和当前处理人三者共同授权；同意时创建关系及单聊会话 |
| 删除好友 | `/service/friend/remove_friend` | `session_id`、`peer_id` | 服务端先删除双向好友关系，再独立删除对应单聊会话及成员 |

Qt 不发送可信的当前用户 ID。网关从 Session 得到身份并覆盖客户端自报字段，这解决“你是谁”；好友服务仍要用事件 ID 和申请人 ID 判断“你是否有权处理这条申请”。

## 3. 课程实现与本项目契约不能混用

老师客户端把待处理申请只保存成 `UserInfo`，处理时没有提交事件 ID，并把 `FriendAddProcessRsp` 错误解析为 `FriendAddRsp`。它之所以可能运行，是因为课程服务端忽略了事件 ID，而且两个响应的前几个 wire 字段碰巧兼容。

本项目已经修正这条链：

- `FriendAdd` 生成并返回非空事件 ID；
- 网关把事件 ID 放入好友申请通知；
- `GetPendingFriendEventList` 返回 `FriendEvent.event_id + sender`；
- `FriendAddProcess` 必须按事件 ID 加载申请，并同时核对申请人和当前处理人；
- Qt 必须解析真正的 `FriendAddProcessRsp`，不能依赖错误类型恰好可解析。

因此 Qt-9 的申请模型必须以 `event_id` 为稳定键，`apply_user_id` 只是事件携带的业务参与者，二者都不可省略。

## 4. 三类 WebSocket 通知

`RealtimeController` 当前在鉴权完成后只转交原始二进制帧。Qt-9 才开始解析 `NotifyMessage`，并同时校验 `notify_type`、oneof 分支和必需字段：

| 通知 | 接收者 | 载荷 | Qt-9 动作 |
|---|---|---|---|
| `FRIEND_ADD_APPLY_NOTIFY` | 被申请人 | `notify_event_id` + 申请人 `UserInfo` | 按事件 ID 幂等加入待处理申请 |
| `FRIEND_ADD_PROCESS_NOTIFY` | 申请人 | `notify_event_id` + `agree` + 处理人 `UserInfo` | 同意则按用户 ID 加入好友；拒绝只显示结果，不添加好友 |
| `FRIEND_REMOVE_NOTIFY` | 被删除方 | 删除者 `user_id` | 按用户 ID 幂等移除好友 |

Protobuf“能够反序列化”不等于通知合法。例如类型写好友申请、oneof 却携带删除载荷，wire 层仍可能解析成功。Qt 必须拒绝这种类型与分支不匹配的通知，但不应因为一条坏业务通知直接断开已鉴权连接。

## 5. 为什么不能简单地“收到通知就改 QList”

初始 HTTP 快照和 WebSocket 通知是两条并发异步链路。下面这个顺序会让朴素实现丢数据：

```text
发起好友列表请求
  -> 收到“新增好友 B”通知并插入 B
  -> 较早生成的 HTTP 快照返回，其中还没有 B
  -> 直接替换列表，B 被旧快照覆盖
```

反过来也一样：用户刚删除好友，迟到的旧快照可能又把他加回来。因此 Qt-9 需要“快照 + 增量覆盖层”而不是无条件替换：

- 待处理申请以 `event_id` 去重；好友以 `user_id` 去重；
- 每次列表请求记录代际，只接纳当前账号、当前代际的响应；
- 请求在途期间收到的新增、删除和已处理事件保留为增量与墓碑；
- 快照返回后先构建权威基底，再合并该代际期间的增量与墓碑；
- 重复或乱序通知变成幂等 upsert/remove，不产生重复行，也不让旧数据复活；
- 注销、Session 失效或切换账号时同时清空快照、增量、墓碑和提示状态。

“墓碑”不是数据库删除标记，只是客户端暂存的“这个键已经被当前更新删除”，用于挡住迟到快照。

## 6. HTTP 成功与通知送达的关系

WebSocket 是尽力推送，没有 ACK、离线补发或可靠回放。正确的职责分配是：

- 当前用户点击同意/拒绝：以本次 `FriendAddProcessRsp.success` 为准，成功后立即移除本地申请；同意时把申请人幂等加入本地好友列表；
- 当前用户点击删除：以 `FriendRemoveRsp.success` 为准，成功后立即移除本地好友；
- 对方客户端：在线时通过通知尽快更新，离线或丢通知时靠下次登录、重连后的查询或手动刷新恢复；
- 通知失败不能把已经成功的 HTTP/数据库操作改判为失败；
- 本地立即更新不是凭空乐观成功，必须等服务器业务成功后才发生。

## 7. 现有 Qt 基线与需要扩展的边界

| 组件 | Qt-8 基线 | Qt-9 已完成扩展 |
|---|---|---|
| `FriendService/FriendApi` | 好友列表、搜索、发送申请 | 拉取申请、处理申请、删除好友及正确响应类型映射 |
| `FriendController` | 好友快照、搜索代际、发送状态、跨账号清理 | 申请状态机、好友/申请增量与墓碑合并、删除状态、通知幂等入口 |
| `RealtimeController` | 首帧鉴权、Ready 后转交原始二进制帧 | 保持传输职责；由独立 `FriendNotificationRouter` 校验和分派好友通知 |
| `FriendPage` | 好友列表、搜索入口、只读好友详情 | “好友列表 / 新的朋友”常驻视图、行内同意拒绝、失败重试和计数 |
| `UserDetailDialog` | 候选用户发送申请 | 现有好友删除确认、在途禁用、失败恢复与成功关闭 |
| `AppWindow/main` | Ready 后加载资料与好友并组装四层对象 | 组装通知分派器，并在 Ready 后同时加载好友与待处理申请 |

通知解析建议单独建立好友域分派器，而不是把 Protobuf 业务判断塞进 `RealtimeController`。这样实时控制器继续只负责连接生命周期，好友控制器只接收已经校验过的领域事件。

## 8. 界面与状态建议

推荐在现有好友内容区增加“好友 / 新的朋友”两个稳定视图，而不是每次打开临时窗口：

- 好友视图保留现有列表、搜索和重试；
- 新的朋友视图显示待处理申请，每行提供“同意 / 拒绝”；
- 行内按钮提交后进入 busy，避免重复点击；失败保留该行并允许重试；成功移除该申请；
- 好友详情在好友身份下提供“删除好友”，点击后先二次确认；
- 删除请求在途时禁用按钮，失败恢复，成功后关闭详情并移除列表项；
- 页面上的提示只表达当前动作，不跨弹窗、跨账号残留。

## 9. 单一阶段的代码预算与内部实施顺序

原路线把全部内容估为 450～600 行，低估了三条 API、申请模型/页面、通知解析、并发合并与测试接线。用户于 2026-09-10 明确选择：**Qt-9 保持一个完整阶段，不拆分为两个子阶段**。

Qt-9 将使用一个 `feature/qt-friend-management` 分支，一次性完成申请处理、删除和三类实时通知，最终统一做 Windows 自动测试与云端双账号验收。为了让实现仍然容易检查，开发按以下依赖顺序推进，但这些只是同一阶段内部步骤：

1. 扩展 `FriendService/FriendApi`，接入申请列表、申请处理和删除三条 HTTP 路由；
2. 扩展好友控制器和申请领域模型，完成拉取、同意、拒绝、失败重试与跨账号清理；
3. 在好友内容区增加“新的朋友”视图，并在好友详情增加删除确认与异步状态；
4. 新增独立通知解析/分派器，校验通知类型、oneof 和必需字段；
5. 完成好友与申请的增量、墓碑、重复/乱序合并及刷新恢复；
6. 统一补齐 3～4 组高价值测试、CMake 接线、Windows 验收和云端双账号验收。

综合现有 Qt-8 分层和必需状态，Qt-9 预计新增 **850～1,200 行手写生产代码**。这不是为了凑行数，而是提前暴露真实体量；测试、文档和自动生成代码不计入生产代码。预计超过 1,300 行时先向用户报告新增来源和实际文件分布，由用户决定是否调整范围，不自动把 Qt-9 改成两个阶段。

## 10. 冻结的最小测试计划

1. **API 契约**：申请列表成功/空结果、处理/删除业务失败、畸形响应、事件 ID 或用户 ID 缺失；确认处理响应使用 `FriendAddProcessRsp`。
2. **控制器状态**：同意、拒绝、删除成功与失败重试；重复点击被拦截；注销后迟到响应不能污染新账号。
3. **通知与乱序**：重复通知、通知先于初始列表、处理/删除先于迟到快照、类型与 oneof 不匹配；最终列表无重复且被删除项不复活。
4. **界面闭环**：好友/申请视图切换，行内 busy 与错误恢复，删除二次确认；成功状态不会跨对话框或跨账号残留。

Windows 自动验收已使用 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-friend-management -BuildJobs 2` 完成 `--fresh` 配置、完整 Release 构建与 CTest 16/16，0 失败；16 个测试程序、9 份协议生成代码和客户端 EXE 门禁全部通过。下一步做云端双账号验证：B 处理 A 的申请、双方好友列表收敛、任一方删除后双方收敛，并补测重启后的查询恢复。

## 11. 明确不做

- 不修改公共 Protobuf、网关或好友服务；发现真实契约缺陷时先停止并记录。
- 不实现聊天会话列表、群聊、历史消息、消息发送或五类通知的会话/消息 UI。
- 不实现可靠通知 ACK、离线队列、自动无损重连或服务器事务补偿。
- 不顺手重做完整主窗口视觉；只补充 Qt-9 必需的控件状态与现有 QSS。
- 不把课程错误的响应类型、缺失事件 ID 或缓存丢通知行为复制进项目。

## 12. 已确认的两项选择

### 选择 1：申请列表放在哪里

- **1A（已选择）**：在好友内容区增加“好友 / 新的朋友”两个常驻视图。申请可随时返回查看，状态不依赖临时弹窗，也更接近完整客户端结构。
- **1B**：使用独立模态申请窗口。代码入口直观，但窗口关闭后的状态反馈和实时新增申请更难持续呈现。

### 选择 2：成功后的本地更新方式

- **2A（已选择）**：HTTP 成功后立即做幂等本地更新；通知与在途快照通过增量/墓碑合并，重连和手动刷新再做权威校准。反馈快，也能覆盖通知缺失和乱序。
- **2B**：每次处理或删除成功后都等待完整列表重新拉取，再更新页面。状态模型较简单，但交互更慢，二次查询失败时会出现“操作已成功但页面仍旧”的模糊状态。

用户已于 2026-09-10 确认 `1A + 2A`，统一的 `feature/qt-friend-management` 功能分支已创建；申请处理、删除和三类通知全部完成并统一验收后，Qt-9 才能关闭。

## 13. 本轮实现结果

- 新增待处理申请领域模型与三条 Qt HTTP API，处理响应严格使用 `FriendAddProcessRsp`；
- 新增独立 `FriendNotificationRouter`，同时校验通知枚举、oneof 分支和必需字段；坏通知只报告并忽略，不切断实时连接；
- 好友和申请分别以用户 ID、事件 ID 为键；每次快照记录起始修订，只合并请求期间到达的增量与墓碑，下一次成功刷新再回收旧覆盖层；
- HTTP 业务成功后立即更新当前操作者界面，失败保留原列表和重试入口；对方在线时由三类通知幂等收敛；
- 1A 界面采用“好友列表 / 新的朋友”常驻标签，支持申请计数、同意、拒绝、好友删除确认和实时结果提示；
- 本轮新增手写生产代码 1,196 行，位于 850～1,200 行预算内；测试和文档不计入生产代码；
- Windows Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建及 CTest 16/16 已通过，云端双账号验收尚未执行。

## 14. 来源

课程固定提交：

- [老师 Qt 工程](https://gitee.com/bitedu-tech/cpp-chatsystem/tree/0238559/code/client/ChatClient)
- [老师客户端数据中心](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [老师客户端网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- [老师主窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/mainwidget.cpp)
- [老师好友服务](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/friend/source/friend_server.hpp)
- [老师网关好友路由与通知](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.hpp)

本项目事实入口：

- [`proto/rpc/friend.proto`](../proto/rpc/friend.proto)
- [`proto/rpc/notify.proto`](../proto/rpc/notify.proto)
- [`docs/friend-protocol.md`](friend-protocol.md)
- [`docs/notify-protocol.md`](notify-protocol.md)
- [`docs/friend-service.md`](friend-service.md)
- [`docs/qt-friend-discovery-learning.md`](qt-friend-discovery-learning.md)

课程源码只用于个人学习核对；后续实现保持原创分层，不复制完整课程客户端。
