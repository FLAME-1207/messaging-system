# Qt 客户端分阶段实现路线

> 规划日期：2026-08-26。课程事实以老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 为准；当前服务器稳定基线为网关 CTest 240/240。用户已于 2026-08-26 确认 1A 分层架构 + 2A 功能等价简化视觉。本文只规划 Qt 客户端，不复制课程完整实现，不开始功能编码。

## 1. 目标与学习约束

Qt 客户端是本项目的正式交付部分，通过 HTTP 向网关发送 Protobuf 请求，通过 WebSocket 接收二进制 Protobuf 通知。本阶段既要完成课程可见业务，也要让没有 Qt 基础的 C++ 学习者能够逐步理解代码。

固定执行规则：

1. 使用 Qt 6、Qt Widgets、C++17，正式目标平台为 Windows x64。
2. 每个实施阶段通常新增约 300～600 行手写生产代码；预计明显超过 650 行时，必须在实现前报告真实分解，并由用户决定保持完整阶段还是继续拆分。
3. 生产代码预算包含手写 `.h/.cpp/.ui/.qrc/CMakeLists.txt/.proto`，不包含测试、文档、资源二进制和 Protobuf 自动生成代码。
4. 每阶段只引入当前链路必需的 Qt 概念，并形成一个可以构建、测试和观察结果的小闭环。
5. 每阶段独立使用功能分支，完成成功、失败和边界测试后再合并；上一阶段未关闭时不并行实现下一阶段。
6. 每次交接提供动态“建议阅读顺序”，先读生产调用链，再读最小成功测试和失败边界测试。
7. 手写类成员使用 `_` 前缀；每个手写 C++ 函数实现末尾添加简体中文“函数名：作用”注释。

老师客户端约有 8,362 行物理 C++/头文件代码，其中约 6,803 行非空；加上协议、CMake、UI 和资源清单后约 9,227 行。因此十五个约 500 行的阶段与课程客户端体量相符，不会把完整客户端压缩到单次大提交。

## 2. 当前真实基线

当前 `client/qt/` 已有：

- Qt6-only `CMakeLists.txt`、`QApplication` 可执行入口和 `AppWindow` 最小窗口；
- `base/user/file/friend/message_storage/message_transmit/notify/gateway/speech_recognition` 共 9 份 Qt 外部边界协议；
- `qt_add_protobuf` 生成的 `im_qt_proto` 静态库、可注入 `AppConfig`、页面容器和 QRC/QSS 资源；
- 3 组 Qt Test，覆盖配置、窗口对象树和登录/鉴权/资料协议往返及截断失败。

Qt-1 后尚未具备：

- HTTP、WebSocket、客户端状态和业务模型；
- 登录、注册、资料、好友、会话或消息业务页面；
- Windows Qt 运行时部署。

客户端协议与服务器内部 RPC 协议必须继续分离。Qt `user.proto` 不包含内部批量用户查询；Qt 与服务端文件协议的 `repeated/map`、部分 `optional` 和文件名也存在课程指定差异，不能直接链接服务器 Google Protobuf/brpc 生成物。

本机审计结果：

- 已安装 Qt 6.8.3 MSVC 2022 64-bit、Visual Studio 2022 17.14/MSVC 19.44、CMake 3.31.6 和 Ninja 1.12.1；
- vcpkg 纯英文安装根提供 Protobuf 6.33.4 与 `protoc` 33.4，避免中文路径被 MSVC 链接器错误转码；
- `scripts/windows/verify_qt_environment.ps1` 复验 Qt-0，`scripts/windows/verify_qt_client.ps1` 复验 Qt-1 工程与测试。

`qt_add_protobuf` 从 Qt 6.5 引入，但本项目协议使用 proto3 `optional`，Qt Protobuf 生成器到 Qt 6.7 才加入对应支持；Qt Protobuf 在 Qt 6.8 结束技术预览。因此规划基线为 **Qt 6.8.x + MSVC 2022 64-bit**，使用安装器中当前可获得的同系列补丁版本。首阶段只启用 Core、Widgets、Protobuf 和 Test；Network、WebSockets、Multimedia 分别在真正使用时加入。

