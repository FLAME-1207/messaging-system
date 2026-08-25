# 网关服务课程调用链核对

> 核对基线：老师仓库固定提交 `0238559`。用户已确认 `1A + 2A`，当前在 `feature/gateway-service` 实现首轮网关闭环；`2B` 只记录于 `improve.md`。

## 1. 网关在当前系统中的职责

网关是 Qt 与六个业务服务之间的传输和身份边界：

```text
Qt -- HTTP POST + Protobuf --> 网关 -- brpc --> 用户/好友/文件/语音/消息转发/消息存储
Qt <-- WebSocket + NotifyMessage -- 网关
                         |
                         +-- Redis Session：session_id -> 可信 user_id
                         +-- Etcd + Channel：发现并轮转选择六个业务服务节点
```

它应负责：

- 接收客户端 HTTP 请求并解析对应业务 Protobuf；
- 对受保护路由查询 Session，并用可信 `user_id` 覆盖客户端字段；
- 经 Etcd/Channel 选择节点并同步调用 brpc；
- 保存已鉴权 WebSocket 连接，向在线目标尽力推送五类通知；
- 保持业务响应、网关错误和通知结果之间清晰的失败边界。

它不负责业务数据持久化，也不替代 RabbitMQ。RabbitMQ 将完整消息异步交给消息存储服务；WebSocket 将业务变化实时通知在线 Qt 客户端，两条链路彼此独立。

## 2. 课程固定提交的 HTTP 链路

### 2.1 实际注册的 28 条路由

`gateway.proto` 注释列出 30 条路径，但 `GatewayServer` 实际只注册 28 条。注释中的随机验证码和获取好友信息没有处理器，首轮实现应以真实注册表为准。

| 业务服务 | 数量 | 公开路由 | Session 保护路由 |
|---|---:|---|---|
| 用户 | 10 | `get_phone_verify_code`、`username_register`、`username_login`、`phone_register`、`phone_login` | `get_user_info`、`set_avatar`、`set_nickname`、`set_description`、`set_phone` |
| 好友 | 9 | 无 | `get_friend_list`、`add_friend_apply`、`add_friend_process`、`remove_friend`、`search_friend`、`get_pending_friend_events`、`get_chat_session_list`、`create_chat_session`、`get_chat_session_member` |
| 消息存储 | 3 | 无 | `get_history`、`get_recent`、`search_history` |
| 消息转发 | 1 | 无 | `new_message` |
| 文件 | 4 | 无 | `get_single_file`、`get_multi_file`、`put_single_file`、`put_multi_file` |
| 语音 | 1 | 无 | `recognition` |

所有路径都以 `/service/...` 为前缀。5 条用户认证前路由直接转发；其余 23 条必须先从请求的 `session_id` 查询 Redis，再执行 `req.set_user_id(trusted_uid)`。因此即使客户端传入 `user_id`，也不能把它当作身份依据。

### 2.2 课程统一处理顺序

```text
ParseFromString(request.body)
  -> 受保护路由查询 Redis Session
  -> 覆盖 request.user_id
  -> ServiceManager::choose(service_name)
  -> 同步 brpc Stub 调用
  -> 序列化对应业务响应到 HTTP body
```

课程错误分支同样序列化对应响应类型的 `success=false + errmsg`。但它有这些边界：

- 本地错误响应没有复制 `request_id`；
- 服务端把响应类型误写为 `application/x-protbuf`，Qt 请求使用的是 `application/x-protobuf`；
- 没有统一校验请求 Content-Type 和按路由限制正文大小；
- 当前课程 Channel 的连接超时和 RPC 超时均为 `-1`，网关线程可能无限等待下游；
- Redis Session 查询无法区分“会话不存在”和“Redis 故障”；
- HTTP 业务成功后执行通知补充逻辑时，额外用户查询或 WebSocket 发送失败可能把已完成的业务表现成失败。

## 3. 课程固定提交的 WebSocket 链路

### 3.1 鉴权和关闭

课程服务器监听 WebSocket，`onOpen` 只记录日志。收到消息后始终尝试把它解析成 `ClientAuthenticationReq`：

1. 解析 `request_id + session_id`；
2. 用 Session 查询用户 ID；
3. 解析失败或 Session 不存在时关闭连接；
4. 成功时写入双向连接表并每 60 秒发送一次 ping；
5. 连接关闭时删除 Redis Session、在线状态和连接映射。

课程注释说“第一条消息”用于鉴权，但实现没有“只允许首帧鉴权”的状态机。任何后续客户端消息仍会再次按鉴权请求处理。服务端也没有发送鉴权成功响应；Qt 版本的 `gateway.proto` 虽定义了 `ClientAuthenticationRsp`，实际收不到它。

