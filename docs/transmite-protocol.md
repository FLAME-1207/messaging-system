# 消息转发 RPC 协议学习与契约说明

> 核对基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。协议实现提交为 `9cdff2e`，已在 Ubuntu 22.04 通过 CTest 66/66 并 fast-forward 合并。

## 1. 本阶段在整体链路中的位置

`transmite` 是老师项目中“组织完整消息并决定通知谁”的内部消息转发服务。Qt 客户端不会直接调用这个 brpc 服务，而是先用 HTTP 把新消息交给网关；网关完成会话鉴权后，再通过 brpc 调用消息转发服务。

老师固定提交中的实际链路是：

```mermaid
flowchart LR
    UI[Qt 消息编辑区] --> DC[DataCenter]
    DC --> NC[NetClient]
    NC -->|HTTP 与 NewMessageReq| GW[网关]
    GW -->|brpc GetTransmitTarget| TS[消息转发服务]
    TS --> US[用户服务]
    TS --> DB[会话成员表]
    TS --> MQ[RabbitMQ]
    TS -->|完整消息与目标列表| GW
    GW -->|WebSocket 通知| OTHER[其他在线客户端]
    GW -->|HTTP NewMessageRsp| NC
    NC -->|Qt 信号| UI
```

本阶段只锁定 `proto/rpc/transmite.proto`、Protobuf 生成规则和契约测试，不实现消息转发服务，也不接入 RabbitMQ、Etcd、MySQL 或 Qt 工程。

## 2. 原始资料与权威版本

| 用途 | 固定提交中的路径 | 结论 |
|---|---|---|
| 服务端协议 | `code/server/proto/transmite.proto` | 本项目实现时的 canonical |
| Qt 协议 | `code/client/ChatClient/proto/message_transmit.proto` | 消息、字段编号、类型和 RPC 与服务端一致 |
| 服务端公共结构 | `code/server/proto/base.proto` | 定义 `MessageContent` 与 `MessageInfo` |
| Qt 公共结构 | `code/client/ChatClient/proto/base.proto` | wire 基本兼容，但存在已记录的 optional 差异 |
| 网关调用点 | `code/server/gateway/source/gateway_server.hpp` 的 `NewMessage` | HTTP、鉴权、brpc 和 WebSocket 的转换点 |
| 转发实现 | `code/server/transmite/source/transmite_server.hpp` 的 `GetTransmitTarget` | 证明完整消息和目标列表由服务端组织 |
| Qt 调用点 | `code/client/ChatClient/network/NetClient.cpp` 的 `sendMessage` | Qt 实际走 HTTP，不直接调用 brpc Stub |

两份 `transmite` 协议的有效定义一致；Qt 文件只多了服务注册说明注释。差异主要来自它们 import 的两份 `base.proto`：Qt 版本把 `FileMessageInfo.file_size` 和 `file_name` 写成普通字段，并额外定义了一个通用 `Message` 包装；服务端版本保留这两个字段的 optional presence。本项目继续使用已经验收的服务端 canonical `proto/base.proto`。

命名上也要保持警惕：课程服务端文件和服务目录使用拼写 `transmite`，Qt 文件与 HTTP 路径使用 `message_transmit`。后续实现必须根据协议和调用点确认名称，不能为了统一英文拼写而擅自改动线上契约。

## 3. 文件级契约

两份协议都使用：

- `syntax = "proto3"`；
- `package bite_im`；
- `import "base.proto"`；
- `option cc_generic_services = true`；
- 3 个消息类型、1 个服务、1 个 RPC。

`base.proto` 不能删除：`NewMessageReq.message` 直接使用 `MessageContent`，`GetTransmitTargetRsp.message` 直接使用 `MessageInfo`。

## 4. 三个消息分别解决什么

### 4.1 `NewMessageReq`：从客户端意图到内部调用

| 字段 | 编号 | 类型 | presence | 作用 |
|---|---:|---|---|---|
| `request_id` | 1 | `string` | 隐式 | 全链路关联一次请求 |
| `user_id` | 2 | `optional string` | 显式 | 网关鉴权后写入的发送者 ID |
| `session_id` | 3 | `optional string` | 显式 | Qt 提交的登录会话 ID |
| `chat_session_id` | 4 | `string` | 隐式 | 消息所属聊天会话 |
| `message` | 5 | `MessageContent` | 消息字段具 presence | 客户端提供的消息正文 |

