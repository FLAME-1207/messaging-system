# Qt-3 用户名登录与注册学习说明

> 本文用于 Qt-3 编码前学习。目标不是一次学完 Qt Widgets，而是先看懂本阶段会出现的表单、状态与调用链。阅读完并回答文末两个问题后，再开始实现代码。

## 1. 本阶段要完成什么

Qt-3 只完成用户名注册与用户名登录这条最小业务闭环：

```text
用户填写表单
    ↓
AuthPage 读取输入并发出提交意图
    ↓
AuthController 校验页面状态、控制 busy、组织结果
    ↓
UserApi 构造 Protobuf 请求
    ↓
ProtobufHttpClient → QtHttpTransport → 网关 HTTP 路由
    ↓
用户服务处理注册或登录
    ↓
回调沿原路返回，AuthController 更新页面和内存 Session
```

本阶段的生产代码预算仍控制在约 400～550 行（不统计测试）。不会提前实现手机号认证、WebSocket、好友列表或聊天界面。

## 2. 服务器已经规定好的契约

客户端不能自行发明字段和校验规则，必须与现有服务器保持一致。

### 2.1 两条公开路由

| 用途 | HTTP 路径 | 请求消息 | 响应消息 |
|---|---|---|---|
| 用户名注册 | `/service/user/username_register` | `UserRegisterReq` | `UserRegisterRsp` |
| 用户名登录 | `/service/user/username_login` | `UserLoginReq` | `UserLoginRsp` |

这两条是公开路由，尚未登录的用户可以调用，因此请求中不需要 Session。

### 2.2 输入规则

- 用户名长度为 3～15，只允许 ASCII 字母、数字、下划线 `_` 和连字符 `-`。
- 密码长度为 6～15，只允许 ASCII 字母和数字。
- 注册页面额外提供“确认密码”，但它只是客户端字段，不发送给服务器。
- 协议中保留的 `verify_code_id` 与 `verify_code` 是旧字段；当前用户名注册/登录服务不会使用它们，客户端保持为空即可。

客户端提前校验能立即提示用户、减少无效请求；服务器仍必须再次校验，因为其他程序完全可以绕过 Qt 页面直接调用 HTTP 接口。

### 2.3 注册与登录结果不同

- 注册成功：账号已经创建，但服务器没有返回 Session。页面提示成功并切回登录模式。
- 登录成功：响应包含非空 `login_session_id`。客户端把它保存到进程内存，然后进入当前已有的 Overview 页面。
- 登录或注册失败：展示业务错误，不改变已有 Session。

因此，“注册成功”不能被当成“已经登录”。

## 3. 核心概念一：Widgets 表单

Qt Widgets 与网页表单的思想相似：控件负责显示与收集输入，布局负责摆放，业务逻辑不应全部塞进按钮回调。

### 3.1 页面对象树

本阶段预计建立下面的对象关系：

```text
AuthPage (QWidget)
└── QVBoxLayout
    ├── 标题 QLabel
    ├── QFormLayout
    │   ├── 用户名 QLineEdit
    │   ├── 密码 QLineEdit
    │   └── 确认密码 QLineEdit（仅注册模式显示）
    ├── 错误/提示 QLabel
    ├── 提交 QPushButton
    └── 切换模式 QPushButton
```

Qt 的父子对象树会管理这些控件的生命周期。页面被销毁时，作为其子对象的布局和控件也会被清理，不需要逐个 `delete`。

### 3.2 `QLineEdit`

`QLineEdit` 是单行文本输入框。本阶段主要使用：

- `text()`：读取当前输入。
- `setEchoMode(QLineEdit::Password)`：把密码显示成掩码；这只隐藏屏幕显示，不是加密。
- `setMaxLength()`：限制最大长度。
- `textChanged`：输入变化时清除旧错误或刷新提交条件。
- `returnPressed`：用户按回车时触发与提交按钮相同的动作。

