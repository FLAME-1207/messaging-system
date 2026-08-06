# 好友管理 RPC 协议学习说明

> 核对基线：学习记录已提交到本项目 `master@7d04118`，当前实现分支为 `feature/friend-proto`；最近一次 Ubuntu 22.04 完整回归仍为 CTest 73/73，新增后的 77/77 尚待实测。老师仓库固定提交为 `0238559de87edc8abf2206df2144abecde98c8b3`。协议、生成接线和契约测试初版已经完成，尚未实现好友服务，也未接入数据库、搜索、网关或 Qt 工程。

## 1. 好友协议在系统中的位置

`friend.proto` 不只负责“好友列表”。它同时描述三组业务：

1. 好友关系：列表、搜索、申请、处理申请、删除；
2. 待处理事件：查询别人发给我的好友申请；
3. 聊天会话：查询会话列表、创建群聊、查询会话成员。

```mermaid
flowchart LR
    UI["Qt Widgets 界面"] -->|"调用异步方法"| DC["DataCenter 本地缓存"]
    DC --> NC["NetClient"]
    NC -->|"HTTP + Protobuf 正文；Qt 填 session_id"| GW["网关"]
    GW -->|"Redis 鉴权并覆盖 user_id"| FS["FriendService brpc"]
    FS --> DB["MySQL 好友/申请/会话"]    FS --> ES["Elasticsearch 用户搜索"]
    FS --> US["用户服务补 UserInfo"]
    FS --> MS["消息服务补最近一条消息"]
    FS --> GW
    GW -->|"HTTP 响应"| NC
    GW -->|"WebSocket 在线通知"| NC
    NC -->|"更新缓存并 emit 信号"| DC
    DC -->|"槽函数重绘"| UI
```

必须先区分三个结果：

- 好友服务 RPC 成功：该次业务处理返回 `success == true`；
- HTTP/Protobuf 结果可用：Qt 收到响应，而且正文能按正确的响应类型解析；
- WebSocket 通知送达：某个在线客户端另外收到了状态变化。

课程网关没有通知送达确认。好友 RPC 成功不保证对方在线，也不保证对方界面已经更新。

## 2. 权威资料与 schema 总览

| 用途 | 固定提交中的路径 | 作用 |
|---|---|---|
| 服务端 canonical | `code/server/proto/friend.proto` | 本项目后续实现与契约测试的权威版本 |
| Qt wire 契约 | `code/client/ChatClient/proto/friend.proto` | 核对 Qt 生成类型和跨端兼容性 |
| 公共结构 | 两端各自的 `proto/base.proto` | 提供 `UserInfo`、`ChatSessionInfo` 和 `MessageInfo` |
| 好友服务 | `code/server/friend/source/friend_server.hpp` | 证明 9 个 RPC 的真实职责和依赖 |
| 网关 | `code/server/gateway/source/gateway_server.hpp` | 证明 Redis 鉴权、HTTP 路由、brpc 调用和通知职责 |
| Qt 网络层 | `code/client/ChatClient/network/NetClient.cpp/.h` | 证明异步 HTTP、QtProtobuf 解析和 WebSocket 处理 |
| Qt 缓存/UI | `model/datacenter.*`、`mainwidget.cpp`、相关对话框 | 证明缓存更新、信号槽和界面刷新链 |

服务端主协议的精确统计为：

- package：`bite_im`；
- import：`base.proto`；
- option：`cc_generic_services = true`；
- 19 个 message、73 个字段；
- 21 个 proto3 optional、6 个 repeated、0 个 map、0 个显式 oneof；生成描述符中的 optional synthetic oneof 不计入 schema 的显式 oneof；
- 1 个 service、9 个 RPC。

Qt 主协议有相同的 19 个 message、73 个字段、6 个 repeated 和 9 个 RPC，但只有 20 个 optional。`friend.proto` 文件自身的唯一差异正是少掉的这一处 optional：

```proto
// 服务端
optional string event_id = 1;

// Qt
string event_id = 1;
```

二者字段号和 wire type 相同，因此可以互相解析；但 Qt 只能得到字符串值，不能区分“服务端没有设置”与“服务端显式设置为空字符串”。服务端版本是后续实现时的 canonical。

