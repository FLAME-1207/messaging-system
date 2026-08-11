# 用户登录与 Redis Session/Status 接线说明

## 1. 当前阶段位置

Ubuntu 22.04 的最近稳定基线为 CTest 133/133：ODB/MySQL 负责真实用户注册与登录凭据查询，PBKDF2 保存并校验密码表示，Elasticsearch 接收注册后的用户索引文档，Redis 以 B1 原子抢占保存 Session 与在线状态。

本阶段只核对并实现“用户名 + 密码登录”：

```text
UserLogin
  -> MySQL 按昵称读取用户 ID 与密码表示
  -> PBKDF2 验证密码
  -> Redis 检查/占用在线状态
  -> Redis 保存 session_id -> user_id
  -> 返回 login_session_id
```

不修改 Protobuf，不提前实现手机号验证码登录、网关 HTTP、WebSocket 鉴权、好友搜索、Qt 页面或 Session 续约。

## 2. 老师固定提交的真实链路

老师仓库固定提交 `0238559` 的 `user/source/user_server.hpp` 中，`UserLogin` 按以下顺序执行：

1. 从请求读取昵称和密码；
2. MySQL 按昵称查询用户；
3. 直接比较明文密码；
4. 查询 Redis 在线状态 Key，存在则拒绝重复登录；
5. 生成 UUID 作为登录 Session ID；
6. 写入 `session_id -> user_id`；
7. 写入 `user_id -> ""` 在线状态；
8. 返回 `login_session_id`。

网关的用户名登录 HTTP 路由只负责反序列化并转发 `UserLogin`，不自行生成 Session。客户端随后把 Session ID 放进 WebSocket 首包；网关从 Redis 查询可信用户 ID。WebSocket 正常关闭时，网关删除 Session 和在线状态。

因此 Session 的核心安全作用是：后续请求由服务端通过 Session 解析真实用户 ID，不能信任客户端自行声称的用户身份。

## 3. 老师实现不能直接照搬的地方

### 3.1 密码不能明文比较

当前项目已经使用 PBKDF2-HMAC-SHA256。登录必须调用 `PasswordHasher::Verify`，不能比较请求密码与数据库字符串，也不能像老师示例那样把密码写入日志。

用户不存在与密码错误统一返回“用户名或密码错误”，避免向外暴露某个昵称是否已注册；数据库故障应单独返回“登录服务暂不可用”。

### 3.2 Redis 故障必须安全失败

老师代码没有检查 Session/Status 写入结果。当前项目的 Redis 封装会返回 `false` 或 `std::nullopt`：

- `IsOnline == true`：用户已经在线；
- `IsOnline == false`：确定离线；
- `IsOnline == nullopt`：Redis 故障，登录必须失败，不能当作离线继续；
- Session 或在线标记写入失败：登录失败，并清理本次已经写入的临时状态。

### 3.3 “先查询、再写入”存在并发竞态

两个并发登录都可能先读到离线，然后各自生成 Session 并成功返回。这会破坏课程的“同一用户只允许一个在线登录”语义。

可选处理见第 8 节。无论选择哪种方式，都不修改客户端协议。

### 3.4 当前无 TTL，异常退出可能残留

课程 Session/Status Key 没有 TTL，正常清理由网关 WebSocket `onClose` 完成。如果网关崩溃、机器断电或清理 Redis 失败，旧状态可能永久残留并阻止下次登录。

本阶段若保持课程无 TTL，就必须把这个风险继续登记。若增加 TTL，则还必须同时实现网关心跳续约；只加 TTL、不续约会让正常在线用户被误踢下线，因此不能在尚未实现网关时单独加入。

## 4. 本次实现补齐的接口

现有协议已经定义 `UserLoginReq/UserLoginRsp`，因此无需修改 `user.proto`。本次实现补齐：

1. `UserRepository::FindAuthByNickname` 按昵称读取 `user_id + password_value`，并区分缺失与存储故障；
2. `UserServiceImpl::UserLogin` 使用 PBKDF2 校验并生成 Session；
3. `UserLoginState` 作为可替换业务边界，`RedisUserLoginState` 负责 B1 抢占、Session 写入与失败补偿；
4. 正式 `main` 通过 gflags 创建 Redis 客户端与 Session/Status Store；
5. CMake 仅在 ES 与 Redis 正式依赖同时存在时构建正式用户服务。