用户名和密码还会配合 validator 或等价的正则检查。validator 负责描述“当前文本是否可接受”，但真正提交前仍要再做一次完整校验并返回清楚的中文提示。

### 3.3 `QFormLayout`

`QFormLayout` 专门用于“标签 + 输入框”形式，例如：

```text
用户名： [____________]
密码：   [____________]
确认密码：[____________]
```

它比手工给每一行拼一个水平布局更容易阅读，也会统一标签和输入框的对齐方式。

### 3.4 `QPushButton` 与异步提交

按钮发出 `clicked` 信号后，页面只收集输入并通知 controller。controller 调用异步 API 后立即返回，让 GUI 事件循环继续处理重绘、鼠标和网络事件。

这里不会用 `QEventLoop::exec()` 把异步请求强行改成同步等待。网络结果通过 Qt-2 已建立的 callback 返回。

## 4. 核心概念二：状态驱动 UI

页面不只是“显示几个输入框”，还处在某个明确状态中：

| 状态 | 页面表现 |
|---|---|
| 登录空闲 | 显示用户名、密码；按钮文字为“登录” |
| 注册空闲 | 额外显示确认密码；按钮文字为“注册” |
| 提交中 | 禁用提交与模式切换，显示“正在登录/注册” |
| 失败 | 回到空闲，保留输入并显示一条错误 |
| 注册完成 | 清空密码，切回登录模式并提示注册成功 |
| 登录完成 | 保存 Session，切换到 Overview |

### 4.1 为什么需要 busy 状态

假设用户连续点击三次“登录”：

```text
请求 A 发出 ───────────→ 失败
请求 B 发出 ─────→ 成功
请求 C 发出 ─────────────────→ 超时
```

如果不限制重复提交，较晚返回的 A 或 C 可能覆盖 B 的成功状态，页面也无法判断该相信哪次结果。提交后进入 busy 并禁用按钮，可以让同一时刻只有一个认证请求在途。

busy 不是为了让界面“看起来高级”，而是保证一次用户动作只产生一个确定结果。

### 4.2 为什么页面、controller、API 要分开

本项目选择 1A 分层：

```text
AuthPage        只处理控件、输入和展示
AuthController  管理登录/注册模式、busy、Session 更新和页面跳转
UserApi         只理解用户 Protobuf 与两条 HTTP 路由
Transport       只理解 HTTP 字节传输、超时和网络错误
```

这样测试时可以给 controller 注入 fake API，不必真的连接服务器；UserApi 也能独立验证路径和 Protobuf 请求。以后更换页面样式时，不需要改 HTTP 代码。

## 5. 两条完整调用链

### 5.1 用户名登录

1. `AuthPage` 读取用户名和密码。
2. 页面或 controller 做空值、长度、字符范围校验。
3. `AuthController` 检查当前不是 busy，然后进入提交中状态。
4. `UserApi` 构造 `UserLoginReq`，通过 Qt-2 的 `ProtobufHttpClient` POST 到登录路由。
5. 传输层异步返回；Qt-2 已负责网络错误、HTTP 错误、畸形 Protobuf、`request_id` 错配和 `success=false`。
6. controller 收到成功结果后检查 Session 非空，将其写入内存状态。
7. `AppWindow` 切换到 Overview；Qt-4 再使用该 Session 完成 WebSocket 鉴权。

### 5.2 用户名注册

1. `AuthPage` 读取用户名、密码和确认密码。
2. 先检查两次密码相同，再检查服务器规定的字符与长度。
3. controller 进入 busy，`UserApi` 发送 `UserRegisterReq`。
4. 注册失败时保留页面与输入，显示错误并恢复按钮。
5. 注册成功时不创建 Session；清理密码，切换回登录模式，让用户登录。

## 6. Session 的最小边界

本阶段只需要一个进程内认证状态，例如：