## 3. 老师客户端调用链

老师客户端概念分层为：

```text
Widget
  → DataCenter 单例（Session、本人、好友、会话、消息等状态）
  → NetClient（QNetworkAccessManager、QWebSocket、QProtobufSerializer）
  → 网关 HTTP / WebSocket
  → DataCenter reset + signal
  → Widget 更新
```

用户名登录的课程链路是：

```text
LoginWidget::clickSubmitBtn
  → DataCenter::userLoginAsync
  → NetClient::userLogin
  → POST /service/user/username_login
  → DataCenter::resetLoginSessionId
  → emit userLoginDone
  → LoginWidget 展示 MainWidget
```

主窗口创建后，老师实现会并发请求个人资料、好友、会话和申请列表，同时打开 WebSocket；连接成功后发送 `ClientAuthenticationReq`。课程协议虽然声明了 `ClientAuthenticationRsp`，老师客户端却没有解析它，而是把所有二进制帧直接按 `NotifyMessage` 处理。

本项目网关已经明确返回鉴权成功或失败，并采用单连接代际所有权。因此客户端必须使用下面的显式顺序：

```text
LoggedOut
  → LoggingIn
  → WsAuthenticating
  → Bootstrapping（个人资料等首屏数据）
  → Ready
```

只有解析并验证 `ClientAuthenticationRsp` 后才能接收业务通知；鉴权失败、超时或当前连接断开时回到登录状态。当前网关关闭现任 WebSocket 会注销 Session，本阶段不伪装成透明无损重连。

## 4. 拟采用的项目分层

推荐不照搬老师的巨型 `NetClient + DataCenter` 单例，而保持课程协议和业务行为不变，拆成四层：

```text
transport  Qt HTTP / WebSocket 原始异步传输
    ↓
api        路由、Protobuf 编解码、request_id 与统一错误
    ↓
state      Session、连接阶段、本人/好友/会话/消息领域状态
    ↓
ui         Widgets 页面和用户交互
```

这样每个约 500 行阶段只需要理解一条依赖链，网络层也能使用 fake transport 覆盖失败与边界。地址必须从可校验配置读取，不在源码里固定服务器 IP；密码、验证码、Session、完整消息正文不得写入日志或本地配置。

以下属于项目工程修正，不改变课程外部功能：

- 校验 Protobuf 反序列化结果、业务 `success` 和响应 `request_id`；
- HTTP 使用有界超时，区分传输、协议和业务错误；
- WebSocket 显式解析鉴权回包、拒绝鉴权前通知，并隔离旧连接回调；
- 信号槽在稳定位置连接，避免每次点击重复 `connect`；
- 状态优先使用值语义或明确所有权，不使用散落的拥有型裸指针；
- 不输出密码、验证码或 Session；大文件边界在客户端发送前校验。

## 5. 五个里程碑、十五个实施阶段

测试代码不计入下面的生产代码预算。行数是评审粒度，不是为了凑数的硬指标；合理类型和模块边界优先。

### 里程碑 A：Qt 基础与可测试网络

#### Qt-0：Windows Qt 环境准备（不计生产代码）

- [x] 安装并固定 Qt 6.8.3 MSVC 2022 64-bit Kit。
- [x] 确认 Protobuf 6.33.4/`protoc` 33.4、Widgets、Test、CMake 3.31.6、Ninja 1.12.1 和 MSVC 19.44 可用。
- [x] 记录准确版本和可重复验收脚本；Network、WebSockets、Multimedia 分别到 Qt-2、Qt-4、Qt-14 再写入构建依赖。
- [x] 验收：现有 `client/qt` 在纯英文构建目录生成 9 份 Qt Protobuf 源码并链接 `im_qt_proto.lib`；本阶段未编写功能代码。

#### Qt-1：工程骨架（预计 300～500 行生产代码）

