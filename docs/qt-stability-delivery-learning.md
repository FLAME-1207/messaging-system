# Qt-15 稳定性与 Windows 交付学习说明

> 阶段状态：课程固定实现与当前项目链路审计、`1A + 2A + 3A + 4A` 语义冻结、生产实现、Windows 自动门槛、便携打包与云端真实验收已经完成；功能分支已安全快进合并到 `master`。

审计日期：2026-09-15。当前项目基线：`master@f9c4d6f`，Qt-14 Windows CTest 33/33 与云端真实验收已完成。课程基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。

## 1. 本阶段真正要解决什么

Qt-15 不是继续增加一种消息类型，而是把 Qt-0 至 Qt-14 已有功能收束成一个可以长期运行、可以退出账号、发生故障后状态可信、可以复制到另一台 Windows 机器启动的客户端。

这一阶段主要学习两个核心概念：

1. **生命周期所有权**：注销、连接失效、主窗口关闭时，谁负责停止设备、取消网络、作废迟到回调、关闭账号窗口并清除内存状态；
2. **本机交付边界**：哪些非敏感偏好可以由 `QSettings` 保存，日志怎样既能诊断问题又不泄露隐私，`windeployqt` 怎样组成可重复验证的便携目录。

最终目标不是“程序一般情况下能用”，而是下面四个结果同时成立：

- 当前账号退出后，旧账号的消息、草稿、弹窗、音频和迟到响应都不能进入下一个账号；
- 在线连接仍正常时，可以用一次全量重新同步恢复所有权威视图；
- WebSocket 在 Ready 后断开时，严格回到登录页，不伪装成还能继续使用旧 Session；
- Release 客户端和运行依赖可以由脚本生成、校验并交给一台干净 Windows 机器启动。

## 2. 老师固定实现：事实与启示

### 2.1 关闭窗口

老师客户端在 `MainWidget::closeEvent()` 中只调用 `DataCenter::closeWebsocket()`。这说明课程已经意识到退出前需要关闭 WebSocket，但没有形成统一的“账号结束”编排：在途 HTTP、录音/播放、子窗口、页面草稿和缓存没有共同的清理入口。

Qt-15 不照搬一个巨型单例，而是在现有 `transport -> api -> controller -> ui` 分层上增加明确的账号生命周期协调。

### 2.2 本地持久化

老师 `DataCenter` 把 `loginSessionId` 和未读数写入 `QStandardPaths::AppDataLocation/ChatClient.json`。但老师程序仍从登录窗口启动，而且当前服务端在 WebSocket 关闭后会删除 Session；因此跨重启保存该 Session 既不能可靠恢复登录，又扩大了凭证落盘风险。

本项目继续坚持：Session、密码、手机号、验证码、消息正文、语音、附件、草稿和识别结果都不写入本地配置。

### 2.3 日志

老师 `NetClient` 的调试输出包含密码、手机号、验证码 ID/验证码和 Session 等敏感数据；`main.cpp` 的可选消息处理器会把 Qt 日志追加到 `log.txt`。这些做法能快速观察调用链，却不能直接用于可交付客户端。

Qt-15 的日志只记录事件类别、阶段、错误类型、耗时和非敏感计数，不记录请求/响应正文、凭证、完整路径或用户内容。

### 2.4 Windows 部署

老师 CMake 有基础安装目标，但没有形成“构建 Release -> 收集 Qt 依赖 -> 校验关键插件 -> 生成清单”的可重复交付门槛。Qt-15 需要把这条过程固化为仓库脚本，而不是依赖人工复制 DLL。

## 3. 当前项目已经具备的安全基础

### 3.1 旧响应代次隔离已经存在

`ProfileController`、`FriendController`、`SessionController`、`MessageController`、`MessageHistoryController`、`AttachmentController` 和 `VoiceController` 的 `clear()` 都会推进代次并清理账号状态。`RealtimeController` 也用连接代次拒绝旧 WebSocket 回调。

所以 Qt-15 不需要重写所有控制器，而是需要保证每条账号结束路径都**统一且按顺序**调用这些已有能力。

### 3.2 Session 只保存在内存

`AuthController::invalidateSession()` 会推进认证代次、清空内存 Session 并恢复登录状态。当前没有 `QSettings`、注册表或 JSON 中的 Session 副本，这是应当保留的隐私边界。

### 3.3 Ready 后断线已经回登录

当前 `RealtimeController` 在鉴权完成前允许人工重试；进入 Ready 后若连接断开或出错，则发出 `authenticationLost`，`AppWindow` 清理各控制器并回到登录页。

