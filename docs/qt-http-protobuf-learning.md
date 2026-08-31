# Qt-2 HTTP/Protobuf 异步基础学习说明

> 本文对应 `TASKS.md` 的 Qt-2。阅读目标不是一次学完整个 Qt Network，而是先理解本阶段即将实现的一条调用链和两个核心概念。本文确认完成前，不编写 Qt-2 生产代码。

## 1. 这一阶段要解决什么

Qt-1 已经解决了“程序怎样启动、窗口怎样存在、页面怎样被管理”。Qt-2 要解决的是另一个问题：

> 客户端怎样在不卡住界面的前提下，把一个 Protobuf 请求通过 HTTP 发给网关，并可靠地判断结果究竟成功还是在哪一层失败。

本阶段会建立可被后续登录、注册、资料、好友和消息接口复用的公共基础：

```text
未来的页面
    ↓ 业务请求
api：Protobuf 编解码、request_id、业务结果检查
    ↓ 字节请求
transport：HTTP POST、超时、状态码、网络错误
    ↓
网关
```

Qt-2 只实现下方两层，不编写登录页面，也不保存 Session。

本阶段明确不做：

- 不连接 WebSocket；
- 不编写登录、注册等业务表单；
- 不把服务器 IP 写死在网络类里；
- 不记录密码、验证码、Session 或完整 Protobuf 正文；
- 不依赖云服务器才能运行自动化测试。

## 2. 只需要先学会两个核心概念

### 2.1 核心概念一：异步事件与信号槽

普通同步函数通常是这样的：

```text
调用函数 → 函数做完工作 → 返回结果 → 调用者继续
```

网络请求无法保证立即完成。可能 20 毫秒返回，也可能几秒后超时。如果在 GUI 主线程里一直等待，Qt 的事件循环就不能继续分发绘制、鼠标和键盘事件，窗口会表现为“未响应”。

因此 Qt Network 使用异步模型：

```text
调用 post() → 立即得到 QNetworkReply* → 当前函数返回
                                      ↓
                           事件循环继续处理窗口
                                      ↓
                         网络完成后发出 finished 信号
                                      ↓
                              槽函数读取结果
```

这里的“异步”并不等于“我们必须手写一个线程”。`QNetworkAccessManager` 会与 Qt 事件循环协作，完成时再通知我们。

信号槽可以先理解成类型安全的事件订阅：

```cpp
connect(sender, &Sender::signal, receiver, &Receiver::slot);
```

四个位置分别表示：

1. 谁发出事件；
2. 哪一种事件；
3. 谁接收事件；
4. 事件发生后执行哪个函数。

网络完成时常使用带接收者上下文的 lambda：

```cpp
connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    // 读取 reply，并把结果传给上层。
});
```

`this` 不只是为了让 lambda 能访问成员。它还是连接的接收者上下文：如果接收对象先被销毁，Qt 会自动断开这条连接，避免继续调用已经不存在的对象。

本阶段不用背下信号槽的全部重载，只要能回答：

- `post()` 为什么不能直接返回最终响应；
- `finished` 信号为什么要等事件循环以后再处理；
- 为什么不能为了“写起来像同步代码”而阻塞 GUI 事件循环。

### 2.2 核心概念二：一次请求的对象和生命周期

Qt HTTP 链路中有三个主要类型：

| 类型 | 可以先把它理解成 | 生命周期 |
|---|---|---|
| `QNetworkAccessManager` | 应用级 HTTP 调度器 | 通常长期存在，一个客户端不需要每次请求都新建 |
| `QNetworkRequest` | 本次请求的地址和请求头 | 发送时使用的值对象 |
| `QNetworkReply` | 本次异步响应及其状态 | 每次请求产生一个，处理完后延迟销毁 |

`QNetworkRequest` 会设置目标 URL 和 `Content-Type: application/x-protobuf`。序列化后的 Protobuf 字节通过 `post()` 发送。

`QNetworkReply` 同时提供：

- 网络错误，例如连接被拒绝；
- HTTP 状态码，例如反向代理返回 502；
- 响应头；
- 响应正文，可以通过 `readAll()` 读取；
- `finished()`、`errorOccurred()` 等事件。

它不是最终业务结果，而是“这一趟网络交换的可观察对象”。UI 不应该直接保存或解释它。

## 3. 为什么处理完成后使用 deleteLater

`QNetworkReply` 是 `QObject`。网络完成时，我们正在 Qt 分发信号的调用过程中。如果在这个回调中直接 `delete reply`，可能破坏仍在进行的事件分发。

Qt 官方要求不要在 `finished` 或 `errorOccurred` 的槽中直接删除 reply，而应调用：

```cpp
reply->deleteLater();
```

`deleteLater()` 的意思不是“不删除”，而是：

> 向事件循环登记一个延迟删除事件，等当前这一轮事件处理安全结束后再销毁对象。

Qt-2 会保证每个 reply 最终都走到清理路径。只读完正文却忘记清理，会造成持续请求时的对象泄漏。