- [x] 通过 `docs/qt-client-shell-learning.md` 建立事件循环、对象树、页面容器和 Qt 构建生成链的零基础认知。
- [x] 固定 Qt6-only CMake，正式生成并链接 9 份客户端协议。
- [x] 创建 `QApplication`、最小窗口、页面容器、资源入口和可注入地址配置。
- [x] 学习 `QApplication`、事件循环、对象树、AUTOMOC 和 AUTORCC。
- [x] 验收：干净配置/构建、窗口启动、合法/非法配置、登录/鉴权/资料协议往返与截断失败。
- [x] 明确不做：未加入真实 HTTP、WebSocket 或业务页面。

#### Qt-2：HTTP/Protobuf 基础（预计 400～550 行生产代码）

- [x] 通过 `docs/qt-http-protobuf-learning.md` 建立异步事件、信号槽、reply 生命周期、总超时和错误分层认知。
- [x] 实现请求 ID、统一错误、POST、Content-Type、有界超时和响应 ID 校验。
- [x] 封装 Protobuf 序列化、反序列化和业务 `success` 检查。
- [x] 学习 `QObject`、信号槽、`QNetworkAccessManager`、`QNetworkReply` 和 `deleteLater`。
- [x] 验收：fake HTTP 成功、业务失败、畸形 PB、超时、拒绝连接和响应 ID 不匹配；Windows CTest 5/5。
- [x] 明确不做：未编写具体业务界面，未记录敏感请求正文；实际为 322 行非空生产代码。

### 里程碑 B：用户首个纵向闭环

#### Qt-3：用户名登录与注册（预计 400～550 行生产代码）

- [x] 通过 `docs/qt-login-register-learning.md` 建立 Widgets 表单、输入校验、模式切换、busy 和内存 Session 认知。
- [x] 实现登录/注册表单、输入校验、模式切换和重复提交保护。
- [x] 接入用户名登录、用户名注册两条真实网关 API，并只在内存保存 Session。
- [x] 学习 Widgets 布局、输入控件、validator 和页面切换。
- [x] 补齐正式用户服务 Etcd 自注册前置条件，并在 Ubuntu 22.04 完成 CTest 240/240 回归。
- [x] 验收：成功/失败、空输入、重复点击、失败不污染 Session，以及真实用户服务联调。
- [x] 明确不做：不保存密码或 Session，不提前实现手机号认证。

#### Qt-4：WebSocket 鉴权（预计 400～550 行生产代码）

- [x] 通过 `docs/qt-websocket-auth-learning.md` 核对三层成功、首帧协议、连接状态机、代次与 Session 断线语义。
- [x] 补装并验证 Qt 6.8.3 MSVC 2022 64-bit 的 Qt WebSockets 组件。
- [x] 实现 WebSocket 建连、首帧鉴权和显式连接状态机。
- [x] 解析并验证 `ClientAuthenticationRsp`，鉴权成功后才允许业务通知。
- [x] 学习 `QWebSocket`、`QTimer` 和异步状态机。
- [x] 验收：成功/失败、5 秒生产超时、文本/畸形帧、重复终止、鉴权前通知和断线注销；Windows CTest 9/9、本地真实 WebSocket、云端 Ready 与 Redis `DBSIZE 18→16` 断线清理均通过。
- [x] 明确不做：暂不应用五类业务通知，不伪装成透明无损重连。

#### Qt-5：个人资料只读（预计 350～500 行生产代码）

- [x] 接入 `get_user_info`，建立当前用户状态和基础主窗口。
- [x] 展示本人昵称、签名、手机号和头像，并进入资料 Ready 状态。
- [x] 学习页面协调器、状态驱动 UI 和图片展示。
- [x] 验收：Windows CTest 10/10 覆盖资料失败重试与 Session 失效；云端通过 SSH 隧道完成登录 → WebSocket 鉴权 → 资料显示，并真实验证空头像、空签名和空手机号回退。
- [x] 明确不做：不修改资料；完成本阶段即关闭第一条最小纵向链路。

#### Qt-6：手机号认证（预计 450～600 行生产代码）

