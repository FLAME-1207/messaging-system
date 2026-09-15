# Qt-14 语音消息与模拟识别学习说明

> 阶段状态：课程与当前链路审计、`1A + 2A + 3A` 语义冻结和生产实现已完成。Qt Multimedia 已安装到同一 MSVC Kit，设备格式适配后的正式全新 Release 构建与 CTest 33/33 通过；云端双账号真实录制、播放、模拟识别、失败恢复、离线恢复和历史消息验收均已通过，`feature/qt-voice-message@08e36e5` 已 fast-forward 合并到 `master`。

审计日期：2026-09-14。语义确认日期：2026-09-15。项目审计提交：`master@b86b15a`。课程基线：老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`。

## 1. 本阶段要学会什么

Qt-14 不是简单增加一个“语音”按钮，而是把三条生命周期接到已有消息闭环：

1. 麦克风把固定格式的原始 PCM 连续写入缓冲区，录音停止后才形成可发送正文；
2. 语音仍通过 `new_message` 发送，并像图片一样等待服务器持久化后的权威消息；
3. 播放与“转文字”都可能先经过 `file_id` 懒加载，并分别具有独立的失败、重试和迟到响应状态。

本阶段只学习两个新的 Qt 核心概念：

- `QAudioSource` / `QAudioSink` 的设备、格式、状态和错误生命周期；
- 每条语音消息的加载、播放、识别状态如何与账号代际和消息 ID 绑定。

## 2. 一条语音为什么能被正确播放

课程客户端和当前服务端协议传输的是**无容器头的原始 PCM 字节**。协议本身没有采样率、声道、位深、编码器或时长字段，所以客户端两端和 ASR 必须遵守同一项隐式约定：

| 参数 | 课程约定 | 含义 |
|---|---:|---|
| 采样率 | 16,000 Hz | 每秒 16,000 个采样帧 |
| 声道 | 1 | 单声道 |
| 样本格式 | Int16 | 每个样本 2 字节、有符号整数 |
| 字节率 | 32,000 B/s | `16000 × 1 × 2` |

因此可以由正文长度推算时长：`duration = bytes / 32000.0`。例如 60 秒原始音频为 1,920,000 字节，即 1.92 MB（约 1.83 MiB）。这个推算只在固定 PCM 约定成立时有效；任意非空字节即使能通过 Protobuf，也不一定是可播放音频。

当前 `SpeechMessageInfo` 只有 `file_id` 与 `file_contents`。不新增格式或时长字段，意味着 Qt-14 必须固定上述格式，并把“格式约定”写进录制、播放、校验和测试，而不能根据消息猜测格式。

## 3. 老师固定实现：事实

### 3.1 录音与发送

课程调用链如下：

```text
按住语音按钮
  -> MessageEditArea::soundRecordPressed()
  -> SoundRecorder::startRecord()
  -> QAudioSource(16 kHz / mono / Int16)
  -> 固定临时文件 tmpRecord.pcm

松开语音按钮
  -> SoundRecorder::stopRecord()
  -> soundRecordDone(path)
  -> MessageEditArea::sendSpeech(path)
  -> DataCenter::sendSpeechMessageAsync()
  -> NetClient::sendMessage(SPEECH_TYPE)
  -> /service/message_transmit/new_message
```

课程端把完整 PCM 文件读入 `QByteArray`，构造 `MessageContent.SPEECH`，发送时把 `file_contents` 内联到请求里。`file_id` 此时不可用；消息存储服务上传文件后才生成它。

### 3.2 接收、播放与转文字

```text
最近/历史/实时 MessageInfo
  -> Message::load() 保存 file_id 与可选正文
  -> MessageContentLabel 显示 [语音]
  -> 正文缺失时 get_single_file(file_id)

左键语音气泡
  -> SoundRecorder::startPlay(content)
  -> 写入 tmpPlay.pcm
  -> QAudioSink(16 kHz / mono / Int16)

右键“语音转文字”
  -> DataCenter::speechConvertTextAsync(file_id, content)
  -> /service/speech/recognition
  -> speechConvertTextDone(file_id, text)
  -> 把气泡文字替换为识别结果
