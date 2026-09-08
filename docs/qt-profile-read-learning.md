# Qt-5 当前用户资料只读学习说明

> 阶段状态：老师固定实现、当前协议和可信身份链已完成审计；推荐语义已由用户确认，`feature/qt-profile-read` 已完成 Windows 干净构建、CTest 10/10 与云端真实资料联调，Qt-5 阶段已关闭。

## 1. 本阶段要闭合哪条链路

Qt-5 不修改资料，只完成第一条可见的用户纵向链路：

```text
用户名登录成功
    ↓ 内存中得到 Session
WebSocket 首帧鉴权成功
    ↓ RealtimeController 进入 Ready
POST /service/user/get_user_info
    ↓ 网关用 Session 查出可信 user_id
用户服务读取 MySQL，并按需读取头像文件
    ↓
Qt 展示本人昵称、签名、手机号和头像
```

这里有两个不同的“Ready”：

- `RealtimeController::Ready`：WebSocket 已由网关确认身份，可以承载实时通知；
- 资料页 `Ready`：当前用户资料已经成功加载，可以完整展示首屏。

Qt-5 不改变 Qt-4 状态机的含义，而是在它之后增加独立的资料加载状态。

## 2. 老师实现是怎样做的

老师固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 的调用链为：

```text
MainWidget 构造
    ├─ DataCenter::getMyselfAsync()
    │    └─ NetClient::getMyself(session_id)
    │         └─ POST /service/user/get_user_info
    ├─ 并发加载好友、会话和申请
    └─ 建立 WebSocket

点击主窗口头像
    └─ SelfInfoWidget 读取 DataCenter 已缓存的本人资料
```

老师的 `SelfInfoWidget` 是一个资料弹窗，同时包含资料修改入口；Qt-5 只借鉴“先缓存本人资料、页面读取状态”的方向，不提前复制修改功能。

老师实现会并行拉资料和连接 WebSocket。本项目的网关已经返回明确的首帧鉴权响应，Qt-4 也已经严格区分“套接字连接成功”和“身份鉴权成功”。为了让阶段顺序和错误归属更清楚，Qt-5 推荐在 WebSocket `Ready` 后才拉取资料。

## 3. 请求中为什么不应该填写 user_id

客户端协议允许下面三个字段：

```proto
message GetUserInfoReq {
  string request_id = 1;
  optional string user_id = 2;
  optional string session_id = 3;
}
```

查询“当前用户”时，Qt 只应发送 Session，不应自行声明 `user_id`。请求经过网关时：

1. 网关从 Redis 用 Session 查询可信用户 ID；
2. 网关覆盖请求里的 `user_id`；
3. 网关通过 Etcd 发现用户服务并发起 brpc 调用；
4. 用户服务只相信网关注入的用户 ID。

因此，即使恶意客户端伪造另一个 `user_id`，网关也会覆盖它。当前网关测试 `ProtectedRouteOverwritesForgedUserIdentity` 已验证这条安全边界。

## 4. 成功响应里有什么

`GetUserInfoRsp` 成功时携带 `UserInfo`：

| 字段 | 页面含义 | Qt-5 展示策略 |
|---|---|---|
| `user_id` | 系统内部稳定身份 | 只读展示 |
| `nickname` | 用户名/昵称 | 作为主要标题 |
| `description` | 个性签名 | 为空时显示“暂无个性签名” |
| `phone` | 已绑定手机号 | 为空时显示“未绑定手机号” |
| `avatar` | 图片二进制内容 | 解码成功则显示，否则用本地默认头像 |

服务端已有两种头像语义：

- MySQL 中 `avatar_id` 为空：这是合法的“用户没有头像”，服务端成功返回空 `avatar`；
- `avatar_id` 非空但文件服务无法下载：服务端严格返回“头像文件暂不可用”，不会把数据缺失伪装成默认头像。

因此，客户端默认头像只表示响应中的头像字节为空或无法在本地解码，不改变服务端对真实文件缺失的严格判断。

