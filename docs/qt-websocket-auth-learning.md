# Qt-4 WebSocket 建连与首帧鉴权学习说明

> 阶段状态：学习门槛、Qt WebSockets 6.8.3 环境验收、实现、Windows CTest 9/9、本地真实 WebSocket 与云端真实首帧鉴权/断线清理均已通过。

## 1. 本阶段到底要解决什么

Qt-3 登录成功后拿到了 Session，但此时客户端只能主动发送 HTTP 请求，服务器还不能随时把新消息或好友事件推过来。

Qt-4 只建立下面这条最小链路：

```text
用户名登录成功
    ↓ 得到 Session
打开 ws://127.0.0.1:9001/ws
    ↓ WebSocket 握手成功
发送二进制 ClientAuthenticationReq
    ↓ 网关查询 Redis Session
收到并验证 ClientAuthenticationRsp
    ↓
进入 Ready，允许后续阶段接收业务通知
```

本阶段不处理五类好友/会话/消息通知，也不实现自动重连。目标是先证明“这条长连接属于刚刚登录的用户”。

## 2. HTTP 和 WebSocket 的区别

| HTTP | WebSocket |
|---|---|
| 客户端发一次请求，服务器回一次响应 | 握手后保持一条双向长连接 |
| 适合注册、登录、查询和修改 | 适合服务器主动推送实时事件 |
| 一次请求结束后不再占用这次调用 | 连接会经历建立、鉴权、可用、断开等状态 |

可以把 HTTP 理解为“每次有事再打电话”，WebSocket 理解为“电话一直保持接通”。但是电话线路接通不代表对方已经确认你的身份，因此还需要业务鉴权。

## 3. 三个容易混淆的“成功”

Qt-4 必须区分三层成功：

1. **TCP/WebSocket 连接成功**：`QWebSocket::connected()` 被触发，只说明网络连接和 WebSocket 握手完成。
2. **鉴权请求发送成功**：`sendBinaryMessage()` 接受了序列化后的字节，只说明数据进入发送流程。
3. **业务鉴权成功**：收到 `ClientAuthenticationRsp`，反序列化成功、`request_id` 匹配且 `success=true`。

只有第 3 层成功，客户端才能进入 `Ready`。不能在 `connected()` 时就显示“实时服务已连接”。Qt 官方文档也明确说明，`connected()` 表示套接字连接和 WebSocket 握手成功；二进制消息则通过 `binaryMessageReceived` 异步送达。

## 4. 当前网关使用的首帧协议

canonical `proto/gateway.proto` 定义：

```proto
message ClientAuthenticationReq {
    string request_id = 1;
    string session_id = 2;
}

message ClientAuthenticationRsp {
    string request_id = 1;
    bool success = 2;
    string errmsg = 3;
}
```

客户端连接成功后必须把请求序列化为**二进制帧**发送。网关只接受 `/ws` 路径和二进制鉴权帧，并依次检查：

1. Protobuf 是否能解析；
2. `request_id` 和 `session_id` 是否非空；
3. 这条连接是否重复鉴权；
4. Redis 中能否用 Session 查到可信用户 ID；
5. 当前连接能否登记为该用户的唯一连接。

客户端收到响应后也不能只看 `success`，还要先检查反序列化结果和 `request_id`。这与 Qt-2 HTTP 层防止“响应串单”是同一个道理。

## 5. `QWebSocket` 只需要先认识这些接口

Qt-4 使用 Qt C++ 的 `QWebSocket`，它继承自 `QObject`，仍由 GUI 事件循环异步驱动。

| Qt API | 本阶段作用 |
|---|---|
| `open(url)` | 开始连接，不会阻塞等到成功 |
| `connected()` | WebSocket 握手完成，随后发送鉴权首帧 |
| `sendBinaryMessage(bytes)` | 发送 Protobuf 二进制数据 |
| `binaryMessageReceived(bytes)` | 收到鉴权响应；Ready 后的业务帧暂只转交、不解释 |
| `textMessageReceived(text)` | 当前协议不允许文本帧，应视为协议错误 |
| `errorOccurred(error)` | 报告 DNS、拒绝连接、网络中断等错误 |
| `disconnected()` | 对端或本地已经断开 |
| `close()` / `abort()` | 分别进行正常关闭和立即终止 |

`errorOccurred()` 后通常还可能出现 `disconnected()`，所以两个信号不能各自重复完成同一次失败。Qt-2 的“单次完成门闩”思想在长连接里仍然适用。

构建时需要新增：