```text
未登录：session_id 为空
已登录：session_id 为最近一次成功登录响应中的值
```

必须遵守：

- 不写入配置文件、注册表或日志。
- 不保存密码。
- 失败、超时和注册成功都不能覆盖一个有效 Session。
- 只有成功登录且响应 Session 非空，才能更新内存状态。

退出登录、Session 失效恢复和自动重连属于后续阶段。

## 7. 本阶段怎样测试

### 7.1 Windows 自动测试

自动测试使用 fake API 或本地可控服务，覆盖：

- 登录成功保存 Session 并请求切页。
- 登录失败、超时或空 Session 不污染认证状态。
- 注册成功切回登录模式，但不产生 Session。
- 空输入、非法字符、长度边界、密码不一致不发送请求。
- busy 期间重复点击只发出一个请求。
- 登录/注册模式切换时确认密码控件和按钮文字正确。

这些测试可重复、速度快，也不依赖云服务器当前是否启动。

### 7.2 云服务器真实联调

代码和自动测试通过后，再连接云端真实网关验证至少一组：

```text
新用户名注册成功
    ↓
同一用户名重复注册失败
    ↓
错误密码登录失败
    ↓
正确密码登录成功并获得 Session
```

真实联调证明网关、用户服务、MySQL、Redis 与客户端协议确实接通；它不能代替可重复的自动测试，两者都需要。

### 7.3 服务发现前置

真实客户端只访问网关，网关再通过 Etcd 查找用户服务。因此正式用户服务启动时必须同时满足：

- brpc 已监听 `im_rpc_listen_address:im_rpc_listen_port`；
- `instance_name` 位于网关关注的 `/user_service/` 目录下；
- `access_host` 是网关能够访问的用户服务地址；
- 注册 key 使用公共 `Registry` 的 3 秒续租租约，进程退出后自动下线。

本阶段固定使用类似下面的非敏感服务发现参数；MySQL 密码继续由本地环境提供，不写入仓库：

```text
--registry_host=http://127.0.0.1:2379
--base_service=/service
--instance_name=/user_service/instance-1
--access_host=127.0.0.1:8000
```

网关最终看到的 Etcd key 为 `/service/user_service/instance-1`，值为 `127.0.0.1:8000`。只有该节点出现后，两条 Qt HTTP 请求才可能被转发到用户服务。

## 8. 与老师实现的关系

老师的主要调用方向是：

```text
LoginWidget::clickSubmitBtn
→ DataCenter::userLoginAsync
→ NetClient::userLogin
→ POST /service/user/username_login
→ 保存 Session
→ emit userLoginDone
→ LoginWidget 更新界面
```

本项目保留其“Widgets 表单 → 异步 HTTP/Protobuf → 保存 Session → 更新页面”的课程主线，但按 1A 决策拆成 `AuthPage → AuthController → UserApi → ProtobufHttpClient`。目的不是增加功能，而是让 UI、业务状态和网络协议各自可测试。

## 9. 预计文件与阅读顺序

正式编码时预计按下列顺序阅读：

1. `client/qt/include/im/qt/auth_service.h`：页面依赖的最小认证接口，便于 fake 测试。
2. `client/qt/include/im/qt/user_api.h`、`client/qt/src/user_api.cpp`：两条路由和 Protobuf 字段映射。
3. `client/qt/include/im/qt/auth_controller.h`、`client/qt/src/auth_controller.cpp`：模式、busy、校验和 Session 更新规则。
4. `client/qt/include/im/qt/auth_page.h`、`client/qt/src/auth_page.cpp`：Widgets 表单和用户交互。
5. `client/qt/src/app_window.cpp`、`client/qt/src/main.cpp`：对象组装与页面切换。
6. 对应测试：先看成功路径，再看失败、边界和重复点击。

文件名会在编码前根据现有目录再核对，但职责边界保持不变。

## 10. 编码前确认问题

请用自己的话回答下面两个问题，不要求使用 Qt 术语：