### 3.2 连接所有权缺陷

课程 `Connection` 使用两张表：`uid -> connection` 与 `connection -> {uid, session_id}`。两张表通过 `unordered_map::insert` 写入，并不会让后连接覆盖先连接。

这会产生实际不一致：同一用户的第二条连接可进入反向表，但正向表仍指向第一条连接；第二条连接关闭时又会无条件删除该用户的正向项和 Redis 登录状态，使第一条仍打开的连接失去映射。旧说明中“后连覆盖先连”的表述不准确，本次已更正。

课程还没有：

- 鉴权等待超时、帧大小限制、二进制帧检查和重复鉴权拒绝；
- pong 超时或失活连接判定；
- 对连接替换与 `onClose` 的代际/所有权校验；
- 可控停止和线程回收；HTTP 线程在构造函数中启动后直接 `detach()`。

### 3.3 五类在线通知

| 通知 | 课程触发点 | 目标 | 载荷 |
|---|---|---|---|
| `FRIEND_ADD_APPLY_NOTIFY` | 好友申请成功 | 被申请人 | 申请人 `UserInfo` |
| `FRIEND_ADD_PROCESS_NOTIFY` | 好友申请处理成功 | 申请人 | `agree` 与处理人 `UserInfo` |
| `CHAT_SESSION_CREATE_NOTIFY` | 同意好友申请或创建群聊 | 单聊双方或群成员 | `ChatSessionInfo` |
| `FRIEND_REMOVE_NOTIFY` | 删除好友成功 | 被删除方 | 删除方 `user_id` |
| `CHAT_MESSAGE_NOTIFY` | 消息转发 RPC 成功 | 除发送者外的在线目标 | 完整 `MessageInfo` |

找不到目标连接时，课程直接跳过。通知没有确认、重试或离线补发，所以 HTTP/RPC 成功不等于对端 Qt 已收到通知；离线或漏通知后仍要靠列表和消息查询恢复状态。

课程通知代码还有几处应避免照搬：

- `FriendAddProcess` 查询申请人资料后检查了错误的指针，可能继续解引用空结果；
- `ChatSessionCreate` 推送后清空 HTTP 响应中的 `chat_session_info`，使响应结果依赖 WebSocket 旁路；
- 通知补充资料失败会把已经成功提交的好友业务改报失败；
- `send()` 异常没有隔离，单个在线连接故障可能影响当前 HTTP 处理；
- `notify_event_id` 没有填写，Qt 也没有去重和恢复协议。

## 4. 课程 Qt 的对应行为

课程 `NetClient` 使用 `QNetworkAccessManager` 发 POST，并用 `QWebSocket` 收二进制 `NotifyMessage`：

- HTTP 请求发送 `application/x-protobuf`；
- WebSocket 连接成功后立即发送 `ClientAuthenticationReq`；
- 五类通知分别更新本地好友、申请、会话或消息缓存；
- 网络错误和 `success=false` 会被识别，但 Protobuf `deserialize()` 的结果没有检查；
- WebSocket 通知同样不校验反序列化结果、oneof 与枚举组合，也没有重连补拉。

课程 Qt 写死 `127.0.0.1:8000/8001`，而课程网关默认监听 `9000/9001`，联调前必须改成可配置且一致的地址。当前项目的 `client/qt` 只有九份协议和生成入口，还没有可运行 Qt 工程、网络层或界面。

## 5. 当前工程已经具备的能力

- 六个业务服务目录均已实现并通过 Linux CTest 216/216；28 条路由所需的 brpc RPC 已存在。
- `im::etcd::Discovery` 已支持初始快照与上下线 Watch；`im::rpc::ServiceManager` 已支持六类服务的 Channel 轮转。
- `SessionStore` 能保存、查询、删除登录会话；`OnlineStatusStore` 已有 B1 `SET NX` 在线抢占和三态查询。
- `notify.proto` 的五类通知、字段号和 oneof 已有 canonical C++ 协议及 Qt 副本。
- Qt 九份公共协议已有生成入口，业务协议边界已整理。

这些能力尚未组成网关：

- 没有 `services/gateway`、网关可执行程序、HTTP/WS 生命周期和 28 条路由注册；
- canonical `proto/` 没有网关鉴权协议，只有 Qt 副本；
- 未接入或固定 `cpp-httplib` 与 `websocketpp`；
- `SessionStore::FindUserId` 把缺失与 Redis 故障折叠成同一空结果；
- 公共 Channel 仍使用无限连接/RPC 超时，网关需要可配置的有界调用；
- 没有连接注册表、通知协调器和真实 HTTP/WebSocket 集成测试；
- 没有 Qt `QNetworkAccessManager` / `QWebSocket` 网络实现。