老师 Qt 调用点只设置 `session_id`，没有自行设置可信的 `user_id`。网关用 `session_id` 查询 Redis 中的登录关系，得到用户 ID 后再设置 `user_id`，随后把同一请求交给消息转发服务。

因此两个 optional 身份字段不是让客户端任选一种身份冒充用户，而是让同一消息跨越两个阶段：

1. Qt → 网关：携带 `session_id`；
2. 网关 → 转发服务：鉴权后补充 `user_id`。

Protobuf 允许二者都缺失、都存在或显式为空；这些组合是否有效必须由网关和业务层检查，optional 本身只提供“是否设置”的信息。

### 4.2 `NewMessageRsp`：网关返回给 Qt 的简化结果

| 字段 | 编号 | 类型 | 作用 |
|---|---:|---|---|
| `request_id` | 1 | `string` | 对应客户端请求 |
| `success` | 2 | `bool` | 本次发送业务是否成功 |
| `errmsg` | 3 | `string` | 失败原因 |

`NewMessageRsp` 不是 `MsgTransmitService.GetTransmitTarget` 的 RPC 返回类型。它由网关在 HTTP 边界上返回给 Qt，只保留客户端需要的请求 ID、成功状态和错误信息。

### 4.3 `GetTransmitTargetRsp`：转发服务返回给网关的内部结果

| 字段 | 编号 | 类型 | 作用 |
|---|---:|---|---|
| `request_id` | 1 | `string` | 对应内部 RPC 请求 |
| `success` | 2 | `bool` | 转发服务业务是否成功 |
| `errmsg` | 3 | `string` | 失败原因 |
| `message` | 4 | `MessageInfo` | 服务端组织后的完整消息 |
| `target_id_list` | 5 | `repeated string` | 应通知的会话成员 ID 列表 |

`repeated` 只表示零个或多个字符串，不保证非空、唯一或不包含发送者。老师实现从会话成员表取得列表，网关遍历时主动跳过发送者；这些都是业务行为，不是 Protobuf 自动保证的规则。

## 5. 唯一 RPC 与两种响应不能混淆

服务只有一个：

```text
MsgTransmitService.GetTransmitTarget(NewMessageReq) -> GetTransmitTargetRsp
```

完整链路中存在两次不同的请求/响应：

| 边界 | 请求 | 响应 | 传输方式 |
|---|---|---|---|
| Qt ↔ 网关 | `NewMessageReq` | `NewMessageRsp` | HTTP + Protobuf body |
| 网关 ↔ 消息转发服务 | `NewMessageReq` | `GetTransmitTargetRsp` | brpc |

复用同一个 `NewMessageReq` 可以避免网关重新复制消息正文，但也意味着业务层必须明确哪一侧负责设置和信任身份字段。

## 6. `MessageContent` 与 `MessageInfo` 的职责

| 类型 | 谁提供 | 包含内容 |
|---|---|---|
| `MessageContent` | Qt 客户端 | 消息类型，以及文字、图片、文件或语音中的一个 oneof 正文 |
| `MessageInfo` | 消息转发服务 | 消息 ID、聊天会话 ID、时间戳、发送者资料和 `MessageContent` |

Qt 只知道“我要在某会话发送这段正文”，不应自行决定可信的消息 ID、服务端时间戳或发送者资料。老师转发服务会：

1. 根据鉴权后的 `user_id` 调用户服务取得发送者资料；
2. 生成消息 ID；
3. 写入会话 ID 和 Unix 时间戳；
4. 复制客户端的 `MessageContent`；
5. 查询会话成员作为通知目标；
6. 把完整消息发布到 RabbitMQ，交给消息存储服务异步持久化；
7. 把完整消息和目标列表返回给网关。

这说明“消息转发”和“消息存储”不是同一个职责：转发服务组织消息、决定通知目标并发布持久化任务；存储服务消费任务并保存历史消息。本阶段不实现其中任何服务。

## 7. Qt 零基础阅读指南

你现在不需要先系统学完整 Qt，只要先认识这条链路中出现的几个概念：