- [x] 通过 `docs/qt-phone-auth-learning.md` 核对老师手机号窗口、当前通用凭证生命周期、统一 Session、倒计时与模拟短信联调边界。
- [x] 实现验证码申请、验证码 ID 生命周期和冷却倒计时。
- [x] 实现手机号注册、手机号登录和登录模式切换。
- [x] 学习 `QTimer`、倒计时与表单复用。
- [x] 验收：Windows CTest 11/11 覆盖手机号格式、号码变化、空 ID、迟到响应和成功/失败路径；Ubuntu CTest 241/241；云端使用默认关闭的 3B 开发码完成真实注册、冷却、重新取码、登录、WebSocket Ready 与资料加载。
- [x] 明确不做：不接真实短信 SDK，不加入额外人机验证平台。

#### Qt-7：资料修改（预计 450～600 行生产代码）

- [x] 实现昵称、签名、头像和手机号换绑，成功后再更新客户端状态。
- [x] 实现头像本地选择、预览和发送前大小校验。
- [x] 学习 `QDialog`、`QFileDialog`、图像与字节转换。
- [x] 验收：Windows CTest 12/12 覆盖四条接口成功/失败、空头像、2 MiB/超限、换绑错码、迟到响应和重新查询；云端真实完成昵称、空签名、头像、手机号换绑与换绑后重新登录。
- [x] 明确不做：不做头像裁剪器和旧头像垃圾回收。

### 里程碑 C：好友与会话

#### Qt-8：好友列表、搜索与申请（实际新增 1,438 行生产实现）

- [x] 只读审计课程页面、三条受保护路由、当前好友服务边界与 Qt 状态模型缺口；用户确认 1A + 2A。
- [x] 实现好友列表模型、用户搜索、用户详情和服务器确认后的好友申请。
- [x] 建立个人侧栏与好友内容区组成的基础主界面壳，以及搜索空态、错误态和重试状态。
- [x] 学习并应用 `QAbstractListModel`、model/view、搜索防抖和请求代际。
- [x] Windows 自动验收：干净配置、完整 Release 构建、CTest 15/15；覆盖空列表、失败重试、旧搜索响应、重复申请和跨账号清理。
- [x] 云端双账号验收：搜索非好友、打开详情、发送申请且好友列表不提前变化；重复申请、成功空结果和跨账号隔离均通过。
- [x] 明确不做：暂不处理申请、不删除好友、不创建会话。

行数口径为 Git 新增行：手写 C++ 1,288 行、QSS 133 行、CMake 17 行；其中包含 1A 主界面重构、三层好友域拆分和中文函数尾注释，不含 444 行测试及文档。

#### Qt-9：申请处理、删除与好友通知（实际 1,200 行生产代码）

- [x] 完成课程与现状只读审计，见 `qt-friend-management-learning.md`；用户确认语义前不写生产代码。
- [x] 用户确认 Qt-9 保持一个完整阶段，不拆分为两个子阶段；使用一个功能分支并统一验收。
- [x] 实现申请列表、同意/拒绝、失败重试、跨账号清理和删除好友。
- [x] 应用申请、处理、删除三类 WebSocket 通知，并处理通知与 HTTP 快照乱序。
- [x] 学习自定义信号、异步行状态、通知契约校验、增量/墓碑和幂等模型更新。
- [x] 验收：Windows CTest 16/16；双账号真实申请、同意、拒绝、删除与三类通知；被申请人离线错过通知后，重启登录由 HTTP 快照恢复申请。
- [x] 明确不做：不处理群聊和消息通知。

Qt-9 在同一功能分支中按 API、领域状态、页面、通知、乱序合并和验收的依赖顺序完成，未拆分子阶段；深色系统调色板下的登录和用户详情文字可见性也在云端验收期间修复并加入真实 QSS 回归测试。

#### Qt-10：会话与群聊（预计 1,300～1,700 行生产代码）

- [x] 完成课程与现状只读审计，见 `qt-session-group-learning.md`；用户确认语义前不写生产代码。
- [x] 保持一个完整阶段，不拆分子阶段；按 API、状态、模型/页面、通知和验收的内部顺序推进。
- [x] 用户确认 `1A + 2A + 3A`：右侧会话/好友导航、可命名全局建群对话框、HTTP/通知/快照幂等合并。
- [x] 实现会话列表、会话选择、单聊/群聊详情和成员查询。
- [x] 实现好友选择、创建群聊并应用新会话通知。
- [x] 学习 selection model、模态对话框和组合列表模型。
- [x] 验收：Windows CTest 20/20；空会话、单聊/群聊、重复成员、通知先到/后到及云端三账号离线恢复。
- [x] 明确不做：暂不加载或发送消息。

