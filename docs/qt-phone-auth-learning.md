# Qt-6 手机号验证码、注册与登录学习说明

> 阶段状态：已完成课程审计、语义冻结、Qt 与服务端实现、Windows CTest 11/11、Ubuntu CTest 241/241，以及“验证码申请 → 手机号注册 → 冷却 → 重新取码 → 手机号登录 → WebSocket Ready → 当前资料”的 3B 云端真实闭环。具体手机号、验证码、验证码 ID 和 Session 均未记录。

## 1. 本阶段要闭合哪条链路

Qt-6 在已经完成的用户名认证旁边增加第二种公开认证方式：

```text
手机号输入
    ↓ POST /service/user/get_phone_verify_code
服务端签发一次性手机号控制权凭证
    ↓ 客户端仅保存 verify_code_id，用户输入收到的 4 位码
手机号注册
    ↓ POST /service/user/phone_register
成功后回到手机号登录，重新获取验证码

或

手机号登录
    ↓ POST /service/user/phone_login
取得内存 Session
    ↓ 复用 Qt-4 WebSocket 首帧鉴权
    ↓ 复用 Qt-5 当前用户资料加载
```

手机号注册不会创建 Session。只有手机号登录成功并收到非空 `login_session_id`，才能进入已经验收的实时鉴权与资料链。

## 2. 老师 Qt 客户端怎样实现

老师固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 使用独立的 `PhoneLoginWidget`：

1. 用户名页面点击“手机号登录/注册”后，新建手机号窗口并关闭原窗口；
2. 手机号窗口在登录、注册两种模式间切换；
3. 点击“发送验证码”后，`DataCenter::getVerifyCodeAsync` 调用 `NetClient::getVerifyCode`；
4. `NetClient` 请求 `/service/user/get_phone_verify_code`，成功时把 `verify_code_id` 保存到 `DataCenter`；
5. 提交时，`DataCenter` 把全局保存的 `verify_code_id` 与手机号、用户输入的验证码交给手机号注册或登录接口；
6. 手机号登录成功后保存 Session 并打开主窗口；手机号注册成功后切回手机号登录模式。

老师页面还有一个值得保留的意识：发送验证码时记录当时的手机号，提交时不直接信任可能已经被用户修改的输入框。但固定实现仍有这些边界：

- `verify_code_id` 是全局单值，没有与手机号或请求代次一起保存，迟到响应可能覆盖新请求；
- 倒计时在请求发出时立即开始，且只有 30 秒，与当前服务器 60 秒冷却不一致；
- 验证码请求失败没有回传给页面，页面无法恢复或展示错误；
- 切换窗口依赖新建和关闭顶层窗口，不适合本项目现有的单 `AppWindow` 页面容器；
- 网络日志输出完整手机号、验证码 ID 和明文验证码，本项目不能照搬。

## 3. 当前协议与网关契约

三条路由都是公开路由，不携带 Session，也不接受客户端自称的用户 ID：

| 操作 | 路由 | 请求关键字段 | 成功响应 |
|---|---|---|---|
| 获取验证码 | `/service/user/get_phone_verify_code` | `phone_number` | 非空 `verify_code_id` |
| 手机号注册 | `/service/user/phone_register` | `phone_number`、`verify_code_id`、`verify_code` | `success=true`，无 Session |
| 手机号登录 | `/service/user/phone_login` | `phone_number`、`verify_code_id`、`verify_code` | 非空 `login_session_id` |

三条请求仍由 Qt-2 的 `ProtobufHttpClient` 注入 `request_id`，统一验证 HTTP、Protobuf、响应请求号和 `success/errmsg`。Qt 层不根据中文 `errmsg` 猜测验证码是否已消费。

当前服务器输入规则是：

- 手机号必须为 11 位数字，首位 `1`，第二位为 `3～9`；
- 验证码必须为 4 位数字；
- `verify_code_id` 必须非空，但客户端不自行解释其格式。

客户端校验只改善交互体验，用户服务仍是安全边界。

## 4. 当前验证码不是普通倒计时字符串

服务器已经实现并通过 Linux 验收的语义为：