```

老师客户端通过 `file_id` 在全局信号中关联识别结果；`file_id` 不会发给语音服务，只是客户端自身的回调标识。识别请求实际只包含登录 Session 和完整音频正文。

### 3.3 课程端已经揭示的工程风险

以下是对固定源码的风险分析，不是要否定课程功能：

- `SoundRecorder` 是全局单例，并固定复用两个临时 PCM 文件；并发录音/播放和账号切换缺少明确所有权。
- 默认设备不支持格式时构造函数直接返回，但录音/播放指针可能仍为空；之后点击按钮存在空指针风险。
- 没有检查临时文件打开失败、`QAudioSource/QAudioSink` 启动失败、无麦克风、无扬声器或运行中设备拔出。
- 按下立即录制、松开立即发送，没有最短/最长时长、取消、试听或防误触状态。
- 发送成功后课程端本地构造最终消息；本项目 Qt-11 已确定服务器快照才是权威状态，Qt-14 不回退到本地伪造气泡。
- 播放和识别失败主要写日志，界面缺少按消息区分的失败与重试；识别文字只替换当前控件，刷新后不会保留。

## 4. 当前项目事实

### 4.1 服务端链路已经存在

当前服务器已经具备完整路由：

```text
Qt /service/speech/recognition
  -> 网关校验 session_id 并覆盖可信 user_id
  -> Etcd 发现 /service/speech_service
  -> SpeechServiceImpl::SpeechRecognition()
  -> AsrClient::Recognize()
```

生产入口当前注入 `MockAsrClient`：空正文返回“非法音频”失败，任意非空正文返回固定文字“语音识别模拟结果”。因此云端验收能证明鉴权、路由、RPC、响应映射和界面状态，但不能证明真实语音内容被正确识别。

语音消息本身也已贯通发送与存储：

- 转发服务要求 `SPEECH` oneof 正确、客户端不带 `file_id`、正文 presence 存在且非空；
- RabbitMQ 消费端把正文上传文件服务，再把 `file_id` 与字节大小写入消息元数据；
- 最近/历史查询会从文件服务补齐正文并返回 `file_id + file_contents`；
- 当前网关 HTTP 正文总上限为 16 MiB，但服务端没有独立语音时长或格式校验。

### 4.2 Qt-13 已铺好的扩展点

当前 Qt 客户端已经完成了部分准备：

- `ChatMessageKind::Speech`、`[语音]` 会话摘要和严格 Protobuf 映射已经存在；
- 映射允许“有内联正文”或“有非空 `file_id`”，所以实时/历史缺正文可以沿用 `AttachmentController`；
- `MessageNotificationRouter` 已能把合法语音通知送入 `MessageController`；
- 语音目前被 `ChatMessage::isVisible()` 主动隐藏，`MessageService/MessageApi` 也还没有发送语音方法；
- 主会话和历史窗口的点击处理目前只接受图片/文件，delegate 没有语音气泡或播放状态；
- `speech_recognition.proto` 已生成，但 Qt 响应中的 `errmsg`、`recognition_result` 仍是普通字符串，与 canonical 服务端的 `optional string` 存在 presence 漂移。

Qt-14 应扩展现有消息、附件和历史窗口，不创建第二套会话模型或网络单例。

### 4.3 Qt Multimedia 已安装到正式 Kit

当前正式 Kit 为 `D:\Qt\6.8.3\msvc2022_64`。用户已通过 `D:\Qt\MaintenanceTool.exe` 为该 Kit 安装 Qt Multimedia，并验证 `Qt6MultimediaConfig.cmake`、`Qt6Multimedia.dll` 和 CMake `find_package(Qt6 6.8 REQUIRED COMPONENTS Multimedia)` 可用；未复制其他 Qt 版本 DLL，也未混用 MinGW 组件。

## 5. 当前项目与课程实现的取舍

| 关注点 | 课程实现 | Qt-14 项目语义 |
|---|---|---|
| 结构 | `SoundRecorder + DataCenter + NetClient` 单例 | `audio adapter -> speech api -> controller -> ui`，复用既有消息/附件控制器 |
| 发送结果 | HTTP 成功后本地构造消息 | 延续 Qt-11/13 权威最近消息回查 |
| 音频格式 | 隐式固定 PCM | 显式常量和校验固定 16 kHz/mono/Int16 |
| 缺正文 | 每个控件各自请求文件 | 复用账号级 `AttachmentController` 去重、失败和重试 |
| 播放 | 全局播放器，气泡临时改字 | 全局单路播放状态，但用稳定消息 ID 标识当前项 |
| 识别 | 右键触发并覆盖标签 | 手动触发，逐消息显示加载/结果/失败，保留可播放气泡 |
| 设备错误 | 日志为主 | 无设备、格式不支持、文件/启动错误均给用户可恢复反馈 |
| 识别结果 | 仅当前控件临时保存 | 当前账号内存缓存；协议不支持跨重启持久化 |

## 6. 建议实现调用链

```text
SessionPage 用户意图
  -> VoiceController
     -> AudioDeviceService（录音/播放抽象）
        -> QtAudioDeviceService（QAudioSource/QAudioSink）