这与服务端语义一致：网关关闭当前拥有者的 WebSocket 时会移除 Redis Session 和在线状态。旧 Session 已无效，因此 Qt-15 **不实现透明自动重连**。若未来要无感重连，必须先设计新的服务端续期/恢复协议，不能只改客户端。

### 3.4 传输对象已有基础清理

`QtWebSocketTransport` 能主动 `close()`，重置时断开回调并终止旧 socket；`QtHttpTransport` 的单次请求有总超时，超时后会 `abort()` 对应 `QNetworkReply`。

缺口是 HTTP 传输没有账号级 `cancelAll()`。控制器代次能保证迟到结果不污染状态，但旧上传或下载仍可能继续占用网络和内存直到完成或超时。Qt-15 应同时做到“逻辑作废”和“物理取消”。

## 4. 当前缺口与风险

| 缺口 | 现状 | 风险 | Qt-15 目标 |
|---|---|---|---|
| 显式注销 | 主界面没有注销入口 | 用户只能关程序；账号切换路径不完整 | 有明确注销动作并回登录 |
| 统一清理 | `AppWindow` 在鉴权丢失时逐项清控制器 | 容易漏掉后续新增状态 | 收敛为一条账号结束编排 |
| HTTP 取消 | 只有单请求超时，没有 `cancelAll()` | 大附件仍传输，退出不够及时 | 终止所有当前账号请求 |
| 页面状态 | `SessionPage` 保存文字草稿、附件/语音待执行动作 | 下一个账号可能看到旧 UI 内存 | 提供账号级 clear/reset |
| 子窗口 | 历史、资料、好友、群成员、图片预览可独立存在 | 退出后仍显示旧账号内容 | 注销/失效时统一关闭 |
| 全量恢复 | 各页面各自刷新 | 局部成功会造成视图版本不一致 | 一个可重试的全量同步动作 |
| 设置 | 只有命令行和默认地址 | 窗口位置等体验无法保存 | 仅持久化非敏感偏好 |
| 日志 | 几乎只有配置错误输出 | 便携环境故障难以定位 | 有界、脱敏、可定位的本地日志 |
| 部署 | 构建门槛不生成正式交付物 | 手工复制可能漏 DLL/插件 | 脚本生成并验证便携包 |

尤其要区分两个概念：

- **作废回调**解决“旧结果不能改新状态”；
- **取消请求**解决“已经无用的工作应尽快停止”。

二者缺一不可。

## 5. 建议的生命周期调用链

建议把注销、认证失效和窗口关闭都汇入同一个账号结束函数，但传入不同原因和是否显示登录页：

```text
用户点击注销 / Ready 后断线 / 主窗口关闭
  -> AccountLifecycleCoordinator::endAccount(reason, destination)
     -> 禁止新的提交并推进生命周期代次
     -> 停止录音、播放、识别与待处理附件动作
     -> QtHttpTransport::cancelAll()
     -> RealtimeController::disconnect()/clear()
     -> 清理 profile / friend / session / message / history / attachment / voice
     -> 清除 SessionPage 草稿、选择、提示和待执行动作
     -> 关闭所有账号相关非模态窗口
     -> 清除 AuthController 内存 Session
     -> destination == Login 时显示登录页
```

这里的顺序很重要：先禁止新操作并作废代次，再停止外部工作，最后清 UI 和 Session。否则取消网络时发出的回调可能在清理过程中再次修改页面。

主窗口关闭最终仍交给 Qt 对象树析构，但显式结束账号可以让测试准确验证清理顺序，而不是把正确性寄托在析构碰巧发生。

## 6. 全量重新同步不是重新登录

全量同步只在 WebSocket 仍处于 Ready、Session 仍有效时执行：

```text
点击“重新同步全部”
  -> 暂时禁止重复刷新
  -> 为 profile/friend/session/message 快照推进各自代次
  -> 刷新本人资料
  -> 刷新好友 + 待处理申请
  -> 刷新会话列表
  -> 若原选中会话仍存在，刷新其最近消息
  -> 重新应用当前选择和未读可见状态
  -> 全部结束后恢复按钮；失败项可再次整体重试
```

全量同步应保留尚未发送的文字草稿，但不保留已经开始上传、识别或录音的在途动作。快照之间可能部分成功，因此界面必须显示总体失败，并允许再次完整执行；不能在任一子请求失败后宣称“消息已同步”。