- 凭证绑定签发时的手机号；
- Redis 生命周期为 `pending → 模拟发送 → active`，只有 active 才能消费；
- 有效期 5 分钟，同一手机号 60 秒内不能重复签发；
- 同一手机号只有最新凭证有效，新签发会使旧凭证失效；
- 最多允许 5 次错误尝试，错误不会延长原始 TTL；
- 成功消费只有一个并发赢家，注册、登录和未来换绑只能选一个用途消费；
- 当前协议没有用途字段，因此它是注册、登录、换绑共用的一次性手机号控制权凭证；
- 消费后即使 MySQL、在线状态或 Session 创建失败，也不会恢复验证码。

因此客户端必须把下面三项绑定保存：

```text
issued_phone + verify_code_id + local_cooldown
```

只保存一个全局 `verify_code_id` 不足以证明它属于当前输入框中的手机号。

## 5. 注册和登录的失败边界

### 5.1 手机号注册

服务端先消费验证码，再由 MySQL 手机号唯一索引裁决创建用户，最后尽力同步 Elasticsearch。注册成功只代表账号创建完成，不代表已经登录。

注册成功后：

- 清空已经消费的验证码和 ID；
- 切换到手机号登录模式；
- 保留同一手机号尚未结束的 60 秒本地冷却显示；
- 用户必须重新获取验证码才能登录。

### 5.2 手机号登录

服务端先消费验证码，再按手机号查用户并复用 B1 在线抢占创建 Session。手机号不存在与验证码错误使用相同公开错误，避免枚举账号。

登录成功后必须复用现有统一链路：

```text
AuthController 保存内存 Session
    → AppWindow 切到 Overview
    → RealtimeController 首帧鉴权
    → ProfileController 加载资料
```

不能让手机号登录另存一份 Session，也不能绕过 WebSocket 鉴权直接进入资料 Ready。

### 5.3 失败后能否继续使用原验证码

响应没有稳定错误码，客户端无法可靠判断失败发生在消费之前还是之后。推荐行为是：

- 提交失败时暂时保留 `verify_code_id`，允许用户修正 4 位码后重试，发挥服务端最多 5 次错误尝试的语义；
- 页面始终提供重新获取入口，但必须服从剩余冷却；
- 如果凭证已被消费、过期或被新签发取代，再次提交会由服务端安全拒绝；
- 不解析“已在线”“存储故障”等中文文案来偷偷清理或保留凭证；
- 注册或登录成功时一定清空本地验证码状态。

## 6. 推荐的 Qt 分层

本项目不新建第二套顶层窗口，也不复制 Session 状态。推荐扩展现有四层：

```text
AuthPage
  用户名 / 手机号方式切换、登录 / 注册模式、手机号与验证码控件
        ↓
AuthController
  统一 Session、输入校验、请求门禁、手机号凭证绑定与 QTimer 冷却
        ↓
AuthService / UserApi
  获取验证码、手机号注册、手机号登录三个异步方法
        ↓
ProtobufHttpClient
  继续统一 request_id、超时、响应校验和错误分层
```

复用 `AuthController` 的原因是用户名登录与手机号登录最终产生同一种 Session，并共享同一条 `authenticated(session)` 下游链。单独创建手机号控制器会迫使窗口再同步两份 Session 和身份失效状态。

## 7. 推荐状态与页面行为

控制器在现有登录/注册模式之外增加认证方式和手机号状态：

- `Method::Username / Method::Phone`：切换认证方式；
- `Mode::Login / Mode::Register`：两种方式共用登录/注册语义；
- `Idle / RequestingCode / Submitting`：区分正在申请验证码与正在提交认证；
- `issued_phone` 与 `verify_code_id`：保证提交手机号和签发手机号一致；
- `cooldown_remaining_seconds`：由 `QTimer` 每秒递减，只在服务端明确签发成功后从 60 开始。

推荐交互规则：