录音草稿确认发送
  -> MessageController::sendSpeech()
  -> MessageApi::sendSpeech()
  -> new_message（附件 30 秒总超时）
  -> 新消息 ID 基线 + 本人 + SPEECH + SHA-256 权威回查

点击权威语音气泡
  -> 若无正文：AttachmentController::request(file_id)
  -> VoiceController::play(message_id, bytes)
  -> 单路 QAudioSink 播放

手动转文字
  -> 确保正文 Ready
  -> SpeechApi::recognize(session_id, bytes)
  -> VoiceController 以账号代际 + message_id + 请求修订接收结果
  -> 展示模拟识别文字或可重试错误
```

`SpeechApi` 只负责请求/响应协议与错误映射；录音/播放设备状态不进入 API。`VoiceController` 负责跨 UI 的录音草稿、单路播放、识别缓存、迟到响应和账号切换。主会话与历史窗口只渲染状态并转发用户意图。

## 7. 状态模型

### 7.1 录音

```text
Idle -> Recording -> DraftReady -> Sending -> Idle
  |        |             |
  |        +-> Failed    +-> Discarded
  +-> Unavailable
```

- `Recording` 期间记录经过的有效 PCM 字节与时长；达到上限自动停止到草稿。
- 无设备、格式不支持、文件/缓冲区错误进入可见失败，不产生消息。
- 账号退出、会话失效、窗口关闭和明确取消都必须停止设备并丢弃草稿。
- 真正发送仍受 `MessageController` 单会话串行门槛约束。

### 7.2 播放

全客户端同一时刻只播放一条语音。播放另一条前停止上一条；再次点击当前项可以停止。状态绑定 `message_id`，不能只靠列表行号或显示文本。设备拔出、输出错误、账号切换和窗口销毁都要清理播放状态。

### 7.3 识别

每条消息使用 `Idle / Loading / Ready / Failed`。同一 `message_id` 的重复点击合并在途请求；失败允许重试；账号代际、消息 ID 和请求修订共同拒绝迟到结果。识别成功可缓存到当前账号内存，但刷新程序后恢复为未识别，因为现有协议没有保存转写结果的字段。

## 8. 必须防守的边界

1. 无默认输入/输出设备，或设备对象为 null；
2. 设备不原生支持 16 kHz/mono/Int16 时，必须以设备首选格式采集/播放并在设备边界显式转换，传入协议和服务端的内容仍只能是固定 PCM；
3. 录音启动前目标 `QIODevice` 打不开，或启动后进入错误停止；
4. 录音过短、正文为空、超过最大时长，以及停止/取消被重复触发；
5. 录音中切换会话、退出账号、关闭窗口或麦克风被拔出；
6. 播放中再次点击、切换另一条、输出设备丢失或正文下载失败；
7. 识别请求 HTTP 失败、Protobuf 截断、request ID 错配、业务失败、成功但结果缺失/为空；
8. 同一消息重复识别、上个账号迟到响应、历史窗口关闭后的回调；
9. 实时通知与最近消息快照重复到达，发送端权威消息尚未持久化；
10. 深色系统主题下语音气泡、时长、播放和识别文字仍可读。

## 9. 测试与验收计划

### 9.1 Windows 自动测试

预计新增或扩展以下测试层：

- `speech_api_test`：成功、HTTP 失败、业务失败、畸形响应、request ID 错配、缺失/空识别结果；
- `voice_controller_test`：录音成功、无设备、空/过短、上限自动停止、取消、设备错误、账号切换、单路播放、识别去重/重试/迟到响应；
- `message_api_test` 与 `message_controller_test`：语音 oneof、大小边界、30 秒超时、SHA-256 权威匹配和同步超时；
- `message_model_test`、通知、主会话和历史 UI：语音可见、方向、时长、加载/播放/识别状态、深色可读性；
- CMake 与验证脚本：Qt Multimedia 链接、测试程序总数、9 份协议生成和 EXE 门槛。

引入 Qt Multimedia 并可能对齐 Qt 协议 optional presence，必须执行全新配置、完整 Release 构建和全部 Qt CTest。

### 9.2 云端人工验收

使用两个账号完成最小真实闭环：

1. 发送端录制、试听并发送，直到权威语音气泡同步；
2. 接收端不刷新实时出现 `[语音]` 摘要，能播放并显示正确时长；
3. 手动转文字得到“语音识别模拟结果”，再次触发不破坏播放；
4. 重启接收端，通过最近/历史消息恢复语音并再次播放、识别；
5. 验证取消录音、过短录音、麦克风不可用或拒绝访问中的至少一个真实失败场景；
6. 自动测试补齐难以稳定人工制造的设备热拔插、超限、协议畸形、重复和迟到回调。

模拟 ASR 的固定结果必须在验收记录中注明，不能写成“真实语音识别准确”。

## 10. 已确认的三项语义

### 选择 1：录音交互

- **1A（已选择）**：点击开始录音，再点击停止形成草稿；草稿可试听、发送或取消。步骤多一次，但能避免误触发送，并能明确测试设备错误和草稿生命周期。
- **1B**：跟随老师“按住录音、松开发送”。操作更快、课程观感更接近，但无法试听，鼠标移出/窗口失焦/误触取消的边界更复杂。

### 选择 2：语音转文字

- **2A（已选择）**：用户手动点击“转文字”；结果显示在语音气泡下方并缓存到当前账号内存，失败保留播放能力并允许重试。不会在用户不知情时把每条语音再次发送给 ASR。
- **2B**：正文就绪后自动转文字。阅读更直接，但会让每条收到的语音额外上传一次，增加流量、隐私暴露和服务压力。

### 选择 3：时长与请求上限

- **3A（已选择）**：固定 PCM 16 kHz/mono/Int16，最短 0.5 秒、最长 60 秒（1.92 MB，约 1.83 MiB），达到上限自动停止形成草稿，发送与识别均使用附件 30 秒总超时。
- **3B**：相同格式与最短时长，但最长 30 秒（0.96 MB，约 0.92 MiB）。资源更保守，却更容易截断正常表达。

用户确认组合为 `1A + 2A + 3A`。

## 11. 冻结范围与工作量

在已确认组合下，冻结手写生产代码预算约 `850～1,150` 行，测试代码预算约 `700～1,000` 行。原路线图的 `450～600` 行没有计入可注入音频设备抽象、录音草稿、单路播放、逐消息识别状态和设备失败测试。

预计修改范围：

- 公共数据与协议：`message_service`、Qt `speech_recognition.proto` 的相关 presence；
- API：扩展 `MessageApi`，新增 `SpeechApi`；
- 状态：扩展 `MessageController`，新增 `VoiceController` 与可替换音频设备接口；
- 平台适配：`QAudioSource/QAudioSink/QMediaDevices` 实现；
- UI：主会话、历史窗口、语音 delegate/草稿交互；
- 装配与门槛：`main.cpp`、CMake、Qt Test、Windows 验证脚本。

明确不做：真实 ASR SDK、密钥、降噪、回声消除、语音通话、流式传输、分块上传、MP3/AAC/Opus 编码、WAV 转码、波形编辑、语速控制、持久化转写结果或服务器协议扩展。

## 12. 当前实现结果

Qt-14 在 `feature/qt-voice-message` 按冻结范围完成了以下闭环：

- `AudioDeviceService` 隔离设备依赖，`QtAudioDeviceService` 使用 `QAudioSource`、`QAudioSink` 与内存 `QBuffer` 实现录制和播放；设备原生支持协议格式时直接使用，否则按设备首选格式采集/播放并由 `AudioFormatConverter` 在设备边界转换，控制器和 wire 契约始终只接触 16 kHz/mono/Int16 PCM；
- `VoiceController` 以当前账号代际管理录音草稿、全客户端单路播放和逐消息识别缓存；切换会话丢弃草稿，退出账号停止设备，重复识别合并在途请求，失败可重试，旧账号回调被拒绝；
- `MessageApi/MessageController` 新增 `SPEECH` 精确 oneof 发送，正文必须满足 16 kHz/mono/Int16 的 0.5～60 秒边界，使用 30 秒附件总期限，并按新消息 ID、本人、类型与 SHA-256 摘要等待权威消息；
- `SpeechApi` 只提交可信 Session 与 PCM 正文，严格验证 request ID、业务结果和非空 `recognition_result`；结果仍来自服务端 `MockAsrClient`，不是实际语音识别；
- 主会话与独立历史窗口复用同一消息模型、附件懒加载和语音控制器，支持左键播放、右键“转文字”、时长及加载/失败/结果展示；录音停止后先显示可试听、发送或取消的草稿；
- Qt 协议副本仅把 `SpeechRecognitionRsp.errmsg/recognition_result` 的 optional presence 对齐 canonical `proto/rpc/speech.proto`，没有修改服务器 wire 契约。

自动测试新增 `speech_api_test`、`voice_controller_test` 与 `voice_policy_test`，并扩展消息 API、发送状态机、模型与 UI 覆盖。设备适配修复后正式执行 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-voice-message-device-format -BuildJobs 2`，完成 `--fresh` 配置、完整 Release 构建与 CTest **33/33**，0 失败、总耗时 **10.56 秒**；33 个测试程序、9 份协议生成和客户端 EXE 门禁全部通过。