Ready 后断线则走账号结束链，不执行这条刷新链，因为服务端已使 Session 失效。

## 7. `QSettings` 的边界

`QSettings` 适合保存窗口几何、上次顶层页签等偏好。在 Windows 原生格式下通常由系统配置存储承载；使用默认构造方式前，应在 `main.cpp` 设置稳定的 organization/application 名称。

建议只保存：

- 主窗口位置和大小，并在恢复时限制到当前可见屏幕；
- 上次选择的顶层页签（会话/好友），但不保存具体会话或用户 ID；
- 允许未来加入纯显示偏好，例如日志级别或是否自动滚动。

明确禁止保存：

- Session、密码、手机号、验证码 ID/验证码；
- 用户 ID、会话 ID、消息 ID、未读数和任何消息正文；
- 图片、文件、PCM、转写结果或未发送草稿；
- 未经用户确认的内部服务器地址和本机完整文件路径。

命令行的 `--http-base-url` / `--ws-url` 继续用于环境切换并保持最高可见性；本阶段是否增加地址设置 UI 由选择 3 决定。

## 8. 隐私日志设计

建议日志放在 `QStandardPaths::AppLocalDataLocation` 下，采用 1 MiB 当前文件加 1 个备份的有界轮转。可记录：

- 时间、级别、组件和稳定事件名；
- HTTP 路由模板、结果类别、错误码和耗时；
- WebSocket 状态转换和协议错误类别；
- 刷新批次结果、消息数量、附件大小区间、音频时长区间；
- 程序版本、Qt 版本和平台插件加载结果。

禁止记录：

- URL query、请求/响应正文、Authorization/Cookie；
- Session、密码、手机号、验证码、用户输入与消息文字；
- 文件内容、文件名、完整本地路径、语音或识别结果；
- 可直接关联账号的完整用户 ID、会话 ID、消息 ID、file_id。

如诊断确实需要关联同一次运行中的对象，只使用进程内短编号，例如 `request#12`，程序重启后不保持映射。

## 9. Windows 便携交付

Qt 官方 `windeployqt` 会扫描目标 EXE 并复制 Qt 库、平台插件、图像格式、翻译及相关运行时依赖；它不能替代项目自己的完整性检查，也不保证自动收集所有非 Qt 第三方库。

推荐脚本流程：

```text
全新 Release 配置与完整构建
  -> CTest 全部通过
  -> 创建版本化临时交付目录
  -> 复制 im_qt_client.exe
  -> 使用同一 Qt 6.8.3 MSVC Kit 的 windeployqt --release
  -> 显式校验 Core / Gui / Widgets / Network / WebSockets / Multimedia
  -> 校验 platforms/qwindows、multimedia/FFmpeg 和 MSVC 运行库
  -> 从交付目录执行 --self-check
  -> 生成文件清单与 SHA-256
  -> 压缩为 zip，再从解压目录启动冒烟
```

`--self-check` 只检查无需账号和服务器的启动前提，例如配置可读、Qt 插件可加载、Protobuf 版本可用、日志目录可创建；它不能伪造真实登录或云端联调。

正式安装器、代码签名、自动更新和 TLS 不属于 Qt-15。

## 10. 自动测试与人工验收

### 10.1 Windows 自动测试

在现有 33 个测试程序基础上，预计新增/扩展：

- 生命周期协调：注销、认证失效、关闭窗口、重复结束、不同清理顺序和下一账号隔离；
- HTTP 传输：多请求 `cancelAll()`、取消与完成竞态、取消后新账号请求不受影响；
- 页面与窗口：文字/语音草稿清理、录音/播放停止、历史与预览窗口关闭；
- 全量同步：全部成功、部分失败、重复点击、迟到快照、选中会话消失和保留文字草稿；
- `QSettings`：首次启动、合法恢复、损坏/越界几何回退和敏感键不存在；
- 隐私日志：轮转、并发消息、不可写目录回退，以及样本日志中不出现测试凭证/正文/路径；
- 部署脚本：关键 DLL/插件、清单、哈希、便携 EXE 和 `--self-check` 门槛。

服务器协议和业务代码不变时，不重复消耗 Ubuntu 241 项全量门槛；仍需在云端做真实服务故障/恢复验收。

### 10.2 人工验收