1. 手机号编辑时只允许数字且最多 11 位；验证码只允许数字且最多 4 位；
2. 手机号一旦不同于 `issued_phone`，立即作废客户端缓存的验证码 ID，禁止把旧凭证发给新号码；
3. 请求在途时禁止切换模式、切换认证方式、重复获取或重复提交；
4. 获取成功且响应 ID 非空后才显示“验证码已发送”和开始 60 秒倒计时；失败时恢复按钮并展示统一错误；
5. 登录/注册模式切换不作废凭证，因为当前 1A 服务端明确允许同一通用凭证用于任一操作一次；
6. 从手机号方式切回用户名方式时保留剩余冷却和凭证绑定，但清空页面中的 4 位明文输入；
7. 手机号注册成功回到手机号登录；手机号登录成功发出既有 `authenticated(session)`；
8. 所有状态只保存在进程内，不持久化手机号验证码、验证码 ID 或 Session。

## 8. 模拟短信的真实联调缺口

当前正式入口装配的 `MockSmsSender` 会静默返回成功，但不会把验证码发送到真实手机、写入日志或返回给客户端。Redis 只保存 `code_id + 明文码` 的 SHA-256 摘要，无法从客户端响应中取得明文验证码。

这意味着在不改服务器的前提下，可以真实联调：

- 获取验证码成功并收到 `verify_code_id`；
- 同手机号 60 秒冷却；
- 非法手机号、错误码和过期码失败。

但无法由人工完成“输入真实收到的模拟验证码 → 手机号注册/登录成功”的云端闭环。可选方案：

- **3A：保持 Qt-only。** 成功注册/登录由注入 fake 的 Windows 自动测试覆盖，云端只验证签发、冷却和失败路径；不增加任何验证码暴露面。
- **3B（本阶段已选）：增加显式开发态固定验证码。** 只有设置 `IM_DEV_SMS_CODE` 运行时环境变量且其值严格为 4 位数字时，模拟短信装配才使用调用者已知的码；默认仍使用安全随机码，响应和日志永不包含明文。仓库不提交、不记录具体值，配置为空或格式错误时用户服务拒绝启动，且该配置只对模拟发送器有效。因为会修改用户服务入口和增加 1 项配置解析测试，必须执行 Ubuntu 正式脚本 CTest 241/241 后才能联调和合并。

3B 不是生产短信方案，也不是公网调试接口；未来接真实短信适配器时必须忽略该开发态配置。

## 9. 计划修改范围

已选择 3B，本轮冻结约 450～650 行非空手写生产 C++/QSS，修改范围为：

- 扩展 `AuthService` 的验证码、手机号注册和手机号登录结果；
- 扩展 `UserApi` 的三条公开路由映射；
- 扩展 `AuthController` 的认证方式、手机号凭证绑定、请求门禁和 60 秒 `QTimer`；
- 扩展 `AuthPage` 的手机号、验证码、发送按钮和两级模式切换；
- 少量调整 QSS、CMake、Windows 验收脚本和应用版本；
- 新增 `services/user/include/im/user/development_phone_code.h` 与 `services/user/src/development_phone_code.cpp`，只负责把环境变量区分为未配置、有效和无效三种状态；
- 修改用户服务 CMake 与入口：默认继续安全随机，显式有效配置才向现有 `RedisPhoneVerification` 注入固定码生成器，无效配置拒绝启动，日志只说明开发模式已启用而不输出值；
- 在现有用户 RPC 测试目标中增加 1 项解析边界测试，并同步 Linux 验收脚本计数。不得把固定码写进源码、运行日志、客户端响应或仓库文档。

明确不做：

- 不接真实短信 SDK，不提交 Access Key；
- 不修改手机号换绑，留到 Qt-7；
- 不新增验证码用途字段，沿用已确认的 1A 通用凭证；
- 不实现 IP 限流、人机验证、账号找回或 Session 持久化；
- 不记录完整手机号、验证码、验证码 ID、Session 或请求正文；
- 不修改 Qt-4/Qt-5 的 WebSocket 与资料状态语义。

## 10. 计划验收

Windows 正式门槛计划从 CTest 10/10 增至 11/11，新增独立手机号认证测试程序，并扩展 UserApi 与窗口纵向测试。

成功路径：

- 获取验证码请求只发送手机号，成功响应保存非空 ID 并从 60 秒倒计时；
- 手机号注册成功清理已消费凭证并切回手机号登录；
- 手机号登录成功只在 Session 非空时更新统一认证状态；
- 后续 WebSocket Ready 与资料加载复用 Qt-4/Qt-5 已验收链路。