## 13. Windows 与云端真实验收结果

用户于 2026-09-15 使用两个独立客户端和云端业务栈完成以下真实验证：

1. `windeployqt` 后的正式 Release 客户端能加载 Qt Core、Network、WebSockets、Multimedia、Windows 平台插件、FFmpeg 多媒体插件与编译器运行库；
2. 首次录音发现麦克风不原生支持协议格式，设备格式转换修复后可形成 2.3 秒草稿并试听，验证了“设备格式可以不同、协议格式不能漂移”的边界；
3. `qt0904b` 向 `qt0907d` 发送 3.6 秒和 4.1 秒语音，接收方无需刷新实时出现，双方播放均有声音，会话摘要显示 `[语音]`；
4. 云端 `speech` 服务在 10001 端口就绪后，右键手动转文字显示“语音识别模拟结果”；这是固定 Mock ASR 结果，只证明端到端调用链；
5. 小于 0.5 秒的录音显示“录音不足 0.5 秒”且不产生草稿；清除提示后能立即录制 2.1 秒草稿并取消；
6. 接收方离线期间发送 2.1 秒语音，重新启动、登录和选择会话后通过权威快照恢复并可播放，随后手动刷新没有重复消息；
7. 独立历史窗口查询得到包含语音的 7 条消息，离线恢复语音能播放并手动转文字。