Qt-10 使用 `1A + 2A + 3A` 完成单一阶段。云端三账号验收覆盖创建端 HTTP 立即收敛、在线 WebSocket 新会话、群聊 3 位成员、离线重启快照恢复和手动刷新幂等；验收中修复空快照后首个通知状态未同步与建群未选框对比度两项界面缺陷，并重新通过完整 Windows 门槛。

### 里程碑 D：消息与媒体

#### Qt-11：文字消息实时闭环（预计 1,400～1,900 行生产代码）

- [x] 完成课程固定提交、当前 Qt-10 状态边界和服务器消息全链路只读审计，见 `qt-text-message-learning.md`。
- [x] 用户确认 `1A + 2A + 3A`：权威消息显示、内容可见后清未读、单会话串行发送。
- [x] 实现消息模型、最近消息、编辑区、展示区和文字发送。
- [x] 应用新消息通知、未读数和会话置顶。
- [x] 实现自定义气泡 delegate、条件滚动和跨模型更新。
- [x] 验收：Windows CTest 25/25；云端双账号完成权威发送同步与在线实时接收，深色系统主题下绿色气泡与黑色正文清晰可读；失败、重复和存储延迟路径由自动测试覆盖。
- [x] 明确不做：不实现图片、文件、语音等富媒体。

Qt-11 使用 `1A + 2A + 3A` 完成单一阶段。双账号云端验收覆盖发送端 HTTP 提交后的权威快照同步、在线对端 WebSocket 实时接收与连续短消息显示；联调中修正部署数据后恢复消息查询，并关闭消息正文继承 Windows 深色系统文字色的界面缺陷。公共协议和服务器业务代码未改动，Linux 稳定基线仍为 CTest 241/241。

#### Qt-12：历史与搜索（实际约 720 行生产代码）

- [x] 完成课程固定提交、当前查询全链路和 Qt-11 状态边界审计，见 `qt-message-history-search-learning.md`。
- [x] 用户确认 `1A + 2A（小时级细化）+ 3A`：非模态独立窗口、自然小时闭区间、忠实保留服务端结果顺序与非文字占位。
- [x] 实现时间范围历史、关键词搜索和独立非模态结果窗口。
- [x] 建立不会污染当前会话、未读、草稿和通知状态的历史结果模型。
- [x] 学习并应用 `QDateTimeEdit` 自然小时输入、独立结果模型和迟到响应隔离。
- [x] 验收：Windows CTest 27/27 覆盖同小时/反转、空关键词、空结果、服务失败、迟到响应、1,000 条结果与非文字占位；云端真实关键词、自然小时历史、空结果和会话快照失败后刷新恢复通过，云端无非文字样本。
- [x] 明确不做：不新增服务器分页协议或离线数据库。

Qt-12 使用 `1A + 2A（小时级细化）+ 3A` 完成闭环。界面只让用户选择自然小时，客户端将起始小时归一化到 `00:00`、结束小时归一化到 `59:59`，底层继续使用既有秒级闭区间协议；同一小时表示完整一小时。实际约新增 720 行生产代码和 470 行测试代码，Windows 全新 Release 构建与 CTest 27/27 通过；云端真实关键词、自然小时历史、空结果和会话快照恢复通过，非文字占位因无云端样本由自动测试覆盖。公共协议和服务器未改，Linux 稳定基线仍为 CTest 241/241。

#### Qt-13：图片与文件（实际约 1,300 行生产代码）

- [x] 实现图片预览、文件消息和保存到本地。
- [x] 通知或历史缺少正文时，通过单文件接口懒加载。
- [x] 学习并应用 `QImageReader`、文件选择/保存、`QSaveFile` 原子写入和二进制大小控制。
- [x] 验收：Windows CTest 30/30 覆盖图片/文件往返、零字节、缺失 file_id、超限、保存失败与竞态；云端双账号覆盖实时往返、预览、历史、普通/零字节文件保存、非法图片拒绝和错误恢复。
- [x] 明确不做：不做分块上传、批量文件接口或云盘 UI。