`friend.proto` 还导入了两端各自的 `base.proto`，所以完整依赖闭包并非完全相同：服务端 `FileMessageInfo.file_size/file_name` 是 optional，Qt 中是普通字段；Qt 还额外定义了本链路未使用的 `Message` 包装消息。好友会话列表的 `prev_message` 若嵌套文件消息，Qt 会丢失这两个字段的 presence 区分。`UserInfo` 和 `ChatSessionInfo` 本身的字段契约一致。

## 3. 九组请求的精确字段

每种请求都有独立的消息类型。虽然都包含身份字段，但 `session_id` 和 `user_id` 的字段号并不统一，不能把某个固定 tag 当成所有请求的身份字段。

| 请求 | 字段（编号、类型） | 业务输入 |
|---|---|---|
| `GetFriendListReq` | `1 string request_id`；`2 optional string user_id`；`3 optional string session_id` | 无额外输入 |
| `FriendRemoveReq` | `1 string request_id`；`2 optional string user_id`；`3 optional string session_id`；`4 string peer_id` | 要删除的好友 |
| `FriendAddReq` | `1 string request_id`；`2 optional string session_id`；`3 optional string user_id`；`4 string respondent_id` | 被申请人 |
| `FriendAddProcessReq` | `1 string request_id`；`2 string notify_event_id`；`3 bool agree`；`4 string apply_user_id`；`5 optional string session_id`；`6 optional string user_id` | 申请事件、同意/拒绝、申请人 |
| `GetPendingFriendEventListReq` | `1 string request_id`；`2 optional string session_id`；`3 optional string user_id` | 无额外输入 |
| `FriendSearchReq` | `1 string request_id`；`2 string search_key`；`3 optional string session_id`；`4 optional string user_id` | 搜索词 |
| `GetChatSessionListReq` | `1 string request_id`；`2 optional string session_id`；`3 optional string user_id` | 无额外输入 |
| `ChatSessionCreateReq` | `1 string request_id`；`2 optional string session_id`；`3 optional string user_id`；`4 string chat_session_name`；`5 repeated string member_id_list` | 群名和成员 ID 列表 |
| `GetChatSessionMemberReq` | `1 string request_id`；`2 optional string session_id`；`3 optional string user_id`；`4 string chat_session_id` | 目标会话 |

表中的字符串若未标 `optional`，就是普通 proto3 scalar。它们未设置时仍可被解析为默认空字符串；`agree` 未设置时可被解析为默认 `false`。Protobuf 不会据此判断请求是否合法。

`ChatSessionCreateReq.member_id_list` 的课程注释明确要求包含创建者本人。Qt 的 `ChooseFriendDialog::generateMemberList()` 会先加入自己的 ID，再加入勾选的好友，并在界面层要求总人数至少为 3；服务端实现既不会自动补创建者，也不会重复执行这个最小人数校验。

## 4. 九组响应与嵌套结构

九种响应都以相同的前三个字段开头：

```proto
string request_id = 1;
bool success = 2;
string errmsg = 3;
```

它们的第 4 个字段或“没有第 4 字段”决定了真正的业务结果：

| 响应 | 额外字段 | 含义 |
|---|---|---|
| `GetFriendListRsp` | `4 repeated UserInfo friend_list` | 完整好友资料 |
| `FriendRemoveRsp` | 无 | 删除结果 |
| `FriendAddRsp` | `4 string notify_event_id` | 新建申请事件 ID |
| `FriendAddProcessRsp` | `4 optional string new_session_id` | 同意后创建的单聊会话 ID |
| `GetPendingFriendEventListRsp` | `4 repeated FriendEvent event` | 待处理申请 |
| `FriendSearchRsp` | `4 repeated UserInfo user_info` | 搜索结果 |
| `GetChatSessionListRsp` | `4 repeated ChatSessionInfo chat_session_info_list` | 单聊和群聊列表 |
| `ChatSessionCreateRsp` | `4 optional ChatSessionInfo chat_session_info` | 网关内部通知所需的新会话资料 |
| `GetChatSessionMemberRsp` | `4 repeated UserInfo member_info_list` | 会话成员资料 |

`FriendEvent` 的字段是：

```proto
message FriendEvent {
    optional string event_id = 1;
    UserInfo sender = 3;
}
```

