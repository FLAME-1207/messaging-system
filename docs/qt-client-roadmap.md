# Qt 客户端分阶段实现路线

> 规划日期：2026-08-26。课程事实以老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 为准；当前服务器稳定基线为网关 CTest 240/240。本文只规划 Qt 客户端，不复制课程完整实现，不开始功能编码。

## 1. 目标与学习约束

Qt 客户端是本项目的正式交付部分，通过 HTTP 向网关发送 Protobuf 请求，通过 WebSocket 接收二进制 Protobuf 通知。本阶段既要完成课程可见业务，也要让没有 Qt 基础的 C++ 学习者能够逐步理解代码。

固定执行规则：

1. 使用 Qt 6、Qt Widgets、C++17，正式目标平台为 Windows x64。
2. 每个实施阶段通常新增约 300～600 行手写生产代码；预计明显超过 650 行时，在实现前继续拆分。
3. 生产代码预算包含手写 `.h/.cpp/.ui/.qrc/CMakeLists.txt/.proto`，不包含测试、文档、资源二进制和 Protobuf 自动生成代码。
4. 每阶段只引入当前链路必需的 Qt 概念，并形成一个可以构建、测试和观察结果的小闭环。
5. 每阶段独立使用功能分支，完成成功、失败和边界测试后再合并；上一阶段未关闭时不并行实现下一阶段。
6. 每次交接提供动态“建议阅读顺序”，先读生产调用链，再读最小成功测试和失败边界测试。
7. 手写类成员使用 `_` 前缀；每个手写 C++ 函数实现末尾添加简体中文“函数名：作用”注释。

老师客户端约有 8,362 行物理 C++/头文件代码，其中约 6,803 行非空；加上协议、CMake、UI 和资源清单后约 9,227 行。因此十五个约 500 行的阶段与课程客户端体量相符，不会把完整客户端压缩到单次大提交。

## 2. 当前真实基线

当前 `client/qt/` 已有：

- 独立的 `CMakeLists.txt`；
- `base/user/file/friend/message_storage/message_transmit/notify/gateway/speech_recognition` 共 9 份 Qt 外部边界协议；
- `qt_add_protobuf` 生成 `im_qt_proto` 静态库的入口。

当前尚未具备：

- 可执行程序、`QApplication` 或任何 Widgets 页面；
- HTTP、WebSocket、客户端状态和业务模型；
- Qt Test/CTest 客户端测试；
- Windows Qt 运行时部署。

客户端协议与服务器内部 RPC 协议必须继续分离。Qt `user.proto` 不包含内部批量用户查询；Qt 与服务端文件协议的 `repeated/map`、部分 `optional` 和文件名也存在课程指定差异，不能直接链接服务器 Google Protobuf/brpc 生成物。

本机审计结果：

- 已安装带 MSVC x64 工具链的 Visual Studio 2022；
- VS 自带 CMake 3.31.6 和 Ninja 1.12.1，只是当前未加入普通 PowerShell 的 `PATH`；
- 尚未检测到 Qt 6、`Qt6Config.cmake`、qmake、qtpaths、windeployqt 或可供 Qt 使用的 protoc；
- 因此环境准备必须先于第一行 Qt 功能代码，但安装过程不计入生产代码阶段。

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

测试代码不计入下表生产代码预算。行数是评审粒度，不是为了凑数的硬指标；合理类型和模块边界优先。

### 里程碑 A：Qt 基础与可测试网络

| 阶段 | 可验收结果 | 本阶段新概念 | 预计生产代码 | 关键验证与明确不做 |
|---|---|---|---:|---|
| Qt-1 工程骨架 | Qt6-only CMake、9 协议正式生成、最小窗口、资源入口和可注入地址配置 | `QApplication`、事件循环、对象树、AUTOMOC/AUTORCC | 300～500 | 干净配置/构建、窗口启动、配置合法/非法、登录/鉴权/资料协议往返与截断失败；不加入真实网络 |
| Qt-2 HTTP/Protobuf 基础 | 请求 ID、统一错误、POST、Content-Type、超时、解析和响应 ID 校验 | `QObject`、信号槽、`QNetworkAccessManager`、`QNetworkReply`、`deleteLater` | 400～550 | fake HTTP 成功、业务失败、畸形 PB、超时、拒绝连接、响应 ID 不匹配；不写业务页面 |

