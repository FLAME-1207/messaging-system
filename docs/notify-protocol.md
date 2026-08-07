# `notify` 实时通知协议学习说明

> 权威基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。`feature/notify-proto` 已加入 canonical 协议、CMake 接线和 3 项核心测试，并完成代码阅读验收，当前等待 Ubuntu 22.04 正式验收；尚未实现 WebSocket 网关或 Qt 工程，也未安装依赖。

## 1. 它在系统中的位置

`notify.proto` 不是 brpc 服务，也没有请求与响应。它只有一个由网关通过 WebSocket 主动发给 Qt 的二进制信封 `NotifyMessage`。

```text
Qt 发起 HTTP 请求 → 网关鉴权并调用业务服务 → HTTP 响应返回发起者
                                        └→ 若目标用户在线，另发 WebSocket 通知
```

因此必须区分：

- 业务成功：例如好友申请已经写入、消息转发已经受理；
- HTTP 响应成功：发起请求的 Qt 收到并正确处理响应；
- 实时通知送达：目标 Qt 在线、WebSocket 可用，并实际处理了通知。

前两项成功不保证第三项成功。通知丢失后，客户端要靠重新拉取好友、会话或消息列表恢复状态。

## 2. 精确 schema

服务端与 Qt 的两份 `notify.proto` 去掉注释和空白后完全一致：

- `syntax = "proto3"`，package 为 `bite_im`；
- 都导入 `base.proto`；
- 6 个 message、13 个字段；
- 1 个 enum，共 5 个值；
- 1 个显式 `optional`；
- 1 个显式 `oneof`，含 5 个分支；
- 没有 `repeated`、`map`、service 或 RPC。

五个载荷消息是：

| 载荷 | 字段 |
|---|---|
| `NotifyFriendAddApply` | `UserInfo user_info = 1` |
| `NotifyFriendAddProcess` | `bool agree = 1`；`UserInfo user_info = 2` |
| `NotifyFriendRemove` | `string user_id = 1` |
| `NotifyNewChatSession` | `ChatSessionInfo chat_session_info = 1` |
| `NotifyNewMessage` | `MessageInfo message_info = 1` |

外层信封为：

```proto
message NotifyMessage {
    optional string notify_event_id = 1;
    NotifyType notify_type = 2;
    oneof notify_remarks {
        NotifyFriendAddApply friend_add_apply = 3;
        NotifyFriendAddProcess friend_process_result = 4;
        NotifyNewChatSession new_chat_session_info = 5;
        NotifyNewMessage new_message_info = 6;
        NotifyFriendRemove friend_remove = 7;
    }
}
```

枚举编号依次是 `FRIEND_ADD_APPLY_NOTIFY = 0`、`FRIEND_ADD_PROCESS_NOTIFY = 1`、`CHAT_SESSION_CREATE_NOTIFY = 2`、`CHAT_MESSAGE_NOTIFY = 3` 和 `FRIEND_REMOVE_NOTIFY = 4`。两端 wire 契约完全兼容；导入的 `base.proto` 仍保留此前已知的文件字段 presence 差异，但不改变 wire type。

## 3. 五种通知怎样流动

| 类型 | 业务触发 | 网关推给谁 | oneof 载荷 | Qt 的本地动作 |
|---|---|---|---|---|
| 好友申请 | 用户 A 向 B 发申请成功 | 在线的 B | A 的 `UserInfo` | 加入待处理申请缓存 |
| 好友处理 | B 同意或拒绝 A | 在线的 A | `agree` + B 的 `UserInfo` | 同意时加入好友；拒绝时提示 |
| 新会话 | 同意好友，或创建群聊 | 在线的相关成员 | `ChatSessionInfo` | 加入会话缓存 |
| 新消息 | 转发服务成功返回目标列表 | 除发送者外的在线目标用户 | 完整 `MessageInfo` | 更新会话与消息缓存 |
| 删除好友 | A 删除 B 成功 | 在线的 B | A 的 `user_id` | 删除好友和对应本地单聊 |

课程网关仅对当前在线连接调用发送；没有送达确认、离线补发、重试或回放。`notify_event_id` 虽然是 optional，但课程网关没有设置它，Qt 也没有用它做去重或请求关联。

同意好友时，A、B 都会收到新单聊通知，但各自的 `ChatSessionInfo` 会补入“对方”的资料；创建群聊时，请求成员列表中的每个在线成员收到同一群会话资料。

## 4. Qt 初学者只需先认这条链

`QWebSocket` 是 Qt 的长连接对象。连接成功后，Qt 发送登录会话进行认证；之后每次收到二进制帧，会触发 `binaryMessageReceived` 信号：

```text
QWebSocket::binaryMessageReceived
→ NotifyMessage::deserialize
→ NetClient::handleWsResponse
→ 按 notify_type 分支
→ 更新 DataCenter 缓存或发出信号
→ Widget 的槽函数刷新界面
```

“信号”可以先理解为事件，“槽”是响应事件的函数；事件循环负责在消息到达时调用槽函数。WebSocket 接收是异步的，不会让窗口一直阻塞等待。

课程 Qt 有两个需要后续修正的点：它没有检查 `deserialize()` 的返回值，也只按 `notify_type` 分派，没有核对实际 oneof 分支。

## 5. Protobuf 与业务校验的边界

下面几种数据都可能成功反序列化：

- 没有设置 `notify_type`：普通 enum 会得到默认值 `0`；
- 设置了 `notify_type`，却没有设置任何 oneof 分支；
- 类型写“好友申请”，oneof 却放“新消息”；
- `notify_event_id` 未设置，或显式设置为空字符串。

因此接收端要同时检查 `notify_type` 和 `notify_remarks_case()`，再校验嵌套字段。真正被截断、无法组成合法 wire 数据的载荷由 Protobuf 解析器拒绝；能解析但语义矛盾的通知由业务/契约层拒绝。

此外还要记住：

- HTTP 成功不等于对方收到 WebSocket 通知；
- Qt 对应缓存尚未加载时，课程代码可能直接丢弃本地更新；
- 当前协议没有确认、重连补偿、顺序保证或去重闭环；
- 恢复权威状态应重新调用查询接口，不能只相信内存缓存。

## 6. 本次实现的最小范围

理解通过后只实现了 canonical `notify.proto`、CMake 生成接线和 3 项高价值测试：

1. 锁定 6 个消息、13 个字段、枚举编号、optional 和 5 个 oneof 标签；
2. 在一个循环中覆盖五种通知往返、optional presence 和 oneof 覆盖；
3. 证明类型/oneof 不匹配仍可解析但应由业务拒绝，同时验证截断载荷解析失败。

协议去除注释和空白后与老师服务端版本完全一致。完整 CTest 从已验证的 77 项增加到预期 80 项；在 Ubuntu 返回真实结果前，只能写“预期”，不能声称已经通过。

本阶段不实现 WebSocket、网关、离线队列或 Qt 客户端。

## 7. 学习验收结论

- 用户能够说明 Protobuf 不检查 `notify_type` 与 oneof 的业务一致性，应由接收端契约/业务层拒绝矛盾组合；
- 用户能够说明 HTTP 业务成功不代表对方界面同步，离线或本地缓存未加载时应重新拉取好友、会话或消息列表恢复权威状态。