建议让业务层依赖一个小型登录状态接口，而不是直接依赖 redis-plus-plus。正式适配器组合 `SessionStore` 与 `OnlineStatusStore`，测试使用内存替身。

## 5. 建议的登录结果语义

| 情况 | 对外结果 | Redis 写入 |
|---|---|---|
| 昵称格式非法、用户不存在或密码错误 | 用户名或密码错误 | 无 |
| MySQL 查询故障 | 登录服务暂不可用 | 无 |
| 用户已在线 | 用户已在其他地方登录 | 无新 Session |
| Redis 查询/占用/Session 写入故障 | 登录服务暂不可用 | 尽力回滚本次临时状态 |
| 密码正确且状态写入完成 | 成功并返回 Session ID | Session + Status |

响应失败时必须清空 `login_session_id`；日志可以记录 request ID、昵称和用户 ID，但不能记录明文密码、PBKDF2 表示或 Session ID。

## 6. 最小实现范围

本次 B1 + A 小闭环修改或新增以下类型文件：

- `UserRepository`、ODB 与内存实现：读取登录凭据；
- 用户登录状态抽象及正式 Redis 适配器；
- `UserServiceImpl::UserLogin`；
- 正式 `main` 的 Redis gflags 与依赖组装；
- 用户服务与测试 CMake；
- RPC/真实 Redis 登录测试、Linux 验收脚本和状态文档。

不会在这个任务中实现网关连接清理或 Session 续约；它们必须在网关业务接入阶段成组完成。

## 7. 最小测试矩阵

至少覆盖：

1. 正确 PBKDF2 密码登录成功，返回非空 Session；
2. Session 能映射到同一个数据库用户 ID，在线状态为 true；
3. 用户不存在与密码错误使用同一错误语义且不写 Redis；
4. MySQL 故障和 Redis 故障都安全失败；
5. 已在线用户被拒绝且不生成第二个 Session；
6. Session 写入失败时清理本次在线占用；
7. 并发登录的结果符合第 8 节选择；
8. 测试只删除自身唯一 Key，不使用 `FLUSHDB`。

测试数量冻结为 CTest 133/133：新增 5 项登录 RPC、1 项真实 MySQL 登录和 1 项 Redis 并发抢占；Redis 标签共 5 项，注册/登录/密码相关门禁共 21 项。Ubuntu 22.04 正式回归已于 2026-08-11 全部通过，0 失败，总耗时 24.05 秒，退出码 0；MySQL、Elasticsearch/IK 与 Redis 集成都未 Skip。

## 8. 已确认方案

### 问题 1：并发登录如何保证单设备语义？

- **A：完全按老师的“查询后写入”顺序。** 改动最少，但两个并发请求可能都成功，不建议。
- **B1：使用 Redis `SET NX` 原子占用在线状态，再保存 Session；Session 保存失败就释放占用。** 能以较小改动保证并发时只有一个成功，推荐当前阶段采用。
- **B2：使用 Lua 在 Redis 内一次性写入 Status 与 Session。** 两个 Key 更接近原子提交，但引入脚本维护和更多测试，适合后续统一会话可靠性优化。

### 问题 2：Session/Status 是否现在加入 TTL？

- **A：当前保持课程无 TTL。** 网关阶段再把 TTL、心跳续约和异常清理一起设计，推荐。
- **B：现在加入 TTL。** 必须同步提前实现续约，否则正常用户会被误过期，会扩大当前任务范围。

用户已确认采用 **B1 + A**：当前用 Redis `SET NX` 解决并发双登录，Session 写入失败时补偿删除 Status；Session 与 Status 仍保持无 TTL。

## 9. 项目闭环后的 TTL 优化

本阶段不删除这项风险，也不单独加入过期时间。项目主要业务闭环后，再把下面三项作为一个完整优化实施：

1. Session 与 Status 设置有限 TTL；
2. 网关收到有效 WebSocket 心跳时同时续约 Session 与 Status；
3. 正常关闭仍立即删除两个 Key，异常断线则由 TTL 最终兜底。

三项必须一起完成并补充“正常在线持续续约、异常退出最终过期、Redis 故障安全失败、旧连接不能续约新 Session”等测试。只加 TTL 而没有心跳续约会误踢正常用户，因此禁止提前拆开实施。