环境安装和 Qt Kit 验证记作 **Qt-0**，不计代码量：固定 Qt 6.8.x MSVC 2022 x64，确认 Protobuf/Widgets/Test、CMake、Ninja、编译器和 protoc 可用。

### 里程碑 B：用户首个纵向闭环

| 阶段 | 可验收结果 | 本阶段新概念 | 预计生产代码 | 关键验证与明确不做 |
|---|---|---|---:|---|
| Qt-3 用户名登录与注册 | 登录/注册表单、输入校验、重复提交保护、两条真实 API、仅内存 Session | Widgets 布局、输入控件、validator、页面切换 | 400～550 | 成功/失败、空输入、重复点击、失败不污染 Session；不保存密码或 Session |
| Qt-4 WebSocket 鉴权 | 建连、首帧鉴权、解析 `ClientAuthenticationRsp`、连接状态机 | `QWebSocket`、`QTimer`、异步状态机 | 400～550 | 成功/失败、5 秒超时、文本/畸形帧、重复响应、鉴权前通知、断线注销；暂不应用业务通知 |
| Qt-5 个人资料只读 | `get_user_info`、当前用户状态、基础主窗口和本人资料展示，进入 Ready | 页面协调器、状态驱动 UI、图片展示 | 350～500 | 登录→WS 鉴权→资料真实闭环；空头像、资料失败、Session 失效；不修改资料 |
| Qt-6 手机号认证 | 验证码申请、验证码 ID 生命周期、手机号注册/登录和模式切换 | `QTimer`、倒计时、表单复用 | 450～600 | 手机格式、冷却、号码变化、错码/过期码、模拟短信联调；不接真实短信 SDK |
| Qt-7 资料修改 | 昵称、签名、头像、手机号换绑，成功后更新客户端状态 | `QDialog`、`QFileDialog`、图像与字节转换 | 450～600 | 四接口成功/失败、空头像、2 MiB/超限、换绑错码、重查验证；不做裁剪器和头像回收 |

Qt-5 完成时即关闭第一条最小纵向链路，不等待后续用户功能全部写完。

### 里程碑 C：好友与会话

| 阶段 | 可验收结果 | 本阶段新概念 | 预计生产代码 | 关键验证与明确不做 |
|---|---|---|---:|---|
| Qt-8 好友列表、搜索与申请 | 好友列表模型、用户搜索、详情和发送申请 | `QAbstractListModel`、model/view、搜索防抖 | 450～600 | 空/大列表、无结果、旧搜索响应、重复申请；暂不处理申请或删除 |
| Qt-9 申请处理、删除与通知 | 申请列表、同意/拒绝、删除好友，应用好友三类 WS 通知 | 自定义信号、异步对话框、幂等模型更新 | 450～600 | 重复/乱序通知、通知先于列表、通知缺失后的刷新恢复；不处理群聊消息 |
| Qt-10 会话与群聊 | 会话选择、单聊/群聊详情、成员查询、建群，应用新会话通知 | selection model、模态对话框、组合列表 | 500～600 | 空会话、单聊/群聊、重复成员、通知先到/后到；暂不加载消息 |

### 里程碑 D：消息与媒体