```cmake
find_package(Qt6 6.8 REQUIRED COMPONENTS WebSockets)
target_link_libraries(... Qt6::WebSockets)
```

2026-09-04 已使用 Qt MaintenanceTool 为 Qt 6.8.3 MSVC 2022 64-bit 补装 Qt WebSockets，并核对 `Qt6WebSockets.dll`、`Qt6WebSocketsConfig.cmake` 与 6.8.3 运行库版本，编码环境门槛已通过。

## 6. 为什么一定要有显式状态机

建议只保留五个对初学者足够的状态：

| 状态 | 直白含义 | 允许的下一步 |
|---|---|---|
| `Disconnected` | 当前没有连接 | 收到 Session 后开始连接 |
| `Connecting` | 正在做网络/WebSocket 握手 | 等 `connected`、错误或断开 |
| `Authenticating` | 已连接，正在等待鉴权响应 | 等二进制响应、超时、错误或断开 |
| `Ready` | 网关已确认 Session | 后续阶段才解析通知 |
| `Failed` | 本轮建连或鉴权失败 | 显示原因并允许人工重试 |

正常状态变化是：

```text
Disconnected → Connecting → Authenticating → Ready
                     └──────────┴──────────→ Failed
```

状态机能阻止这些错误：

- 还没有 `connected()` 就发送鉴权数据；
- 收到旧连接的迟到事件后覆盖新连接状态；
- 把畸形帧或错误 `request_id` 当作鉴权成功；
- `errorOccurred()` 和 `disconnected()` 连续触发两次失败；
- 在鉴权完成前把某个二进制包误当成业务通知。

每次 `connect` 可分配一个递增代次。回调携带的代次不是当前代次时直接忽略，这和网关端防止旧连接关闭误删新连接属于同一种所有权保护。

## 7. Session 与断线的特殊关系

当前服务器采用已经选定的 1A 语义：一个用户只保留一个当前 WebSocket 连接，新连接会接管并关闭旧连接。

还要注意网关的关闭行为：

- **连接或握手阶段失败**：鉴权请求还没有被网关接受，登录 Session 通常仍在；客户端可以保留 Session，让用户人工重试连接。
- **已经发送鉴权请求但尚未收到响应时断开**：结果存在竞态——网关可能尚未接受，也可能已经登记成功但响应在途中丢失，并在关闭时清理了 Session。客户端进入失败状态并允许人工重试，但不能宣称 Session 一定仍然有效，也不提供只清本地状态却无法同步 Redis 的伪退出路径。
- **Ready 之后断开**：网关确认它是当前所有者后，会删除 Redis 中的 Session 与在线状态；客户端不能继续假装在线，也不能盲目用旧 Session 无限重连，应清除本地认证状态并返回登录页。
- **同一账号在新客户端接管**：旧连接被关闭，旧客户端同样应退出实时在线状态。

这也是本阶段明确不做“透明自动重连”的原因。要实现真正无感重连，需要同时改变 Session TTL、续约和服务端关闭策略，已经留在 `improve.md`，不能在 Qt-4 偷偷改架构。

## 8. 拟采用的分层

继续沿用用户选择的 1A 分层，不让窗口直接操作 `QWebSocket`：

```text
AppWindow
    ↓ 展示状态、提供人工重试
RealtimeController
    ↓ 状态机、鉴权 PB、request_id、超时与代次
WebSocketTransport 接口
    ↓
QtWebSocketTransport
    ↓
QWebSocket
```

职责预计为：

- `WebSocketTransport`：抽象连接、发送和关闭事件，让测试可以注入 fake；
- `QtWebSocketTransport`：只把 `QWebSocket` 信号转换为稳定事件，不解释 Session 或 Protobuf；
- `RealtimeController`：保存连接状态，生成并核对鉴权请求，决定何时进入 Ready；
- `AppWindow`：登录成功后启动连接，展示“连接中/鉴权中/已就绪/失败”，在鉴权完成前失败时提供人工重试，在 Ready 后断线时清除本地 Session 并返回登录。

Qt-3 的 `AuthController` 仍然只负责登录和内存 Session。WebSocket 层读取 Session，但不负责用户名密码。

## 9. 计划覆盖的测试

测试代码不计入约 500 行生产代码预算。

### 9.1 最小成功路径

- fake transport 收到正确 `/ws` 地址；
- `connected` 后发送带 Session 和唯一 `request_id` 的二进制请求；
- 正确响应使状态从 `Authenticating` 进入 `Ready`；
- UI 只在 Ready 后显示实时连接就绪。

### 9.2 失败与边界