字段号 2 空缺。协议兼容性由字段号决定，不能把 `sender` 擅自改成 2。当前 schema 没有写 `reserved 2`，也没有说明它过去的含义；后续实现应保留现有编号，不凭猜测填补空位。

`base.proto` 中两种嵌套结构尤其重要：

- `UserInfo`：用户 ID、昵称、签名、手机号和头像；
- `ChatSessionInfo`：`single_chat_friend_id`、会话 ID、会话名、optional 最近消息和 optional 头像。

单聊会设置 `single_chat_friend_id`，群聊不设置；新会话可以没有 `prev_message`。这些是 presence 语义，不应使用空对象或伪造消息来代替“没有”。

## 5. RPC、HTTP 与实际依赖

Qt 不创建 `FriendService_Stub`。Qt 只把请求消息序列化成 HTTP POST body；网关才通过 brpc Stub 调用好友服务。下表九条客户端路径全部使用 POST。

| brpc RPC | Qt 使用的 HTTP 路径 | 好友服务主要依赖 |
|---|---|---|
| `GetFriendList` | `/service/friend/get_friend_list` | 好友关系表、用户服务 |
| `FriendRemove` | `/service/friend/remove_friend` | 好友关系、单聊会话和成员表 |
| `FriendAdd` | `/service/friend/add_friend_apply` | 好友关系、申请表 |
| `FriendAddProcess` | `/service/friend/add_friend_process` | 申请、关系、会话和成员表 |
| `FriendSearch` | `/service/friend/search_friend` | 好友关系、Elasticsearch、用户服务 |
| `GetChatSessionList` | `/service/friend/get_chat_session_list` | 会话表、用户服务、消息服务 |
| `ChatSessionCreate` | `/service/friend/create_chat_session` | 会话和成员表 |
| `GetChatSessionMember` | `/service/friend/get_chat_session_member` | 成员表、用户服务 |
| `GetPendingFriendEventList` | `/service/friend/get_pending_friend_events` | 申请表、用户服务 |

课程配置中的实际 Etcd 服务名是 `/service/friend_service`，不是 Qt proto 顶部注释中的 `/service/friend`。HTTP 路径、Etcd 服务名和 Protobuf service 全名是三种不同的名字，不能互相替代。

用户服务为资料补头像时会间接调用文件服务；固定课程实现即使本批没有头像 ID、甚至用户结果为空，也仍会选择并调用文件服务。`GetChatSessionList` 会对每个会话顺序调用一次消息服务的 `GetRecentMsg(msg_count = 1)`，用来填 `prev_message`；这是好友服务调用消息存储协议的唯一位置。

## 6. 身份字段的可信流向

正常外部请求遵循：

```text
Qt 设置 session_id
→ 网关使用 Redis 查询登录用户
→ 网关覆盖请求中的 user_id
→ 好友服务只使用可信 user_id 执行业务
```

因此：

- Qt 传来的 `user_id` 不能直接相信，否则用户可以冒充别人；
- `optional user_id` 能区分“未设置”和“显式空字符串”，但两种状态都可能成功反序列化；
- Redis 登录校验只证明“当前用户是谁”，不自动证明他有权查询某个 `chat_session_id`；
- `peer_id`、`respondent_id`、`apply_user_id`、`chat_session_id` 和 `member_id_list` 仍来自客户端，必须在业务层校验；
- 好友服务 brpc 入口本身没有服务间认证；后续若允许网关以外的调用者访问，还需要单独设计可信调用边界。

## 7. 四条核心业务链

### 7.1 搜索与发起申请

1. Qt 提交 `FriendSearchReq.search_key`；
2. 好友服务取得自己的好友集合，并把自己也放入排除集合；
3. Elasticsearch 按用户 ID、手机号或昵称搜索候选人；
4. 用户服务补完整 `UserInfo`，返回 `FriendSearchRsp`；
5. 用户点击“添加好友”，Qt 提交 `FriendAddReq.respondent_id`；
6. 好友服务检查关系和同方向重复申请，写入申请并生成事件 ID；
7. 网关返回 `FriendAddRsp`，并尽力通过 WebSocket 通知在线的被申请人。