1. 双客户端分别登录，制造文字草稿、语音草稿、打开历史/图片预览，再注销；确认所有账号内容消失且第二账号无残留；
2. 正常连接时执行全量同步，确认好友、申请、会话、选中会话最近消息一致且消息不重复；
3. 暂停一个业务服务，触发刷新失败，恢复服务后再次全量同步成功；
4. 断开 Ready WebSocket，确认立即回登录；重新登录后通过权威快照恢复；
5. 在没有 Qt 开发环境的 Windows 账号或干净机器上解压便携包，运行 `--self-check` 并启动登录页；
6. 检查设置和日志，确认没有 Session、密码、手机号、验证码、正文和完整文件路径。

### 10.3 当前自动证据

- 正式全新命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-stability-delivery-full -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 完整 Release 构建和 CTest 34/34 通过，0 失败，总测试 12.86 秒；消除日志返回值警告并完成同步按钮反馈后，最终增量复验仍为 34/34、0 失败、10.50 秒。
- 新增自动覆盖：两项在途 HTTP 批量取消且每项只回调一次、主动 WebSocket 断开拒绝迟到事件且不误报认证失效、窗口设置只出现几何/顶层页签、账号清理移除文字草稿、固定事件日志轮转且无凭证字段。
- 正式自动打包命令：`scripts/windows/package_qt_client.ps1 -BuildDir D:\im-qt-build\qt-stability-delivery-full -OutputRoot D:\im-qt-package\qt15-candidate -Version 0.15`；关键 Qt/Multimedia/FFmpeg/平台插件与 MSVC 运行库校验通过，目录内和 ZIP 解压后的 `--self-check` 均返回 Qt 6.8.3、客户端 0.15 成功。
- 自动交付物位于 `D:\im-qt-package\qt15-candidate`，包含版本化目录、ZIP 和 `SHA256SUMS.txt`；该目录不进入 Git。
- `windeployqt` 报告未发现 `dxcompiler.dll`/`dxil.dll`，但已部署 `opengl32sw.dll`、`D3Dcompiler_47.dll`，目录与解压自检均通过；是否能在真正干净 Windows 环境启动仍必须由人工验收确认。

### 10.4 云端与 Windows 人工验收

2026-09-15，用户使用云端完整微服务栈、Windows 本地 HTTP/WebSocket SSH 隧道和 `D:\im-qt-package\qt15-candidate` 完成以下验收：

- 云端五个基础组件均为 `active`，文件、用户、消息存储、好友、消息转发、语音和网关七个业务服务均为 `ready`，Windows 本地 `127.0.0.1:9000/9001` 分别监听 HTTP 与 WebSocket 转发；
- `qt0904b` 与 `qt0907d` 双客户端同时 Ready，`QT15-ONLINE-ACCEPT` 由发送端权威快照显示，并在在线接收端无需刷新实时出现；
- “重新同步全部”完成资料、好友、会话和当前消息刷新并保留未发送文字草稿；文字草稿和 4.1 秒语音草稿都触发 1A 条件确认，选择取消时草稿保留，确认退出并重新登录后草稿清除；
- 无草稿关闭不弹确认；单客户端保存后，窗口几何和“好友”顶层页签均在重启登录后恢复，登录账号、密码和 Session 没有恢复；
- Ready 状态下停止 SSH 隧道后，客户端立即提示连接断开、作废 Session 并回到登录页；重建隧道并重新登录后，历史查询恢复 `QT15-ONLINE-ACCEPT`；
- 暂停好友服务后，全量同步显示“当前没有可用的业务服务节点”并保留已有好友行；暂停超过 Etcd 租约后单纯 `SIGCONT` 不会恢复已失效注册，受控重启好友服务并重新注册后再次全量同步成功；
- 注册表设置仅出现 `geometry` 和 `topLevelTab`；有界日志为 1,283 字节，账号、手机号、验收正文、Session/密码关键词、端点和完整盘符路径命中均为 0，所有行均匹配固定事件格式；
- 运行中的 Qt6 Protobuf、WebSockets、Network、Multimedia、Widgets、Gui、Core 和 Svg DLL 均从版本化便携目录加载，没有借用 Qt 开发 Kit。

本机未启用 Windows 沙盒，也没有提供另一台无 Qt 开发环境的干净 Windows。因此该环境启动未被直接执行；用户明确接受“ZIP 解压后 `--self-check`、便携目录真实 GUI/云端运行、包内 DLL 实际加载”作为替代证据，并接受这一项剩余风险。该接受不改变 `dxcompiler.dll`/`dxil.dll` 警告记录，也不将未执行项描述为已在干净机器通过。

## 11. 范围与代码预算