- 空 Session 不发起连接；
- 拒绝连接、鉴权等待超时和中途断开；
- 文本帧、畸形 Protobuf、空字段、错误 `request_id`、`success=false`；
- 重复响应不能重复完成；
- 上一代连接的迟到事件不能污染当前连接；
- Ready 前收到非鉴权数据不能被当作业务通知；
- Ready 后断开触发返回登录语义。

### 9.3 真实本地传输

使用测试内的本地 `QWebSocketServer` 完成一次真实 TCP/WebSocket 握手、二进制首帧和响应往返，不依赖云服务器。最后再复用 Qt-3 的 SSH 隧道做一次云端真实鉴权。

## 10. 预计代码量与明确排除项

预计新增或修改约 430～530 行非空生产 C++/CMake：

- transport 接口与 `QWebSocket` 适配约 140～180 行；
- 鉴权状态机约 180～230 行；
- `main`、`AppWindow`、CMake 和状态展示约 110～140 行。

本阶段明确不做：

- 不解析和应用五类 `NotifyMessage`；
- 不实现指数退避、无限重连或离线补发；
- 不持久化 Session；
- 不加入好友、会话和聊天页面；
- 不把开发环境的 `ws://` 宣称为生产安全部署，正式公网部署应使用 `wss://`；当前云端联调继续通过 SSH 隧道保护本地 `ws://`。

## 11. 与老师代码及当前项目的区别

老师固定提交 `0238559` 的 Qt `NetClient` 在 `QWebSocket::connected` 后发送鉴权请求，但课程服务端没有明确返回鉴权成功响应，也没有完整客户端状态机。

当前项目的 canonical `ClientAuthenticationRsp` 明确返回 `request_id + success + errmsg`，网关还补充了二进制检查、5 秒首帧等待、重复鉴权拒绝、1A 连接代次所有权和明确失败回包。Qt-4 将利用这些已经验收的能力，不照搬课程中“发出鉴权请求就默认可用”的隐含假设。

## 12. 编码前确认问题

请用自己的话回答，不要求使用 Qt 术语：

1. 为什么 `QWebSocket::connected()` 被触发后，还不能立刻把客户端标记为 `Ready`？
2. 为什么纯连接/握手失败时通常还能保留 Session 人工重试，而 Ready 之后断线却应该返回登录页？

回答、环境验收和范围冻结均已完成，随后从 `master@28b1726` 创建 Qt-4 功能分支。

## 13. 学习确认

2026-09-04 用户已确认：`connected()` 之后仍需等待网关使用 Redis 校验 Session，并由客户端验证鉴权响应后才能进入 Ready；已经 Ready 的当前连接断开时，网关会删除 Redis Session/Status，旧 Session 不能继续被当成有效在线身份，应返回登录页。还需保留的客户端检查是：鉴权响应必须能够反序列化、`request_id` 必须对应本次请求且 `success=true`。

同日完成 Qt WebSockets 6.8.3 安装验收并冻结实现范围：生产代码只增加可替换 transport、显式鉴权状态机、概览页状态展示与现有认证状态清理；测试覆盖 fake 状态机和真实本地 WebSocket 往返。鉴权前失败只提供人工重试，Ready 后断线才清除本地 Session 并返回登录。

实现落在 `feature/qt-websocket-auth`：生产超时保持 5 秒，测试用可注入短超时验证边界；每次连接递增代次，错误与断开只完成一次。Windows Qt 6.8.3 + MSVC 19.44 已完成 `--fresh` 配置、完整构建和 CTest 9/9，本地 `QWebSocketServer` 的真实握手与二进制往返通过。

2026-09-07 又通过 SSH 隧道完成云端真实验收：Qt 登录后发送二进制鉴权首帧，只有收到 request_id 匹配的成功响应才显示 Ready；保持网关运行并终止隧道后，客户端返回登录页，Redis `DBSIZE` 从 18 降至 16，证明网关普通连接关闭路径删除了 Session 与在线状态。直接 `Ctrl+C` 终止网关不会等价触发该连接级清理，相关优雅关停与无 TTL 残留风险已单独登记在 `improve.md`，不扩大 Qt-4 实现范围。

## 参考资料

- [Qt 6.8 QWebSocket](https://doc.qt.io/qt-6.8/qwebsocket.html)
- [Qt 6.8 WebSockets 模块与 CMake 接入](https://doc.qt.io/qt-6.8/qtwebsockets-index.html)
- 本项目 `proto/gateway.proto`
- 本项目 `services/gateway/src/websocket_core.cpp`
- 本项目 `services/gateway/src/websocket_server.cpp`
- 本项目 `docs/gateway-service.md`