1. Qt 客户端已经检查用户名和密码后，服务器为什么仍然必须再校验一次？
2. 为什么提交期间要禁用重复点击？为什么“注册成功”不能直接当成“登录成功”？

回答后再进入 Qt-3 实现，这样看代码时能先抓住状态和边界，而不是被控件语法淹没。

## 11. 实现与自动验收记录

Qt-3 客户端已按 `AuthPage → AuthController → UserApi → ProtobufHttpClient` 完成用户名注册和登录，新增 471 行非空生产 C++。Windows Qt 6.8.3 + MSVC 2022 已完成干净构建和 CTest 7/7，覆盖成功、失败、输入边界、重复提交和失败不污染 Session。

真实联调前补齐了正式用户服务的 Etcd 自注册：服务监听成功后使用统一 `BuildServiceKey` 和 3 秒租约注册 `instance_name → access_host`，注册失败时停止服务并返回失败。该修复位于 `feature/qt-username-auth@6f555d3`，2026-09-03 在 Ubuntu 22.04 通过正式脚本 CTest 240/240、0 失败、总耗时 75.24 秒、退出码 0；标签统计为 brpc 104、config 8、es 9、etcd 3、gateway 21、odb 13、rabbitmq 3、redis 9。

首轮完整回归曾有一项消息 Elasticsearch 集成测试瞬时失败；显式设置 `IM_ES_HOST` 后该用例真实单跑通过，未修改代码再次完整回归即全部通过。

## 12. 云端真实联调记录

2026-09-04 在 `feature/qt-auth-integration@9e64db4` 完成 Qt-3 端到端联调。云端依赖为 MySQL、Etcd、Elasticsearch 7.17.21 与 Redis 6.0.16；全新 `im.user` 使用无 `DROP TABLE` 的 `scripts/sql/create_user_table.sql` 创建，实表核对了 ODB 乐观锁 `version`、`varchar(255)` 密码列以及 `user_id_i`、`nickname_i`、`phone_i` 三个唯一索引。

用户服务监听 `127.0.0.1:8000`，并注册 `/service/user_service/instance-1 → 127.0.0.1:8000`；网关监听 HTTP 9000 和 WebSocket 9001，成功收到用户节点上线通知。Windows 通过 SSH 本地端口转发访问两条回环地址，避免把测试密码直接发送到公网明文 HTTP 端口。

人工验收依次确认：新用户名注册成功并切回登录页；同一用户名重复注册提示已存在；错误密码登录失败且不跳页；正确密码登录后保存非空 Session 并进入 Overview。Redis 在登录前 `DBSIZE=12`、登录后 `DBSIZE=14`，与新增一条 `session_id → user_id` 映射和一条在线状态记录一致。核对过程未输出 Session、密码或完整请求正文。

至此，Windows CTest 7/7 负责客户端确定性成功、失败与边界验证，Linux CTest 240/240 负责服务器完整回归，云端人工测试负责真实基础设施、Etcd 服务发现、网关转发和 Qt 往返验证，Qt-3 三层验收全部关闭。下一阶段为 Qt-4 WebSocket 建连与首帧鉴权。

## 参考资料

- [Qt 6.8 QLineEdit](https://doc.qt.io/qt-6.8/qlineedit.html)
- [Qt 6.8 QValidator](https://doc.qt.io/qt-6.8/qvalidator.html)
- [Qt 6.8 QFormLayout](https://doc.qt.io/qt-6.8/qformlayout.html)
- [Qt 6.8 QPushButton](https://doc.qt.io/qt-6.8/qpushbutton.html)
- [Qt 6.8 QStackedWidget](https://doc.qt.io/qt-6.8/qstackedwidget.html)
- 本项目 `client/qt/proto/user.proto`
- 本项目 `services/gateway/src/http_processor.cpp`
- 本项目 `services/user/src/user_service_impl.cpp`
