# 网关协议整理学习说明

> 权威基线：老师仓库固定提交 `0238559` 的服务端 `code/server/gateway/source/{gateway_server.hpp,gateway_server.cc,connection.hpp}`、`code/server/proto/gateway.proto`、`code/server/conf/gateway_server.conf` 与 Qt `code/client/ChatClient/network/NetClient.{h,cpp}`。本文保留阶段 1 的协议整理结论；阶段 8 已按 `docs/gateway-service.md` 进入 `1A + 2A` 网关实现。

## 1. 它在系统中的位置

网关是整个系统唯一面向客户端的出入口，Qt 不直接调用任何业务子服务：

```text
Qt ──HTTP(POST protobuf)──→ 网关 ──brpc──→ 用户/文件/语音/转发/存储/好友 6 个子服务
Qt ──WebSocket 长连接───→ 网关 ←────── 业务成功后的实时通知
```

网关同时开两个端口：**HTTP 9000**（cpp-httplib，请求-响应业务）和 **WebSocket 9001**（websocketpp，主动推送通知）。

## 2. 网关的两张"脸"与一个统一处理模板

| 通道 | 角色 | 关键技术点 |
|---|---|---|
| HTTP POST | 所有业务请求都走这里 | 正文是业务协议（如 `UserLoginReq`）；登录类直接转发，业务类先鉴权 |
| WebSocket | 服务器主动通知在线客户端 | 建连后第一条消息必须是 `ClientAuthenticationReq` 鉴权，之后发二进制 `NotifyMessage` |

HTTP 处理是同一个模板，只是请求类型、子服务、Stub 方法不同：

```text
ParseFromString(request.body)  ← 反序列化失败 → 返回 success=false + errmsg
        │
        ▼（登录/验证码类跳过鉴权，直接转发）
Redis session_id → uid          ← 查不到 → 返回"获取登录会话关联用户信息失败"
        │
        ▼
req.set_user_id(uid)            ← 网关覆盖客户端提交的 user_id，保证身份可信
        │
        ▼
Etcd 服务发现 choose(服务名)     ← 无节点 → 返回错误
        │
        ▼
brpc Stub 调用                  ← cntl.Failed() → 返回"子服务调用失败"
        │
        ▼
response.set_content(rsp.SerializeAsString(), "application/x-protbuf")
```

关键结论：**客户端提交的 `user_id` 不可信，必须以 `session_id` 换出的 Redis uid 覆盖**。这正是之前 friend/transmite 学习中"Qt 只提交 session_id、网关补 user_id"的实现依据。

## 3. HTTP 路径总表

`gateway.proto` 注释声明了 30 条路径，`gateway_server.hpp` 实际注册了 28 条路由：

| 子服务 | 实际注册的路径 |
|---|---|
| user | `/service/user/get_phone_verify_code`、`username_register`、`username_login`、`phone_register`、`phone_login`、`get_user_info`、`set_avatar`、`set_nickname`、`set_description`、`set_phone` |
| friend | `/service/friend/get_friend_list`、`add_friend_apply`、`add_friend_process`、`remove_friend`、`search_friend`、`get_pending_friend_events`、`get_chat_session_list`、`create_chat_session`、`get_chat_session_member` |
| message_storage | `/service/message_storage/get_history`、`get_recent`、`search_history` |
| message_transmit | `/service/message_transmit/new_message` |
| file | `/service/file/get_single_file`、`get_multi_file`、`put_single_file`、`put_multi_file` |
| speech | `/service/speech/recognition` |

注释里有但**没有注册路由**的两条：`/service/user/get_random_verify_code`（随机验证码）和 `/service/friend/get_friend_info`（获取好友信息）。整理网关时以实际注册为准，这两条是课程注释与实现不一致的实例。

每个 HTTP 请求正文就是对应业务协议的请求消息（含 `session_id`），响应正文就是对应响应消息（含 `success`/`errmsg`）；`Content-Type` 为 `application/x-protobuf`（课程服务端写成了 `application/x-protbuf`，Qt 发的是 `application/x-protobuf`，对正文解析无影响）。