`success == true` 且搜索列表为空是合法结果，表示搜索完成但没有候选人。`repeated` 保留生产者给出的顺序和重复项，但不规定“相关度顺序”；课程实现经过 `unordered_map` 后，最终顺序并不稳定。

### 7.2 查询与处理申请

1. 被申请人调用 `GetPendingFriendEventList` 拉取待处理申请；
2. 理想契约中，每项 `FriendEvent` 应同时包含 `event_id` 和申请人 `sender`；
3. 同意或拒绝时提交 `FriendAddProcessReq`；
4. 同意：删除申请、新增双向好友关系、创建单聊会话并加入双方；
5. 拒绝：删除申请，不创建关系和会话；
6. 网关把处理结果通知申请人；同意时还把新会话通知双方。

`FriendAddProcessRsp.new_session_id` 是网关构造会话通知需要的内部结果，Qt 不应把它当作更新界面的唯一来源。

### 7.3 删除好友

1. 当前用户提交 `FriendRemoveReq.peer_id`；
2. 好友服务删除双向关系和对应单聊会话成员；
3. 发送方在 HTTP 成功后从本地好友列表、单聊列表删除对方；
4. 网关尽力通过 WebSocket 通知在线的另一方做同样更新。

课程实现没有同时删除消息存储中的历史消息。协议也没有规定删除好友后历史消息保留多久，这需要在正式业务设计时另行确认。

### 7.4 会话列表、群聊创建与成员查询

- `GetChatSessionList` 组合单聊、群聊、单聊对方资料和最近一条消息；最近消息补充失败时，课程实现仍可能返回成功，只是不设置对应 `prev_message`。
- `ChatSessionCreate` 用于创建群聊。请求的成员列表应包含创建者；响应中的 `chat_session_info` 主要供网关生成 WebSocket 通知。
- 网关发送群聊通知后，会清除 HTTP 响应中的 `chat_session_info`；Qt 的会话列表主要依靠 WebSocket 新会话通知更新。
- `GetChatSessionMember` 返回完整成员资料。登录成功不等于有权查询任意会话，正式实现必须校验请求人确实是该会话成员。

## 8. Qt 初学者：一次请求是怎样回到界面的

Qt 中可以先记住三个角色：

- `NetClient`：负责 HTTP、WebSocket 和 Protobuf；
- `DataCenter`：集中保存好友列表、申请列表、会话列表和成员列表；
- Widget/Dialog：显示数据，并通过信号槽等待异步结果。

以搜索好友为例：

```text
用户点击搜索按钮
→ AddFriendDialog 连接 searchUserDone 槽函数
→ DataCenter::searchUserAsync
→ NetClient 构造 FriendSearchReq 并 POST
→ Qt 事件循环继续运行，窗口不会等待在原地
→ QNetworkReply 发出 finished
→ 处理网络错误、Protobuf 响应和业务 success
→ DataCenter 替换搜索结果缓存
→ emit searchUserDone
→ AddFriendDialog 的槽函数读取缓存并重绘列表
```

“信号”可以理解为对象发出的事件，“槽”是收到事件后执行的函数。`connect()` 建立二者的关系；Qt 事件循环负责在事件到达时调用槽函数。

`QNetworkReply::finished` 只表示这次网络请求已经结束，可能成功，也可能失败。完整判断至少应分为：

1. 网络层：`QNetworkReply::error() == NoError`；
2. Protobuf 层：`deserialize()` 确实成功；
3. 业务层：响应 `success == true`；
4. 契约层：响应类型正确，字段组合和 request ID 合理；
5. 本地层：缓存更新成功并发出对应信号；
6. 通知层：若还依赖 WebSocket，通知是否真的到达并被处理。

课程 `handleHttpResponse<T>()` 检查了网络错误和 `success`，但调用 `deserialize()` 后没有检查返回结果。后续自己的 Qt 客户端不能直接照搬这一点。

### 8.1 本地缓存怎样变化

| 操作 | HTTP 成功后的本地变化 | WebSocket 变化 |
|---|---|---|
| 获取好友/申请/会话/成员 | 替换相应缓存并发出完成信号 | 无 |
| 发申请 | 只发完成信号和提示 | 被申请人的申请列表头插一项 |
| 同意申请 | 从申请列表删除并把申请人加入好友列表 | 申请人的好友列表加入处理人；双方加入新单聊会话 |
| 拒绝申请 | 从申请列表删除 | 申请人收到拒绝提示 |
| 删除好友 | 发送方删除好友和对应单聊 | 对方收到删除通知后删除本地数据 |
| 创建群聊 | HTTP 成功只显示“请求已发送” | 在线成员把新会话插入会话列表 |