## 4. 超时不是只有一个概念

Qt 6.8 的 `QNetworkRequest::setTransferTimeout()` 表示：在指定时间内没有传输任何字节时中止传输。它适合检测网络停滞，但不一定等于“从请求发出开始，最多只能用 N 毫秒”。

例如服务器每隔一会儿发送一个字节，传输一直没有静默到达阈值，总耗时仍可能很长。

本项目要求的是有界总耗时，因此 Qt-2 会采用清晰的总期限：

```text
发出请求
  ├─ 网络先完成 → 停止定时器 → 只交付一次结果
  └─ 总期限先到 → 标记超时 → abort reply → 只交付一次结果
```

这里最容易出现的错误是“完成两次”：

1. 定时器到期，代码交付一次超时结果；
2. `abort()` 又让 reply 发出完成/错误信号；
3. 同一请求第二次执行回调。

所以实现中必须有一个“已经完成”的门闩。超时、网络错误和正常完成都争夺同一个结束权，只有第一个能向上层交付结果，其余路径只做安全清理。

## 5. 为什么分成 transport 和 api

如果页面直接操作 `QNetworkReply`，每个页面都要重复处理超时、状态码、反序列化和 request_id。错误语义会散落，测试也必须真的访问网络。

1A 架构把职责分成两层：

### 5.1 transport 层只理解 HTTP

输入大致包含：

- URL；
- Content-Type；
- 请求字节；
- 总超时时间。

输出是统一的传输结果：

- 是否超时；
- Qt 网络错误；
- HTTP 状态码；
- 响应字节；
- 不含敏感正文的诊断信息。

transport 不知道这是登录还是好友申请，也不读取 Protobuf 的 `success`。

### 5.2 api 层理解 Protobuf 契约

api 层负责：

1. 生成本次 `request_id`；
2. 填入并序列化请求；
3. 调用 transport；
4. 反序列化响应；
5. 比较响应 `request_id`；
6. 检查业务 `success` 和 `errmsg`；
7. 向未来的 state/UI 返回统一结果。

这样未来新增 28 条网关路由时，不需要复制 28 份网络错误处理。

## 6. HTTP 成功不等于业务成功

本项目网关已经冻结 2A 语义：只要能构造对应的 Protobuf 业务响应，业务失败也使用 HTTP 200，并在响应中写入：

```text
success = false
errmsg = "具体业务错误"
```

因此不能写成：

```text
HTTP 200 → 一切成功
```

正确检查顺序是：

```text
是否超时或网络失败
    ↓ 否
HTTP 状态是否可接受
    ↓ 是
Protobuf 是否能反序列化
    ↓ 能
响应 request_id 是否等于请求 request_id
    ↓ 相等
业务 success 是否为 true
    ↓ true
最终成功
```

`request_id` 校验可以防止错误路由、错误响应或未来并发请求管理中的串包被当作正确结果。

## 7. Qt-2 的统一错误分类

本阶段不会只返回一个模糊的“请求失败”，而会保留故障发生的层次：

| 错误类别 | 示例 | 谁负责发现 |
|---|---|---|
| 请求错误 | URL 非法、请求无法序列化 | api / 调用入口 |
| 超时 | 超过本次请求总期限 | transport |
| 网络错误 | 连接被拒绝、连接重置、主机不可达 | transport |
| HTTP 错误 | 404、502 等非业务响应 | transport |
| 协议错误 | 响应不是合法 Protobuf | api |
| 关联错误 | 响应 `request_id` 不匹配 | api |
| 业务错误 | HTTP 200，但 `success=false` | api |

UI 将来只接收稳定的客户端错误对象，不接触 `QNetworkReply::NetworkError`，也不自行猜测响应字节。

错误信息需要可展示、可测试，但日志必须遵守隐私边界：只记录请求 ID、路由、错误类别、HTTP 状态等元数据，不记录密码、验证码、Session 或完整请求正文。

## 8. Protobuf 在链路中的位置

Qt-1 已验证 9 份客户端协议可以生成、链接和往返序列化。Qt-2 会把这项能力接入网络层。

发送过程：

```text
请求对象 → 设置 request_id 和业务字段 → Protobuf 序列化 → QByteArray → HTTP POST
```

接收过程：

```text
HTTP 响应字节 → Protobuf 反序列化 → 公共字段校验 → 业务响应对象
```

序列化或反序列化本身都可能失败，不能只创建一个默认响应对象就假设解析成功。畸形、截断、空响应都必须产生协议错误，不能继续读取默认字段并误报业务失败。

## 9. 为什么 Qt-2 暂时不需要云服务器

Qt-2 验证的是公共网络基础设施的行为。若单元测试依赖云服务器，会产生三个问题：

- 网络波动可能让本来正确的代码随机失败；
- 很难稳定制造畸形 Protobuf、超时和 request_id 错配；
- 测试无法准确判断是客户端缺陷还是服务器环境故障。