## 4. WebSocket 长连接生命周期

1. Qt 连接 `ws://host:port/ws`，连接成功后立即发送 `ClientAuthenticationReq{request_id, session_id}`；
2. 网关 `onMessage` 反序列化并查 Redis：查不到就关闭连接；查到就把 `uid ↔ connection` 双向映射插入 `Connection` 管理表；
3. 网关每 60 秒 `ping` 一次保持连接；
4. 断开时 `onClose` 清理：Redis 会话、Redis 在线状态、连接映射三项。

Qt 端 `sendAuth()` 用 `QUuid` 生成唯一 `request_id`，`session_id` 取自登录成功后的 `DataCenter`。课程服务端协议原本缺少 `ClientAuthenticationRsp`；当前 canonical `proto/gateway.proto` 已与 Qt 字段号对齐，鉴权成功或失败都返回明确的二进制响应，失败后再关闭连接。

## 5. 五类通知的推送点（网关侧）

| 通知类型 | 触发处理器 | 推给谁 | 载荷 |
|---|---|---|---|
| `FRIEND_ADD_APPLY_NOTIFY` | `FriendAdd` | 被申请人 `respondent_id` | 申请人 `UserInfo` |
| `FRIEND_ADD_PROCESS_NOTIFY` | `FriendAddProcess` | 申请人 `apply_user_id` | `agree` + 处理人 `UserInfo` |
| `CHAT_SESSION_CREATE_NOTIFY` | `FriendAddProcess`/`ChatSessionCreate` | 同意好友的双方；群聊的每个成员 | `ChatSessionInfo` |
| `FRIEND_REMOVE_NOTIFY` | `FriendRemove` | 被删除方 `peer_id` | 删除方 `user_id` |
| `CHAT_MESSAGE_NOTIFY` | `NewMessage` | 目标列表中除自己外的在线用户 | 完整 `MessageInfo` |

统一模式：查 `_connections->connection(目标uid)`，**没有对应长连接就直接 `continue` 跳过**——这就是"通知尽力而为"：HTTP 业务成功不保证通知送达，离线用户靠重新拉取列表恢复。

## 6. Qt 端的对应实现

- `HTTP_URL = http://127.0.0.1:8000`、`WEBSOCKET_URL = ws://127.0.0.1:8001/ws`（注释"端口约定 8000/8001"，联调时改为网关实际 9000/9001）；
- `sendHttpRequest(apiPath, body)` 统一封装 POST + `Content-Type: application/x-protobuf`；
- `handleHttpResponse<T>()` 会检查 `QNetworkReply::error()` 和 `success()`，但只调用 `deserialize()` 而没有检查其返回结果；
- `binaryMessageReceived` → `NotifyMessage::deserialize` → `handleWsResponse` 按 `notifyType()` 分五类分支，更新 `DataCenter` 缓存并发出信号刷新界面。

## 7. 课程偏差与后续注意事项

- 注释 30 条路径 vs 实际 28 条路由（缺随机验证码、好友信息两条）；
- 服务端 `gateway.proto` 没有 `ClientAuthenticationRsp`，鉴权失败直接关连接；
- Qt `handleWsResponse` 未检查 `deserialize()` 返回值，也未核对 `notifyType` 与 oneof 分支是否匹配；
- 通知无送达确认、无离线补发、无重试，连接不存在即丢弃；
- 同一用户多连接时 `uid → connection` 是单映射，课程用 `insert`，所以后连不会覆盖先连；后连关闭反而可能误删先连映射和共享登录状态；
- 服务端 Content-Type 拼写为 `application/x-protbuf`，属课程笔误。

## 8. 本次整理范围

只输出本学习说明并同步任务/路线文档，**不创建网关实现分支**。网关服务实现、cpp-httplib/websocketpp 接入、Redis 会话/在线状态、Etcd 发现与 brpc 转发都属于阶段 8，届时按"公共模块 → 网关服务 → Qt 逐业务接入"推进。