| Qt 概念 | 在本链路中的含义 |
|---|---|
| `QObject` | Qt 对象的基础类，使对象可以使用信号与槽等机制 |
| 信号与槽 | 一个对象发出“事件发生了”，另一个对象注册处理函数；类似类型安全的事件回调 |
| 事件循环 | Qt 等待点击、网络完成等事件，并在事件到达时调用对应处理逻辑 |
| `QString` | Qt 的文本字符串类型 |
| `QByteArray` | Qt 的二进制字节数组，适合 Protobuf body、图片、文件和语音 |
| `QProtobufSerializer` | 把 Qt 生成的 Protobuf 对象与二进制数据互相转换 |
| `QNetworkAccessManager` | 发起 HTTP 请求的 Qt 网络对象 |
| `QNetworkReply` | 一次异步 HTTP 请求的响应对象 |
| `QWebSocket` | 保持长连接，接收其他用户的新消息通知 |

老师 Qt 工程通过 `qt_add_protobuf` 把 `.proto` 生成 `*.qpb.h`。因此 Qt 代码使用 `message_transmit.qpb.h`、`setRequestId()`、`serialize()` 等 QtProtobuf API；服务器则使用 Google Protobuf 生成的 `transmite.pb.h`、`set_request_id()`、`SerializeAsString()`。两套 C++ API 长得不同，但只要 schema 的字段编号和 wire type 对齐，就能交换相同的 Protobuf 二进制。

实际发送过程可以先这样理解：

1. 用户点击发送按钮，Qt 的 `clicked` 信号触发界面处理函数；
2. `DataCenter` 调用 `NetClient::sendMessage`；
3. `NetClient` 创建 `NewMessageReq`，根据消息类型填充 oneof，并序列化成 `QByteArray`；
4. `QNetworkAccessManager` 向 `/service/message_transmit/new_message` 发送 HTTP 请求；
5. `connect(reply, &QNetworkReply::finished, ..., lambda)` 注册“网络结束后再运行”的回调，当前界面线程不会在这里同步等待；
6. 回调检查 HTTP 错误、反序列化 `NewMessageRsp`、检查 `success`；
7. 成功后发出 `DataCenter::sendMessageDone` 信号，消息编辑区的槽函数再把自己发送的消息显示出来。

这里的 `emit` 只是 Qt 进程内部的事件通知，不是在发送 HTTP 或 WebSocket 数据。其他用户的新消息由网关通过 WebSocket 发送，走另一条接收链路。

## 8. 三层失败与额外投递边界

| 层次 | 示例 | 谁处理 |
|---|---|---|
| HTTP/brpc 传输失败 | 网关不可达、brpc Channel 失败或超时 | Qt 网络层或网关 |
| Protobuf 编解码失败 | HTTP body 被截断，无法解析 `NewMessageReq` | 收到字节的一方 |
| 业务失败 | 会话无效、登录会话无法映射用户、用户服务失败、RabbitMQ 发布失败 | 网关或转发服务，以 `success == false` 表达 |

老师实现中，即使某个目标用户当前没有 WebSocket 连接，网关也会跳过该用户，并不会因此把发送者的 `NewMessageRsp.success` 改成 false。在线即时通知与消息是否已经进入持久化链路是两个不同结果，后续联调时需要分别验证。

## 9. Protobuf 能编码不等于业务合法

以下组合在线格式层面都可能成功序列化：

- 空 `request_id` 或空 `chat_session_id`；
- `user_id` 与 `session_id` 都缺失、都存在或显式为空；
- `message_type` 使用默认 `STRING`，但 oneof 正文没有设置；
- `success == false`，却仍携带完整 `message` 和目标列表；
- `target_id_list` 为空、包含重复 ID 或包含发送者。

这些组合需要业务规则决定是否拒绝。与之不同，截断的非空嵌套消息可能直接导致 Protobuf 解析失败，业务代码不应把解析失败当成普通 `success == false`。

## 10. 当前契约测试范围

学习验收通过后，`feature/transmite-proto` 已新增 7 项契约测试，覆盖：

1. package、import、服务全名、唯一 RPC 和输入输出类型；
2. 三个消息共 13 个字段的编号、类型、optional、嵌套消息和 repeated 契约；
3. `user_id`、`session_id` 与嵌套消息未设置和显式空值的 presence；
4. 含零字节文件正文的新消息请求嵌套往返；
5. 网关与内部响应的正常成功、正常失败、完整消息、目标顺序和重复目标；
6. Protobuf 可编码但业务矛盾的身份、正文和响应组合；
7. 截断的非空嵌套载荷解析失败。

Windows 环境缺少 CMake、Ninja 和 protoc，因此本地只完成 schema 等价、CMake 接线、字段数量和函数尾注释等静态检查。随后在 Ubuntu 22.04 对提交 `9cdff2e` 执行干净构建，原有 59 项与新增 7 项共 66 项 CTest 全部通过。