Qt-13 使用 `1A + 2A + 3A` 完成闭环。附件沿用内联发送，发送端以权威最近消息回查落地；缺正文时才按 `file_id` 懒加载并做账号代际、同 ID 去重和失败重试。图片限制 8 MiB/16 MP，文件限制 12 MiB 且允许零字节，附件总超时 30 秒。云端当前会直接补齐正文，因此懒加载仅由自动测试覆盖；人工验收中发现并修复图片另存缺扩展名问题。服务器与 canonical 协议未改，Linux 稳定基线仍为 CTest 241/241。

#### Qt-14：语音与识别（审计后预计 850～1,150 行生产代码）

- [x] 完成课程固定实现、当前全链路、Qt-13 扩展点与 Qt Multimedia 环境审计，见 `qt-voice-message-learning.md`。
- [x] 用户确认 `1A + 2A + 3A`：点击录音形成可试听草稿、手动转文字、固定 PCM 0.5～60 秒与 30 秒附件超时。
- [x] 为 Qt 6.8.3 MSVC 2022 64-bit Kit 安装并验证 Qt Multimedia，实现录音、语音消息、回放与模拟转文字。
- [x] 通过可注入设备适配器和账号/消息代际管理音频设备、缓冲区、草稿、播放与识别生命周期。
- [x] 验收：设备格式适配后的正式全新 Windows CTest 33/33 通过；云端双账号完成录音草稿、实时收发、双端播放、模拟转写、过短失败恢复、离线重启恢复、刷新去重与历史语音闭环。
- [x] 明确不做：不接真实 ASR SDK、降噪或编码压缩。

Qt-14 使用 `1A + 2A + 3A` 完成闭环。客户端在设备原生格式与协议固定 16 kHz/mono/Int16 PCM 之间显式转换，仍以权威消息快照落地；云端 `speech` 使用可替换 Mock ASR，因此“语音识别模拟结果”只证明调用链，不代表真实识别准确率。设备热拔插、60 秒上限、畸形响应、迟到回调与缺正文懒加载等不易稳定人工触发的路径由 Windows 自动测试覆盖。

### 里程碑 E：稳定性与 Windows 交付

#### Qt-15：稳定性与交付（审计后预计 850～1,200 行生产代码）

- [x] 完成课程固定实现、当前生命周期、服务端 Session 断线语义和 Windows 部署链审计，见 `qt-stability-delivery-learning.md`。
- [x] 用户确认 `1A + 2A + 3A + 4A`：条件确认注销/退出、全量同步、最小非敏感设置、目录/ZIP/哈希/自检交付。
- [x] 实现账号级注销、HTTP 物理取消、旧响应代次隔离、Ready 断线回登录和全量同步恢复。
- [x] 完成脱敏有界日志、非敏感 `QSettings` 持久化和可重复验证的 `windeployqt` 便携交付物。
- [x] 学习并应用 `QSettings`、关闭生命周期、请求取消和 Windows 部署工具。
- [x] 验收：Windows CTest 34/34；云端双客户端、全量同步、条件注销、断线回登录、好友服务故障/恢复、设置与日志隐私检查通过；目录/ZIP/哈希/自检及包内 DLL 实际加载通过。因本机未启用 Windows 沙盒，用户接受上述证据替代另一台干净 Windows 启动并接受剩余风险。
- [x] 明确不做：不实现通知 ACK、离线数据库、透明重连、Session 续期、TLS、自动更新、代码签名或正式安装器。

审计表明，原 `350～500` 行只够简单注销入口，无法覆盖传输取消、UI/子窗口生命周期、全量恢复、日志和可重复部署。当前建议保持一个 `feature/qt-stability-delivery` 阶段，预算另含约 `750～1,050` 行自动测试与 `180～300` 行 PowerShell/部署校验/文档；确认语义前不写生产代码。