## 6. 首轮实现建议

### 6.1 共同基线

以下行为与文末选择无关，建议直接作为本项目网关基线：

1. 固定 `cpp-httplib 0.16.0` 与 `websocketpp 0.8.2`；依赖只在 Linux 网关选项开启时要求存在。
2. 在 canonical 协议中加入与 Qt 字段兼容的 `ClientAuthenticationReq/Rsp`；鉴权成功和失败都给出明确结果，失败后关闭连接。
3. 28 条路由使用集中注册表和共用的解析、鉴权、选址、超时、响应辅助逻辑，避免复制 28 份易漂移代码。
4. 5 条公开路由不查 Session；23 条保护路由必须覆盖 `user_id`，不得信任客户端值。
5. Session 查询改成“命中 / 不存在 / 存储故障”三态；下游 brpc 超时做成配置项，禁止无限等待。
6. 所有网关生成的响应保留可解析时的 `request_id`，统一校验并返回 `application/x-protobuf`，首轮对 HTTP 正文设置 16 MiB 全局上限。
7. 下游业务响应一旦成功便保持不变；通知是提交后的尽力副作用。通知资料补全或发送失败只记录并等待客户端重拉，不把已成功业务改报失败。
8. 不清空 `ChatSessionCreateRsp.chat_session_info`；HTTP 返回完整结果，WebSocket 通知只是额外的实时更新。
9. 单连接发送失败与其他用户隔离；服务停止时按顺序停止接收、关闭连接、回收 HTTP/WS 线程，不使用脱离线程。
10. 记录请求 ID、路由、耗时与错误类别，不记录 Session、密码、验证码、完整手机号或消息正文。

### 6.2 推荐拆分顺序

1. **传输基础**：固定依赖、canonical 网关协议、错误类型、Session 三态适配器和可测试连接注册表。
2. **HTTP 路由**：先用 fake Channel/Stub 覆盖公开、鉴权、解析、无节点、超时和身份覆盖，再注册全部 28 条路由。
3. **WebSocket**：鉴权状态机、连接所有权、鉴权回包、帧/等待限制、五类通知和关闭清理。
4. **服务装配**：Etcd 关注六个服务、Redis、HTTP/WS 监听、gflags 配置与优雅停止。
5. **Qt 最小纵向联调**：先接用户名登录、鉴权 WebSocket 和个人资料，再接消息与好友通知；每开放一组服务器路由就同步验证真实 Qt 协议。
6. **Linux 正式门禁**：干净构建、完整 CTest、真实 Redis/Etcd/六服务联调和 HTTP/WS 端到端；通过后才 fast-forward 合并。

### 6.3 Linux 固定依赖准备

本阶段固定 `cpp-httplib 0.16.0` 与 `websocketpp 0.8.2`，都只使用上游公开项目的头文件，不从课程仓库复制第三方目录。正式验证脚本默认检查：

- `/opt/im-deps/gateway/cpp-httplib/include/httplib.h`
- `/opt/im-deps/gateway/websocketpp/include/websocketpp/version.hpp`

若安装在其他只读目录，分别导出 `IM_PROJECT_HTTP_ROOT` 与 `IM_PROJECT_WEBSOCKETPP_ROOT`。准备方式如下，目标目录应先由用户创建并授予当前账号写权限：

```bash
git clone --depth 1 --branch v0.16.0 https://github.com/yhirose/cpp-httplib.git /tmp/cpp-httplib-0.16.0
git clone --depth 1 --branch 0.8.2 https://github.com/zaphoyd/websocketpp.git /tmp/websocketpp-0.8.2

mkdir -p /opt/im-deps/gateway/cpp-httplib/include
mkdir -p /opt/im-deps/gateway/websocketpp/include
cp /tmp/cpp-httplib-0.16.0/httplib.h /opt/im-deps/gateway/cpp-httplib/include/
cp -R /tmp/websocketpp-0.8.2/websocketpp /opt/im-deps/gateway/websocketpp/include/
```

不要提交两个上游源码目录，也不要把 `/tmp` 路径写入 CMake 缓存作为稳定依赖。安装后由 CMake 和验证脚本同时核对 cpp-httplib 版本宏与 websocketpp 版本常量。

## 7. 失败与一致性边界