这也说明“服务器状态”和“某一份 Qt 内存缓存”不是同一个东西。WebSocket 丢失、客户端尚未加载缓存或进程重启后，都需要重新拉取列表来恢复状态。

课程 `DataCenter` 还用指针和 key 表达加载状态：好友、申请、会话列表为 `nullptr` 表示尚未成功加载；成功响应的空 repeated 会创建一个非空但长度为 0 的列表，表示“加载成功但没有数据”。成员缓存同理：`QHash` 中没有会话 key 表示未加载，有 key 但列表为空表示成功加载到 0 个成员。HTTP 失败会保留旧缓存并且不发完成信号。

## 9. Protobuf 能保证什么，不能保证什么

Protobuf 能保证字段按约定的编号和 wire type 编解码，也能拒绝部分损坏或截断的二进制载荷。它不会自动拒绝：

- 自己添加自己；
- 空搜索词、空好友 ID、空会话 ID 或空群名；
- 不存在的用户；
- 重复成员、空成员列表或创建者不在群里；
- 非成员查询某个会话的成员；
- `agree == false` 却携带非空新会话 ID；
- `success == true` 同时带非空 `errmsg`；
- repeated 中的重复项和不符合产品要求的顺序。

所以验证仍按层分工：

- Protobuf 解析器拒绝损坏的 wire 数据；
- 网关负责登录身份和外部请求边界；
- 好友服务负责关系、事件、成员和会话的业务合法性；
- Qt 对服务端响应做防御性检查，不因“能解析”就假设业务正确。

## 10. 课程固定实现中的偏差与风险

下面是固定提交的真实行为，不是应该复制的协议要求。本阶段只记录，后续实现时再逐项设计测试和修正。

1. **申请事件 ID 没有闭环**：`FriendAdd` 创建 ID，但实时通知不带 ID；待处理列表也只填 `sender`；`FriendAddProcess` 读取 ID 后不用，只按申请人和被申请人处理。
2. **Qt 处理申请时响应类型写错**：同意和拒绝实际应解析 `FriendAddProcessRsp`，课程 Qt 却解析成 `FriendAddRsp`。两者前三个字段相同，第 4 字段又都是 string wire type，所以当前代码可能表面可用，但语义错误，后续演进很危险。
3. **Qt 没有发送事件 ID**：申请列表缓存只保存 `UserInfo`，同意/拒绝请求没有设置 `notify_event_id`；它之所以仍可能成功，只因为课程服务端忽略该字段。
4. **拒绝也显式设置空会话 ID**：服务端拒绝路径仍调用 `set_new_session_id("")`，因此是“字段存在且为空”，不是“字段未设置”。
5. **群创建依赖客户端带自己**：服务端不校验也不自动加入创建者；空列表、重复成员、不存在成员和人数上限也未校验。
6. **成员查询缺少授权**：服务端不验证当前用户属于目标会话。
7. **多步数据库写入不原子**：申请、关系、会话和成员跨多个事务，中途失败可能留下部分状态。
8. **部分数据库异常被折叠为空结果**：上层可能返回 `success == true` 的空列表，无法区分“没有数据”和“查询失败”。
9. **列表顺序不稳定**：多个结果经过 `unordered_set/unordered_map`，SQL 也没有统一 `ORDER BY`；Protobuf 只保留服务端最终插入顺序。
10. **会话最近消息是最佳努力**：每个会话串行做一次消息 RPC；某一项失败不会让整个列表失败，只会缺少 `prev_message`。
11. **网关有一次错误的空指针检查**：取得申请人资料后重复检查了处理人响应，申请人响应为空时可能继续解引用。
12. **WebSocket 是尽力推送**：离线、无连接或发送后未确认都不回滚已经成功的好友 RPC。
13. **“添加好友”按钮过早显示已申请**：课程 Qt 在服务器结果返回前就禁用按钮并改文字，失败时没有恢复路径。
14. **WebSocket 依赖缓存已加载**：申请、好友或会话列表为空指针时，课程 Qt 会记录日志并丢弃这次本地更新；重新拉取才可能恢复。
15. **异步响应缺少关联和失败信号**：Qt 不核对响应 `request_id`，连续搜索或重复拉取时，晚到的旧响应可能覆盖新缓存；失败通常只写日志，不发带错误原因的 UI 信号。
16. **WebSocket 缺少防御性处理**：课程 Qt 同样忽略通知反序列化结果，直接头插且不按用户、会话或通知 ID 去重，也没有可靠的断线重连与补拉。
17. **好友申请校验不足**：课程服务不阻止自加好友，不先确认目标用户存在，也没有正确解决反向交叉申请和并发重复申请；申请对缺少数据库唯一约束。
18. **网关用户资料检查不完整**：辅助函数只检查 brpc 传输失败，没有检查用户服务响应的 `success`，业务失败也可能被当作有效资料继续使用。