## 5. 为什么资料加载需要独立状态

资料请求是异步的，页面至少需要四态：

| 状态 | 页面表现 | 允许操作 |
|---|---|---|
| `Idle` | 等待实时鉴权 | 无 |
| `Loading` | 显示“正在加载个人资料” | 禁止重复请求 |
| `Ready` | 展示资料 | 后续可手动刷新 |
| `Failed` | 展示明确错误 | 允许人工重试 |

独立状态可以避免：

- WebSocket 尚未鉴权就误发受保护请求；
- 连续点击产生多个在途请求；
- 上一轮迟到响应覆盖新登录用户；
- 资料失败时错误地把实时连接也标成失败；
- 页面显示旧账号资料，却已经换成新 Session。

实现时会沿用 Qt-3/Qt-4 的“代次”思路：每次新登录或重新加载都更新代次，只接受当前代次的回调。

## 6. 资料失败是否等于 Session 失效

不等于。`get_user_info` 可能因为多种原因失败：

- HTTP 连接、超时或响应格式错误；
- MySQL 暂不可用；
- 用户记录不存在；
- 非空头像引用对应的文件暂不可用；
- Session 确实已经失效。

当前客户端协议只有 `success + errmsg`，没有稳定的机器可读错误码。客户端如果靠匹配中文错误文案猜测“是否 Session 失效”，会把文案变化变成控制逻辑，也可能把 MySQL/文件故障误判成退出登录。

推荐语义是：

- 一般资料失败只让资料页进入 `Failed`，保留 WebSocket 和内存 Session，并提供人工重试；
- Qt-4 的当前 WebSocket 一旦在 `Ready` 后断开，沿用既有 `authenticationLost` 路径清 Session 并返回登录页；
- 新登录开始时立即清空旧资料状态，绝不跨账号展示缓存；
- 未来若协议增加稳定错误码，再把明确的“Session 无效”响应接入统一注销流程。

## 7. 拟采用的分层

继续沿用已经确认的 `transport → api → state → ui`：

```text
AppWindow / ProfilePage
    ↓ 只展示状态和触发重试
ProfileController
    ↓ Idle / Loading / Ready / Failed、代次、当前用户值
ProfileService
    ↓ 可在测试中替换
UserApi
    ↓ /service/user/get_user_info、Session 与 Protobuf 映射
ProtobufHttpClient
    ↓ request_id、超时、HTTP/协议/业务错误
QtHttpTransport
```

`UserApi` 可以同时实现已经存在的 `AuthService` 和新增的 `ProfileService`。窗口不直接拼 Protobuf，也不直接持有网络回调。

## 8. 计划覆盖的验收

### 8.1 成功路径

- `UserApi` 使用正确路由，只发送 Session，并完整映射文字与二进制头像；
- 登录成功后先等待 WebSocket `Ready`，再且只再发起一次资料请求；
- 资料成功后展示用户 ID、昵称、签名、手机号和头像；
- 云端完成“登录 → WebSocket 鉴权 → 资料显示”的真实纵向联调。

### 8.2 失败与边界

- 空 Session 不发送资料请求；
- WebSocket 尚未 `Ready` 时不提前请求；
- 资料请求失败停留在主页面，显示错误并允许人工重试；
- 空头像和不可解码头像使用本地默认头像；
- 空签名、空手机号使用明确占位文字；
- 响应缺少稳定身份字段时按协议错误处理；
- 新登录或重试后忽略上一代迟到回调；
- WebSocket `Ready` 后断开仍清 Session、清资料并返回登录页。

## 9. 预计范围与排除项

预计新增或修改约 350～500 行非空手写生产 C++/CMake/QSS：

- 资料值对象、服务抽象和控制器约 150～210 行；
- `UserApi` 当前用户接口约 35～55 行；
- 只读资料区域、窗口协调和样式约 160～220 行。

本阶段明确不做：