| 位置 | 对外结果 | 是否调用业务服务 | 是否回滚已成功业务 |
|---|---|---:|---:|
| HTTP 正文非法或超限 | 网关错误，带可恢复的请求 ID | 否 | 不适用 |
| Session 明确不存在 | 未认证 | 否 | 不适用 |
| Redis 查询故障 | 网关暂不可用，不伪装成未登录 | 否 | 不适用 |
| Etcd 当前无节点 | 服务暂不可用 | 否 | 不适用 |
| brpc 超时/失败 | 上游失败，不能声称业务确定未执行 | 可能已调用 | 不自动重试非幂等写操作 |
| 业务响应 `success=false` | 原样转发业务失败 | 是 | 由业务服务语义决定 |
| 业务成功、通知目标离线 | HTTP 保持成功 | 是 | 否，客户端后续重拉 |
| 业务成功、资料补全或 WS 发送失败 | HTTP 保持成功并记录通知失败 | 是 | 否，不制造“已成功但客户端重试”的歧义 |
| WebSocket 鉴权失败 | 返回鉴权失败并关闭 | 否 | 不删除其他连接的状态 |
| 被替换的旧连接随后关闭 | 只清理旧连接自身 | 否 | 不删除新连接拥有的 Session/Status |

## 8. 实现前需要用户确认的两项选择

### 选择 1：同一用户的 WebSocket 连接所有权

- **1A（已选择，匹配当前 B1 单登录）**：一个用户只保留一个当前连接。新连接鉴权成功后原子替换并关闭旧连接；每条映射带所有权代次，旧连接的 `onClose` 不能删除新连接的 Session/Status。当前连接断开仍按课程语义注销。
- **1B**：同一 Session 允许多个连接并向全部连接扇出；最后一个连接关闭时才清理登录状态。它需要集合映射、逐连接发送隔离和更复杂的注销测试，也不等于真正的多设备多 Session 登录。

### 选择 2：网关 HTTP 错误映射

- **2A（已选择，课程兼容）**：可生成业务响应时统一返回 HTTP 200，在对应 Protobuf 中设置 `success=false + errmsg`；Qt 处理简单，但监控和代理难以仅凭 HTTP 状态区分错误。
- **2B（已延期到 `improve.md`）**：正文非法、未认证、网关依赖故障和下游超时分别使用合适的 4xx/5xx，同时仍返回对应 Protobuf 错误正文并保留 `request_id`；Qt 必须在非 2xx 时也解析 Protobuf 错误正文。

2026-08-18 用户确认 `1A + 2A`。实现分支为 `feature/gateway-service`；首轮冻结新增 24 项测试：3 项网关协议、9 项 HTTP 路由/鉴权/RPC、7 项 WebSocket 所有权/鉴权/关闭、5 项通知与真实传输集成，正式目标 CTest 240/240。2B 只登记为项目后期改进，不在当前分支实现。

## 9. 实现与 Linux 验收结果

核心实现提交为 `7930970`，正式验收节点为 `feature/gateway-service@028103c`。后一个提交只把使用 fake RPC 的 21 项网关测试从 `brpc` 标签中分离，并将脚本的 `brpc` 门禁恢复为真实的 104 项；测试总数和网关覆盖均未减少。

Ubuntu 22.04 使用以下正式入口完成干净配置、完整构建和全部测试：

```bash
IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh
echo $?
```

结果为 CTest 240/240、0 失败、总耗时 95.96 秒、退出码 0。标签统计为：`brpc` 104、`config` 8、`es` 9、`etcd` 3、`gateway` 21、`odb` 13、`rabbitmq` 3、`redis` 9。正式脚本同时确认 brpc 1.16.0、Etcd、ODB/MySQL、Elasticsearch、Redis、RabbitMQ/AMQP-CPP、cpp-httplib 0.16.0 与 websocketpp 0.8.2 可共同构建和回归。

本阶段因此关闭 28 条 HTTP 路由、Session 三态与可信身份覆盖、六服务发现/有界 RPC、1A 单连接代际所有权、2A Protobuf 错误响应、五类通知及 HTTP/WebSocket 真实传输测试。2B HTTP 状态码映射、Session TTL/心跳续约和可靠通知仍只保留在 `improve.md`，下一阶段通过 Qt 最小纵向联调验证客户端协议。

## 10. 固定来源

- [课程网关实现](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.hpp)
- [课程连接管理](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/connection.hpp)
- [课程网关入口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/gateway/source/gateway_server.cc)
- [课程服务端网关协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/proto/gateway.proto)
- [课程 Qt 网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- [课程 Qt 网关协议](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/proto/gateway.proto)
- [课程 Redis 封装](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/data_redis.hpp)
- [课程 Channel 管理](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/server/common/channel.hpp)