因此 Qt-2 会使用可替换 transport 和本地 fake HTTP，稳定覆盖：

1. HTTP + Protobuf 成功；
2. HTTP 200 + `success=false`；
3. 畸形 Protobuf；
4. 总超时；
5. 拒绝连接；
6. 响应 request_id 不匹配。

这不表示永远不测云服务器。Qt-3 实现用户名登录/注册后，客户端第一次具备真实业务入口，届时会启动云端网关、用户服务及其依赖，完成真实端到端验证。Qt-2 的职责是先让失败可以被精确、可重复地测试。

## 10. 与老师 NetClient 的关系

课程客户端已经展示了正确的大方向：

- 使用 `QNetworkAccessManager` 发起 POST；
- 使用 `QNetworkReply` 异步接收结果；
- 使用 Protobuf 作为 HTTP 正文；
- 网络完成后通知业务层。

本项目保留这些课程技术点，但补齐工程边界：

- 地址从 `AppConfig` 获取，不写死旧端口；
- 校验反序列化结果；
- 区分 HTTP、协议和业务错误；
- 校验响应 request_id；
- 设置总超时并防止同一请求完成两次；
- UI 不直接持有 reply；
- transport 可替换，失败测试不依赖公网。

这不是改变课程业务，而是让同一套协议在后续 28 条路由中可复用、可测试。

## 11. 下一步预计出现的文件关系

具体文件名会在创建 `feature/qt-http-transport` 分支时冻结，但结构保持简单：

```text
client/qt/
  transport/   HTTP 请求、响应、超时和 QNetworkReply 生命周期
  api/         请求 ID、Protobuf 编解码和统一错误

tests/qt/
  fake HTTP / fake transport
  transport 与 api 的成功、失败、边界测试
```

生产代码预算仍是 400～550 行，测试代码不计入。不会为了未来接口先创建大量空类，也不会提前写登录 UI。

## 12. 建议阅读顺序

1. 先重读本文第 2～4 节，建立“`post()` 立即返回，结果以后到达”的时间顺序。
2. 再读第 5～7 节，理解 transport 与 api 为什么分层，以及错误在哪层被发现。
3. 阅读第 8～9 节，把 Qt-1 的 Protobuf 往返测试映射到未来 HTTP 链路，并理解为何先用 fake。
4. 最后看第 10～11 节，确认本项目与课程实现的共同点和本阶段范围。

## 13. 学完后的两个确认问题

请先用自己的话回答，不要求使用标准术语：

1. 为什么 `post()` 发出请求后应该立即返回，而响应要等 `finished` 信号？如果为了等结果而阻塞 GUI 事件循环，会发生什么？
2. 为什么处理完 `QNetworkReply` 后使用 `deleteLater()`？总超时调用 `abort()` 后，又收到 reply 的完成信号时，为什么不能再次执行上层回调？

回答的重点是因果关系，不是背 API。确认这两个问题后再进入 Qt-2 编码。

## 14. 核对来源

- [Qt 6.8 QNetworkAccessManager](https://doc.qt.io/qt-6.8/qnetworkaccessmanager.html)
- [Qt 6.8 QNetworkReply](https://doc.qt.io/qt-6.8/qnetworkreply.html)
- [Qt 6.8 QNetworkRequest](https://doc.qt.io/qt-6.8/qnetworkrequest.html)
- [Qt Signals & Slots](https://doc.qt.io/qt-6.8/signalsandslots.html)
- [老师 Qt NetClient（固定提交）](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- `docs/gateway-service.md`：网关 2A HTTP 200 + Protobuf 业务错误语义。
- `docs/gateway-protocol.md`：客户端 HTTP 路由、请求 ID 与协议边界。
- `docs/qt-client-roadmap.md`：1A 分层、2A 视觉目标和 Qt-2 范围。

## 15. 实现后的代码对照

Qt-2 最终使用 322 行非空生产代码完成，没有为了达到预计行数增加空壳：

1. `client_error.h` 定义跨 transport/api 共用的错误类型。
2. `http_transport.h` 定义与 Qt 具体实现解耦的请求、结果和抽象接口。
3. `qt_http_transport.h/.cpp` 对应本文第 2～4 节，负责真实 POST、总期限、单次完成和 reply 清理。
4. `protobuf_http_client.h/.cpp` 对应本文第 5～8 节，负责 UUID、编解码、request_id 和业务结果检查。
5. `http_transport_test.cpp` 使用本地 `QTcpServer` 验证真实 Qt Network 行为。
6. `protobuf_http_client_test.cpp` 注入 fake transport，稳定制造业务失败、畸形 PB 和错配响应。

Windows Qt 6.8.3 + MSVC 2022 已完成干净配置、Release 完整构建和 CTest 5/5。测试还确认了一个容易混淆的事实：Qt 会把 HTTP 4xx/5xx 同时反映到 `QNetworkReply::error()`，所以实现先依据已存在的 HTTP 状态码分类，再处理没有 HTTP 响应的纯网络错误。