## 11. 当前契约测试锁定了什么

`feature/friend-proto` 已新增 4 项核心契约测试，当前锁定：

- package、`base.proto` import、19 个消息、73 个字段总数、21 个 optional、6 个 repeated 和 9 个 RPC；
- 九种请求中不同编号的 `session_id/user_id`，防止误以为身份字段 tag 固定；
- `FriendEvent.event_id` 的 presence、字段号 2 空缺和 `sender = 3`；
- `new_session_id`、`chat_session_info`、`prev_message` 等嵌套或 scalar presence；
- 成功空搜索列表，以及 6 个 repeated 字段的形状、插入顺序和重复项；
- 单聊/群聊会话、`prev_message`、发送者、消息 oneof 和含零字节头像的完整嵌套往返；
- 正常成功、正常失败、矛盾但可解析的业务组合，以及截断载荷解析失败；
- Qt 的 `event_id` 普通 string 与服务端 optional string 的 wire 兼容边界；
- `FriendAddRsp` 与 `FriendAddProcessRsp` 必须按真实类型使用，不能因为当前 wire 形状相似就混用。

描述符中的显式 optional 会生成 synthetic oneof；测试按 `proto3_optional` 和 `containing_oneof()` 一起核对，保证普通字段没有被误放进真实 oneof。上述内容仍只是协议测试，不代表好友业务、MySQL、Elasticsearch、Redis、Etcd、网关、WebSocket 或 Qt 已经实现。

## 12. 本阶段理解题

请先用自己的话回答，不需要背字段表：

1. Qt 为什么只应提交 `session_id`，网关为什么还要覆盖 `user_id`？`optional user_id` 为什么不能替代鉴权？
2. 理想的好友申请处理为什么同时需要 `notify_event_id` 和 `apply_user_id`？课程 Qt 没有提交事件 ID 却仍可能成功，真正原因是什么？
3. 创建群聊时为什么 `member_id_list` 必须包含创建者？HTTP 返回 `success == true` 后，为什么 Qt 的会话列表仍可能暂时看不到新群聊？
4. `QNetworkReply::finished` 之后，至少还要依次确认哪些层次，才能安全地更新 DataCenter 并通知界面？课程 Qt 的申请处理响应类型具体错在哪里？

## 13. 实现状态与验证边界

- 学习验收记录已提交并推送到 `master@7d04118`，当前实现分支为 `feature/friend-proto`；
- `proto/rpc/friend.proto` 去掉注释和空白后与老师服务端固定提交 `0238559` 完全一致；
- CMake 已增加 `im_rpc_friend_proto` / `im::rpc_friend_proto`，并锁定两个 proto 查找根、optional 实验开关、公共协议生成依赖和链接传播；
- 4 项测试覆盖协议统计、关键字段、代表性 optional、申请处理响应类型、repeated、嵌套会话、业务非法组合和截断载荷；
- 已删除 73 条字段逐项硬编码和同类路径的重复测试，保留最能防止协议回退的检查；
- Windows 当前缺少 CMake、Ninja、protoc 和生成头文件，因此没有在本机声称编译或 CTest 通过；Linux 已通过基线仍是 73/73，新增后 77/77 只是待验证预期；
- 用户已完成精简版代码阅读；下一步提交推送功能分支并在 Ubuntu 22.04 执行正式干净构建。