| 阶段 | 可验收结果 | 本阶段新概念 | 预计生产代码 | 关键验证与明确不做 |
|---|---|---|---:|---|
| Qt-11 文字消息实时闭环 | 消息模型、最近消息、编辑/展示、文字发送、实时通知、未读数和会话置顶 | 自定义 delegate、滚动定位、跨模型更新 | 500～650 | 双客户端收发、发送失败、非当前会话、重复通知、存储延迟后刷新；不做富媒体 |
| Qt-12 历史与搜索 | 时间范围历史、关键词搜索和独立结果窗口 | `QDateTimeEdit`、结果模型 | 400～550 | 起止相等/反转、空关键词、空结果、服务失败、大结果；不新增分页协议 |
| Qt-13 图片与文件 | 图片预览、文件消息、缺正文时懒加载、保存到本地 | `QImageReader`、文件选择/保存、二进制边界 | 500～600 | 图片/文件往返、零字节、缺失 ID、超限、保存失败；不做分块上传和云盘 UI |
| Qt-14 语音与识别 | 录音、语音消息、回放或转文字，最后引入 Multimedia | Qt Multimedia、音频设备与缓冲区 | 450～600 | 无麦克风、设备丢失、空录音、识别失败、模拟 ASR；不接真实 ASR、降噪或压缩 |

### 里程碑 E：稳定性与 Windows 交付

| 阶段 | 可验收结果 | 本阶段新概念 | 预计生产代码 | 关键验证与明确不做 |
|---|---|---|---:|---|
| Qt-15 稳定性与交付 | 注销/取消请求、旧响应隔离、断线回登录、全量刷新恢复、隐私日志、非敏感配置持久化、Windows 打包 | `QSettings`、关闭生命周期、`windeployqt` | 350～500 | 全套 Qt Test、双客户端端到端、服务故障/恢复、干净 Windows 环境启动；不做通知 ACK、TLS、自动更新 |

## 6. 每个阶段的固定工作循环

1. 从 `master` 创建单独 `feature/qt-<slice>` 分支，在 `TASKS.md` 冻结本阶段目标、生产代码预算和文件所有权。
2. 先讲解本阶段最多两个新 Qt 概念，再实现生产代码；不预先创建后续页面空壳。
3. 使用 Qt Test + `QSignalSpy` 覆盖成功、失败和边界；HTTP/WS 默认用本地 fake transport，不依赖真实服务器跑单元测试。
4. 在 Windows 执行干净 CMake 配置、完整构建和 CTest；界面阶段另做最小人工冒烟。
5. 到登录、WS、资料、消息等关键节点，再启动真实网关做端到端联调，记录准确命令和结果。
6. 精确暂存、提交和推送；验收通过后核对祖先关系并 fast-forward 合并。
7. 客户端只改动不会要求重跑 Linux 240 项服务器测试；如果修改公共线协议或服务器代码，则必须重新执行相应服务器门禁。

Windows 正式测试入口将在 Qt-1 中落地，目标形态为：

```powershell
cmake -S client/qt -B build/qt-windows -G Ninja `
  -DCMAKE_PREFIX_PATH=<Qt-MSVC-x64>
cmake --build build/qt-windows
ctest --test-dir build/qt-windows --output-on-failure
```

测试窗口在 CI/自动运行时使用 Qt 的离屏平台插件；人工冒烟仍在正常桌面窗口执行。

## 7. 开始编码前需要确认的两项选择

### 选择 1：客户端内部结构

- **1A（推荐）**：采用 `transport → api → state → ui` 分层，保持课程路由和可见行为，但不复制老师的巨型单例。文件稍多，却更适合约 500 行阶段、失败测试和逐层学习。
- **1B**：尽量跟随老师的 `NetClient + DataCenter` 单例结构。文件更少，但网络、状态和界面耦合较高，后期失败测试和连接状态修复更困难。

### 选择 2：界面还原目标

- **2A（推荐）**：功能与老师客户端等价，保留三栏聊天布局思路，但视觉样式简化；先理解对象、信号槽和业务链路，后期再统一美化。
- **2B**：像素级复刻老师界面及全部交互细节；预计额外增加约 1,000～1,500 行生产代码和一个视觉验收阶段。

Windows 最终默认采用 `windeployqt` 生成可直接运行的便携目录；正式安装器、自动更新、TLS 和签名若需要，项目末期另行确认，不影响现在的结构选择。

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