原路线图 `350～500` 行只够一个简单注销入口，无法同时覆盖传输取消、UI/子窗口生命周期、全量恢复、脱敏日志和可重复交付。审计后的合理预算为：

- 生产 C++/QSS/CMake：约 `850～1,200` 行；
- 自动测试：约 `750～1,050` 行；
- PowerShell、部署校验与文档：约 `180～300` 行。

建议仍保持一个 Qt-15 阶段和一个 `feature/qt-stability-delivery` 分支，内部按“生命周期 -> 全量恢复 -> 设置/日志 -> 部署 -> 验收”顺序提交，避免把最后的交付状态拆散。

明确不做：通知 ACK、消息离线数据库、透明 WebSocket 重连、Session 续期、TLS、崩溃上报、自动更新、正式安装器、代码签名、服务端协议或业务修改。

## 12. 已确认的四组语义

### 选择 1：注销与退出确认

- **1A（已选择）**：平时注销/退出立即执行；仅当存在未发送文字草稿、语音草稿、正在录音或发送中的操作时弹出确认。确认后统一取消请求、清理账号状态并继续。
- **1B**：注销/退出始终立即执行，不做条件确认。实现更直接，但误操作可能丢失草稿。

### 选择 2：全量恢复入口

- **2A（已选择）**：增加一个“重新同步全部”动作，串起资料、好友/申请、会话和当前消息；保留文字草稿，部分失败可整体重试。
- **2B**：只保留现有分散刷新按钮。改动较少，但不能形成统一恢复门槛，也较难证明多个视图来自同一轮权威快照。

### 选择 3：本地设置范围

- **3A（已选择）**：只保存窗口几何和顶层页签；服务器地址继续只由默认值或命令行参数提供。
- **3B**：额外增加 HTTP/WebSocket 地址设置 UI 并持久化校验后的地址，命令行仍覆盖它。环境切换更方便，但扩大 UI、测试和本机配置暴露面。

### 选择 4：便携交付物

- **4A（已选择）**：生成版本化目录、zip、SHA-256 清单和 `--self-check`，并验证解压后启动。
- **4B**：只生成经 `windeployqt` 处理的目录和依赖检查，不生成 zip、哈希与自检入口。步骤更少，但交付完整性与复现能力较弱。

冻结组合：`1A + 2A + 3A + 4A`。

脱敏有界日志属于本阶段稳定性要求，不单独作为可选项；无论选择哪组语义，都不会保存登录凭证或用户内容。

## 13. 建议阅读顺序

1. `client/qt/include/im/qt/app_window.h` 与 `client/qt/src/app_window.cpp`：先看认证成功和 `authenticationLost` 如何编排页面与控制器；下一步才能判断统一账号结束入口应放在哪里。
2. `client/qt/src/realtime_controller.cpp`、`client/qt/src/qt_websocket_transport.cpp`：理解 Ready 后断线为何必须回登录，以及旧连接代次怎样工作；随后对照 HTTP 的物理取消缺口。
3. `client/qt/src/qt_http_transport.cpp`：重点看单请求超时、`QNetworkReply::abort()` 和回调收尾；这是设计 `cancelAll()` 的基础。
4. 各 `*Controller::clear()` 与 `client/qt/src/session_page.cpp`：区分领域状态已经清理的部分和草稿/弹窗仍遗漏的 UI 状态；下一步形成统一生命周期清单。
5. `client/qt/src/main.cpp` 与 `client/qt/src/app_config.cpp`：看应用元数据和配置入口；再理解 `QSettings` 只保存非敏感偏好的原因。
6. `scripts/windows/verify_qt_client.ps1` 与 `client/qt/CMakeLists.txt`：从现有全新构建/CTest 门槛继续接出便携打包，而不是另造一条不可验证流程。
7. `client/qt/tests/app_window_test.cpp`、`client/qt/tests/realtime_controller_test.cpp` 及各控制器测试：先看已有账号代次和断线测试，再补注销、物理取消、全量同步与部署边界。

## 14. 官方参考

- [Qt 6.8 QSettings](https://doc.qt.io/qt-6.8/qsettings.html)
- [Qt 6.8 Windows Deployment](https://doc.qt.io/qt-6.8/windows-deployment.html)
- [Qt 6.8 Deploying Qt Applications](https://doc.qt.io/qt-6.8/deployment.html)
- [Qt Logging](https://doc.qt.io/qt-6.8/qtlogging.html)
- [QNetworkReply::abort](https://doc.qt.io/qt-6/qnetworkreply.html)