Qt-15 使用 `1A + 2A + 3A + 4A` 完成闭环。客户端统一清理账号域状态并物理取消 HTTP、主动关闭 WebSocket，以代次隔离迟到回调；全量同步保留文字草稿并支持业务服务恢复后整体重试。Windows 自动门槛为 CTest 34/34，云端真实验收覆盖双客户端在线消息、文字/语音草稿、条件注销、Ready 断线回登录、历史快照恢复及好友服务暂停/重启恢复。便携目录、ZIP、SHA-256、自检和包内 Qt DLL 实际加载均通过；另一台干净 Windows 启动因环境不可用由用户明确接受为剩余风险。

## 6. 每个阶段的固定工作循环

1. 从 `master` 创建单独 `feature/qt-<slice>` 分支，在 `TASKS.md` 冻结本阶段目标、生产代码预算和文件所有权。
2. 编码前先输出只覆盖当前调用链和最多两个核心新概念的阶段学习说明，用户完成理解确认后再实现生产代码；不预先创建后续页面空壳。
3. 使用 Qt Test + `QSignalSpy` 覆盖成功、失败和边界；HTTP/WS 默认用本地 fake transport，不依赖真实服务器跑单元测试。
4. 在 Windows 执行干净 CMake 配置、完整构建和 CTest；界面阶段另做最小人工冒烟。
5. 到登录、WS、资料、消息等关键节点，再启动真实网关做端到端联调，记录准确命令和结果。
6. 精确暂存、提交和推送；验收通过后核对祖先关系并 fast-forward 合并。
7. 客户端只改动不会要求重跑 Linux 240 项服务器测试；如果修改公共线协议或服务器代码，则必须重新执行相应服务器门禁。

Qt-1 已落地 Windows 正式测试入口：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File scripts/windows/verify_qt_client.ps1 `
  -BuildDir D:\im-qt-build\qt-client-shell `
  -BuildJobs 2
```

脚本使用 `--fresh` 重新配置、完成 Release 全量构建并运行 CTest。测试窗口使用 Qt 离屏平台插件，但窗口用例仍调用 `show()`；Qt-1 另以真实 EXE 保持事件循环 2 秒完成启动冒烟。

## 7. 已冻结的实现选择

### 选择 1：客户端内部结构

- **1A（已选择）**：采用 `transport → api → state → ui` 分层，保持课程路由和可见行为，但不复制老师的巨型单例。文件稍多，却更适合约 500 行阶段、失败测试和逐层学习。
- **1B**：尽量跟随老师的 `NetClient + DataCenter` 单例结构。文件更少，但网络、状态和界面耦合较高，后期失败测试和连接状态修复更困难。

### 选择 2：界面还原目标

- **2A（已选择）**：功能与老师客户端等价，保留三栏聊天布局思路，但视觉样式简化；先理解对象、信号槽和业务链路，后期再统一美化。
- **2B**：像素级复刻老师界面及全部交互细节；预计额外增加约 1,000～1,500 行生产代码和一个视觉验收阶段。

Windows 最终默认采用 `windeployqt` 生成可直接运行的便携目录；正式安装器、自动更新、TLS 和签名若需要，项目末期另行确认，不影响现在的结构选择。

冻结边界：当前十五个实施阶段全部按 1A + 2A 验收；不在实现中同时维护 `DataCenter + NetClient` 单例另一套链路，也不因为像素级美化扩大单阶段代码量。

## 8. 固定来源

- [老师 Qt 工程](https://gitee.com/bitedu-tech/cpp-chatsystem/tree/0238559/code/client/ChatClient)
- [老师 Qt 网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
- [老师 Qt 状态中心](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [老师 Qt 登录界面](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/loginwidget.cpp)
- [Qt Protobuf 与 `qt_add_protobuf`](https://doc.qt.io/qt-6/qt-add-protobuf.html)
- [Qt 6.7 的 proto3 optional 支持](https://doc.qt.io/qt-6/whatsnew67.html)
- [Qt 6.8 Protobuf 正式模块](https://doc.qt.io/qt-6/whatsnew68.html)
- [Qt 6.8 Windows 支持矩阵](https://doc.qt.io/qt-6.8/supported-platforms.html)
- [Qt Test](https://doc.qt.io/qt-6/qttest-index.html)