账号内识别缓存、重复和迟到响应、设备热拔插、60 秒上限自动停止、畸形协议以及缺正文懒加载等难以稳定人工制造的路径由 Windows 自动测试覆盖，不伪装成真实云端手工覆盖。阶段明确不包含真实 ASR 准确率验证。

## 14. 建议阅读顺序

1. 先读 `client/qt/proto/speech_recognition.proto`、`include/im/qt/message_service.h`、`speech_service.h`、`audio_device_service.h` 与 `voice_policy.h`：理解语音消息、识别结果、设备接口和固定 PCM 约束；这些类型是后续实现的共同输入。
2. 再读 `audio_format_converter.cpp`、`qt_audio_device_service.cpp`、`speech_api.cpp` 与 `voice_controller.cpp`：依次看设备原生格式怎样转成协议 PCM、识别请求怎样映射，以及账号代际下的录音草稿、单路播放和识别缓存怎样协作。
3. 接着读 `message_api.cpp`、`message_controller.cpp`、`message_item_delegate.cpp`、`session_page.cpp` 与 `message_history_dialog.cpp`：从语音发送的权威回查一路跟到主会话/历史气泡和用户操作；之后读 `main.cpp` 确认这些对象的生命周期装配。
4. 先看成功路径测试 `speech_api_test.cpp`、`voice_controller_test.cpp` 与 `message_api_test.cpp`：把协议成功、草稿/播放/识别和语音发送串成最小闭环，再与本节云端双账号证据对照。
5. 再看失败与边界测试 `voice_policy_test.cpp`、`message_controller_test.cpp`、`message_ui_test.cpp` 与 `message_history_ui_test.cpp`：重点理解设备格式转换、0.5～60 秒边界、迟到/失败恢复、深色主题控件可见性和历史窗口状态。
6. 最后读 `client/qt/CMakeLists.txt`、`scripts/windows/verify_qt_client.ps1`、本文件与 `TASKS.md`：核对 Qt Multimedia 链接、33 个测试程序/9 份协议/EXE 门禁，以及自动证据与人工证据为何分别记录。

## 15. 参考资料

- [课程录音与播放实现](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/soundrecorder.cpp)
- [课程消息编辑区](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/messageeditarea.cpp)
- [课程消息显示区](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/messageshowarea.cpp)
- [课程 Qt 网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559de87edc8abf2206df2144abecde98c8b3/code/client/ChatClient/network/NetClient.cpp)
- [Qt 6.8 `QAudioSource`](https://doc.qt.io/qt-6.8/qaudiosource.html)
- [Qt 6.8 `QAudioSink`](https://doc.qt.io/qt-6.8/qaudiosink.html)
- [Qt 6.8 `QMediaDevices`](https://doc.qt.io/qt-6.8/qmediadevices.html)
- [Qt 6.8 `QAudioFormat`](https://doc.qt.io/qt-6.8/qaudioformat.html)