- 不修改昵称、签名、头像或手机号；
- 不使用文件选择器、不上传或裁剪头像；
- 不加载好友、会话和消息；
- 不持久化 Session 或个人资料；
- 不改变服务端、网关或公共 Protobuf；
- 不通过中文 `errmsg` 猜测错误类型。

## 10. 编码前确认问题

请用自己的话回答即可：

1. 为什么推荐等 WebSocket 鉴权进入 `Ready` 后，再请求当前用户资料？
2. 如果资料接口因为 MySQL 或头像文件故障失败，为什么不能直接清 Session 并返回登录？
3. 你是否接受：空头像或本地解码失败时显示默认头像；资料失败留在主页面并提供重试，只有 Qt-4 的 `authenticationLost` 才统一返回登录？

## 11. 当前实现记录

2026-09-07，用户为缩短等待衔接，授权在阅读和回答上述问题期间先按推荐方案实现。当前代码保持以下边界：

- `UserApi` 同时实现认证和资料服务，只向 `/service/user/get_user_info` 发送 Session，不设置 user_id；
- `ProfileController` 使用 `Idle / Loading / Ready / Failed` 四态、单请求门禁和代次隔离；
- `AppWindow` 只在 `RealtimeController::Ready` 后触发一次资料加载，资料失败不清认证，WebSocket 身份丢失时清空资料并返回登录；
- 头像为空或 `QPixmap::loadFromData` 无法解码时显示本地绘制的默认头像；
- `success=true` 但缺少 `user_info`、资料缺少 user_id/nickname 均按畸形协议处理。

Windows 使用 Qt 6.8.3、MSVC 19.44 和全新 `D:\im-qt-build\qt-profile-read` 完成 `--fresh` 配置、完整编译和 CTest 10/10，9 份 Qt Protobuf 源码及客户端 EXE 均已生成。服务端和公共协议未修改，因此不重复执行 Linux CTest 240/240。

## 12. 学习确认

2026-09-08 用户确认：等待 WebSocket 鉴权进入 `Ready` 后再加载资料，可以让阶段顺序与错误归属更清楚；MySQL、头像文件或网络等资料读取故障可以通过重试补救，而且单次资料失败不足以证明 Session 已失效，因此不应直接退出登录。用户接受空头像或本地解码失败时使用默认头像、资料失败留在主页面人工重试，以及只由 Qt-4 `authenticationLost` 统一清 Session 并返回登录的语义。

## 13. 云端真实联调

2026-09-08，云端 MySQL、Redis、Etcd、Elasticsearch、用户服务和网关就绪后，Windows Qt 通过 SSH 隧道依次完成用户名登录、WebSocket 首帧鉴权和受保护的 `get_user_info` 请求。页面进入“个人资料已加载”，真实显示昵称与用户 ID；空头像回退为本地“人”头像，空签名和空手机号分别显示约定占位文字。

首次尝试曾在登录阶段返回“登录服务暂不可用”。用户服务日志将原因精确定位为 MySQL `1045 Access denied`；使用已验证的运行时密码重启用户服务后，同一套客户端、网关和代码立即通过，故归类为环境凭据错误。资料失败重试和 Session 失效则已由 Windows 自动测试覆盖。本轮没有修改服务端、公共协议或生产代码，无需重复执行既有 Ubuntu CTest 240/240 与 Windows CTest 10/10。

## 参考位置

- 老师固定提交：`code/client/ChatClient/mainwidget.cpp`
- 老师固定提交：`code/client/ChatClient/selfinfowidget.cpp`
- 老师固定提交：`code/client/ChatClient/model/datacenter.cpp`
- 老师固定提交：`code/client/ChatClient/network/NetClient.cpp`
- 本项目 `client/qt/proto/user.proto` 与 `client/qt/proto/base.proto`
- 本项目 `services/gateway/src/http_processor.cpp`
- 本项目 `services/user/src/user_service_impl.cpp`
- 本项目 `client/qt/src/app_window.cpp`