失败与边界：

- 手机号首两位、总长度、非数字和 4 位验证码边界；
- 获取失败不启动虚假倒计时，重复点击只有一个在途请求；
- 手机号修改使旧 ID 失效，迟到响应不能覆盖新手机号；
- 同号冷却、模式切换、认证方式切换与倒计时归零；
- 空 ID、业务失败、网络失败、畸形响应、登录成功但缺 Session；
- 提交失败不污染 Session，注册成功不创建 Session；
- 登录成功继续完成 `authenticated → WebSocket Ready → profile Ready`。

公共 Protobuf 不变时仍需 Windows `--fresh` 配置、完整编译、CTest 11/11、9 份协议生成和客户端 EXE 门禁。3B 额外要求 Ubuntu 22.04 正式脚本 CTest 241/241，其中 brpc 标签 105 项、用户闭环 49 项，真实依赖不得意外跳过。

## 11. 编码前确认记录

2026-09-08，用户确认：

1. 接受在现有 `AuthPage + AuthController` 内切换用户名/手机号方式，两种登录共用唯一 Session，并继续走同一条 WebSocket 与资料链；
2. 接受验证码绑定签发手机号、改手机号立即作废本地 ID、登录/注册模式切换保留通用凭证、提交失败保留凭证供重试、成功后一定清空；
3. 选择 3B 显式开发态固定验证码，以完成不打印、不回包验证码且不接真实短信条件下的真实云端注册/登录闭环。

## 12. 实现与验收结果

实现提交 `9e5649a` 在既有 `AuthService → UserApi → AuthController → AuthPage` 分层中加入手机号认证，没有创建第二份 Session 或第二个顶层窗口。控制器使用请求代次拒绝迟到响应，保存 `issued_phone + verify_code_id + cooldown`，只在签发成功后启动 60 秒计时；注册成功返回手机号登录，登录成功继续发出既有 `authenticated(session)`。

服务端增加独立的开发码解析模块：未设置 `IM_DEV_SMS_CODE` 时保持安全随机验证码；严格四位数字时才影响模拟短信装配；无效值拒绝启动。固定码不进入源码、响应或日志，真实短信 SDK 仍未接入。

验收结果：

- Windows Qt 6.8.3 + MSVC 2022 x64 干净配置、完整编译和 CTest 11/11 通过，9 份公共协议与客户端 EXE 门禁通过；
- Ubuntu 22.04 在 `f821817` 完成 182 步干净构建，最终 CTest 241/241、0 失败、44.42 秒、退出码 0；标签计数为 brpc 105、config 8、es 9、etcd 3、gateway 21、odb 13、rabbitmq 3、redis 9；
- 云端真实完成手机号验证码申请、注册、冷却后重新取码、登录、WebSocket 鉴权 Ready 和当前资料加载；验证码由操作者临时隐藏输入，未写入仓库或验收记录；
- 一次 Elasticsearch 消息索引请求出现既有瞬时连接失败，单项重试通过，随后同一代码完整复验 241/241；未为环境波动修改业务代码。

Qt-6 至此关闭。下一阶段是 Qt-7 资料修改，只读审计昵称、签名、头像和手机号换绑后再确定实现语义；当前用于验收的资料概览页不是最终聊天主界面，完整导航、好友、会话和聊天布局将在后续里程碑逐步形成。

## 参考位置

- [老师课程仓库固定提交](https://gitee.com/bitedu-tech/cpp-chatsystem/commit/0238559)
- [老师手机号登录窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/phoneloginwidget.cpp)
- [老师客户端数据中心](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [老师客户端网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- 本项目 `client/qt/proto/user.proto`
- 本项目 `services/gateway/src/http_processor.cpp`
- 本项目 `services/user/src/user_service_impl.cpp`
- 本项目 `services/user/src/redis_phone_verification.cpp`
- 本项目 `common/redis/src/verification_code_store.cpp`
- 本项目 `client/qt/src/auth_controller.cpp`
- 本项目 `client/qt/src/auth_page.cpp`
- 本项目 `client/qt/src/user_api.cpp`
- [服务器手机号链路说明](user-phone.md)