## 11. 理解题

1. 为什么 Qt 应发送 `session_id`，而 `user_id` 应由网关鉴权后补充？如果直接相信客户端提交的 `user_id`，会有什么问题？
2. 为什么 `NewMessageRsp` 不是 `GetTransmitTarget` 的 RPC 返回值？请分别说出 Qt ↔ 网关和网关 ↔ 转发服务两条边界的响应类型。
3. `MessageContent` 与 `MessageInfo` 的职责有什么不同？消息 ID、时间戳和发送者资料为什么不应由 Qt 决定？消息转发服务与消息存储服务又分别负责什么？
4. 在 Qt 代码中，`QNetworkReply::finished` 与 `DataCenter::sendMessageDone` 分别表示什么？为什么 `emit sendMessageDone` 不等于又发了一次网络消息？

## 12. 学习验收门槛

实现前的学习验收要求：

- 能准确复述两条传输边界和三个消息的职责；
- 能解释身份字段、公共消息结构和转发/存储边界；
- 能区分传输失败、解析失败和业务失败；
- 能用 Qt 初学者语言说明异步 HTTP 回调与本地信号通知；
- 回答上述理解题后，再决定是否进入协议实现。

## 13. 学习验收记录

2026-08-06，用户完成两轮理解题并通过学习验收：

- 能说明不能信任客户端自报的 `user_id`，应由网关根据 `session_id` 鉴权后补充；
- 能区分 HTTP 边界的 `NewMessageRsp` 与 brpc 边界的 `GetTransmitTargetRsp`；
- 能区分客户端提供的 `MessageContent` 与转发服务组织的 `MessageInfo`；
- 能区分网关、消息转发服务和消息存储服务的职责；
- 能说明 `QNetworkReply::finished` 只代表异步网络请求结束，经过解析和业务成功检查后才发出本地 `sendMessageDone` 信号。

学习门槛已经关闭，学习记录已进入 `master@57b4100`，并已从该提交创建 `feature/transmite-proto`。

## 14. 协议实现记录

2026-08-06，`feature/transmite-proto` 完成协议初版与静态审计：

- 新增 `proto/rpc/transmite.proto`，有效 schema 与老师服务端固定提交一致；
- 新增 `im_rpc_transmite_proto` / `im::rpc_transmite_proto`，显式依赖 `im::base_proto` 并传入 Protobuf 3.12.4 optional 实验开关；
- 新增 7 项契约测试并接入现有 `im_proto_tests`；
- 独立复审补齐了网关正常成功、内部正常失败和完整消息关键字段断言；
- 静态计数为 3 个消息、13 个字段、2 个 optional、1 个 repeated、1 个 RPC、7 个测试和 7 个简体中文函数尾注释；
- 本机缺少 CMake、Ninja 和 protoc，尚未执行生成、编译或 CTest。

代码阅读验收和 Linux 完整回归都已完成。消息转发业务、RabbitMQ、Etcd、MySQL 和 Qt 接入仍不属于本协议阶段。

## 15. 代码阅读验收记录

2026-08-06，用户完成实现代码阅读并通过验收：

- 能说明 `rpc/` 与公共 `proto/` 两个查找路径及 `im::base_proto` 依赖的原因；
- 能区分网关简化响应 `NewMessageRsp` 与转发服务内部响应 `GetTransmitTargetRsp`；
- 能区分 optional 未设置和显式空值，并说明 presence 不能替代网关鉴权；
- 能说明 Protobuf 不验证跨字段业务约束，这些约束需由网关和转发业务层按各自边界检查。

代码阅读门槛已经关闭；随后 Linux 正式回归确认 CTest 66/66 通过。

## 16. Linux 验收与合并记录

2026-08-06，Ubuntu 22.04 对 `feature/transmite-proto@9cdff2e` 完成正式验收：

- 使用 brpc 1.16.0、Protobuf/protoc 3.12.4 和 2 个构建任务；
- 执行 `IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`；
- CTest 66/66 通过、0 失败，总测试时间 0.66 秒；
- `brpc` 与 `config` 标签各有 8 项，验证脚本退出码为 0；
- 原有 59 项回归未退化，新增 7 项消息转发协议契约测试全部通过。

Codex 核对 `master@57b4100` 是 `9cdff2e` 的祖先后，以 `git merge --ff-only feature/transmite-proto` 完成合并。协议阶段闭环结束，下一步进入 `message` 消息存储 RPC 协议学习。
