# 项目任务看板

> 使用规则：任何时刻只能有一个“当前唯一任务”。下面未勾选的课程阶段都是待办队列，不得同时开工；每完成一项都要补充成功、失败、边界测试和 Linux 结果。

## 协作状态

| 参与者 | 当前职责 | 可修改范围 | 状态 |
|---|---|---|---|
| 用户/Codex | 公网 443 HTTPS/WSS 独立入口 | `deploy/compose.public.yaml`、`deploy/public/`、`deploy/public.env.example`、`deploy/README.md`、`scripts/linux/im_public_https.sh`、`scripts/linux/test_im_public_https.sh`、`TASKS.md` | `feature/public-https-ingress` 实现中；不得在域名、DNS、证书和云防火墙验收前称公网部署完成 |
| 另一个 AI | 暂未分配；不得修改当前任务文件 | 暂不修改 | 待分配 |

## 当前项目位置

老师最终仓库包含网关、用户、好友、文件、语音、消息转发和消息存储 7 个服务。当前项目已完成七服务进程式联调、Qt-0 至 Qt-15 客户端闭环，以及 Docker 完整栈部署和双客户端验收，真实位置是：

> 基础构建与 RPC 能力已验证，`base.proto`、用户、文件、语音、消息转发、消息存储、好友 RPC、WebSocket 通知协议、网关整理和 Qt 生成入口均已完成闭环；UUID/ID（CTest 83/83）、Etcd 注册发现（CTest 86/86）、brpc Channel 管理（CTest 89/89）、统一服务骨架（CTest 93/93）、可替换语音识别模拟服务（CTest 98/98）、文件存储服务（CTest 103/103）、三项独立数据层、用户服务 11 个 RPC（CTest 164/164）、1B + 2B 消息转发（CTest 173/173）、消息存储（CTest 192/192）、好友管理（CTest 216/216）与网关 1A + 2A 已通过 Linux 验收，当前完整基线为 CTest 241/241。Qt-0 至 Qt-15 均已完成 Windows 门槛与各阶段可自然触发的云端真实验收；Qt-15 最终 Windows CTest 34/34，并完成生命周期、恢复、脱敏日志和版本化便携交付。好友服务改进 1A + 2A、网关 2B 与网关优雅关停保留在 `improve.md`。

已经完成：

- [x] CMake、GTest、spdlog、gflags 基础封装和测试入口
- [x] Protobuf 生成、序列化成功、截断失败和空消息边界测试
- [x] 固定 Protobuf 3.12.4 与 brpc 1.16.0，并通过官方 Echo
- [x] 项目 brpc 成功、连接失败、超时与配置边界测试
- [x] `UserRegisterReq`、`UserRegisterRsp`、`UserRegister` 原型
- [x] 进程内线程安全昵称判重和真实 brpc 注册测试
- [x] `aad1ccc` 在 Ubuntu 22.04 干净构建并通过 CTest 30/30（业务代码基线 `cdf7053`）
- [x] `83da6bc` 在 Ubuntu 22.04 干净构建并通过 CTest 38/38（新增 8 项 `base.proto` 测试）
- [x] `feature/base-proto` 快进合并到 `master@bc1afe6` 并推送 Gitee
- [x] `51436e6` 在 Ubuntu 22.04 干净构建并通过 CTest 45/45（新增 7 项用户协议测试）
- [x] `feature/user-proto` 快进合并到 `master@cec1d62` 并推送 Gitee
- [x] `7917b25` 在 Ubuntu 22.04 干净构建并通过 CTest 52/52（新增 7 项文件协议测试）
- [x] `feature/file-proto` 快进合并到 `master@0d7b8a5` 并推送 Gitee
- [x] `8e60edf` 在 Ubuntu 22.04 干净构建并通过 CTest 59/59（新增 7 项语音协议测试）
- [x] `feature/speech-proto` 快进合并到 `master@f99112a` 并推送 Gitee
- [x] `9cdff2e` 在 Ubuntu 22.04 干净构建并通过 CTest 66/66（新增 7 项消息转发协议测试）
- [x] `feature/transmite-proto` 快进合并到 `master`，合并节点为 `9cdff2e`
- [x] `1487057` 在 Ubuntu 22.04 干净构建并通过 CTest 73/73（新增 7 项消息存储协议测试）
- [x] `feature/message-proto` 随验收记录快进合并到 `master`，合并节点为 `888629e`
- [x] `c6c52ac` 在 Ubuntu 22.04 干净构建并通过 CTest 77/77（新增 4 项好友协议测试）
- [x] `feature/friend-proto` 随验收记录 fast-forward 合并到 `master`
- [x] `4b3f884` 在 Ubuntu 22.04 干净构建并通过 CTest 80/80（新增 3 项通知协议测试）
- [x] `feature/notify-proto` 随验收记录 fast-forward 合并到 `master`
- [x] 阶段 1 收尾：网关协议整理（`master@4248456`）与 Qt 公共协议生成入口（`master@678a1ad`）
- [x] `15e6cf4` 在 Ubuntu 22.04 通过 CTest 83/83（UUID/ID 生成模块）
- [x] `feature/uuid-id` 随验收记录 fast-forward 合并到 `master@a7e325f`
- [x] `1c47736` 在 Ubuntu 22.04 通过 CTest 86/86（Etcd 注册发现模块，源码编译 etcd-cpp-apiv3）
- [x] `feature/etcd-discovery` 随验收记录 fast-forward 合并到 `master@a248049`
- [x] `382516f` 在 Ubuntu 22.04 通过 CTest 89/89（brpc Channel 管理模块）
- [x] `feature/channel-manager` 随验收记录 fast-forward 合并到 `master`
- [x] 统一服务骨架、可替换语音识别模拟服务、文件存储服务分别通过 CTest 93/93、98/98、103/103 并合并到 `master`
- [x] ODB/MySQL 用户数据层通过 CTest 107/107 并合并到 `master@42d4139`
- [x] Elasticsearch 客户端与用户索引通过 CTest 111/111，并随验收记录 fast-forward 合并到 `master@8bef145`
- [x] Redis 会话、在线状态与验证码数据层通过 CTest 115/115（Redis 标签 4 项）
- [x] ODB/MySQL 真实注册与 B1 PBKDF2 密码存储通过 CTest 124/124（相关测试 13 项）
- [x] 注册成功后按 A 方案尽力同步 Elasticsearch 用户索引，通过 CTest 126/126（相关测试 15 项）
- [x] B1 原子在线抢占与 A 无 TTL 用户登录通过 CTest 133/133（Redis 标签 5 项）
- [x] 1A + 2A 用户头像查询与修改通过 CTest 148/148（brpc 标签 57 项）
- [x] 1A + 2A 手机号验证码、注册、登录与换绑通过 CTest 164/164（brpc 69 项、Redis 9 项）
- [x] 1B + 2B 消息转发服务通过 CTest 173/173（brpc 75 项、ODB 6 项、RabbitMQ 1 项）
- [x] 1B + 2B 消息存储服务通过 CTest 192/192（brpc 86 项、ODB 9 项、ES 7 项、RabbitMQ 3 项）
- [x] 1B + 2B 好友管理服务通过 CTest 216/216（brpc 104 项、ODB 13 项、ES 9 项）

尚未完成：

- [x] 网关业务服务（1A + 2A，CTest 240/240）
- [x] Qt 客户端逐业务闭环（Qt-0 至 Qt-15）
- [x] 课程 7 个服务完整联调和 Docker 部署

## 当前唯一任务：公网 443 HTTPS/WSS 独立入口

- [x] 核对 Docker 网关仅回环发布、独立 `im_edge` 网络、Qt 客户端已接受 `https`/`wss` 地址
- [x] 在功能分支交付独立 Caddy Compose、最小公网路由与开发验证码/公开注册拦截
- [x] 交付域名与网关绑定前置检查、单命令启动/验收/回退脚本及域名成功/失败/边界测试
- [ ] Linux 服务器运行脚本测试和动态 Caddyfile 校验；真实域名 DNS、443 证书与外部网络验证
- [ ] Windows Qt 客户端以 HTTPS/WSS 完成独立账号登录、双端消息和断线重登验收
- [ ] 核对分支与提交范围，验收后 fast-forward 合并；用户私人文件不纳入提交

此阶段不修改七个业务服务与现有 12 容器，不打开 9000/9001；手机号认证和公开注册继续只通过私有隧道使用，直到真实短信集成及单独安全评估完成。尚需补齐登录限流与监控，不将 TLS 入口等同于生产安全完成。

本地检查：Windows Git Bash 执行 `scripts/linux/test_im_public_https.sh`，域名成功/失败/边界共 16/16 通过，`git diff --check` 通过；本机无 Docker，Compose/Caddyfile 动态校验以及真实域名证书、外网 Qt 验收仍待 Linux 执行。

## 最近完成任务：Docker 七服务完整栈实现（1B + 2A + 3B + 4A）

Qt-15 已完成并合并。Docker-0 已核对老师固定提交的 Compose、七份 Dockerfile、入口脚本和配置，并与当前七服务入口、进程式联调栈、初始化资产和 2 核/2GB 云服务器约束对齐。用户选择 `1B + 2A + 3B + 4A`。

目标：在一个功能分支内交付十二容器完整 Compose，七个业务容器复用一个运行镜像，经过强制备份/版本/路径前置检查后直接挂载现有数据，并且只向宿主机回环地址发布网关端口。

当前推进状态：

- [x] 核对老师 `0238559` 的五个基础组件、七个业务容器、Dockerfile、入口脚本和配置
- [x] 核对当前七服务二进制、端口、Etcd 服务名、gflags 和进程式启动顺序
- [x] 核对 MySQL 脚本、ES/RabbitMQ/文件数据与现有宿主机运行边界
- [x] 输出 `docs/docker-deployment-learning.md`，区分课程事实、当前事实、风险与候选方案
- [x] 用户确认 `1B + 2A + 3B + 4A`：完整栈一次交付、共享业务镜像、直接挂载现有数据、最小端口暴露与本地凭据
- [x] 为 `3B` 增加强制备份确认、绝对路径、宿主机停写和组件版本兼容门槛；RabbitMQ 4.3.4 数据禁止由课程 3.9.13 镜像降级打开
- [x] 从语义冻结后的 `master` 创建 `feature/docker-full-stack`
- [x] 完成 Compose、共享运行镜像、配置生成、前置检查和单一部署验证入口
- [x] 在 Linux 完成 241/241 回归、镜像/Compose 验证与 Qt 端到端人工验收

本地实现结果：Shell 入口通过 `bash -n`，补丁通过 `git diff --check`；最终确定性部署测试在 Windows Git Bash 下为 19/20，唯一未通过项是 NTFS 不支持测试需要的 POSIX `0600` 权限。不放宽生产检查；云端连续执行链通过后进入镜像构建和 `up`，Linux 部署测试为 21/21。

2026-09-16 Linux 阶段验收：冷备份和校验完成，宿主机进程及五个基础服务已停止；部署脚本 14/14、CTest 241/241、镜像构建与前置检查通过。首次 `up` 中 Elasticsearch 使用现有数据目录的 UID/GID 启动，镜像内日志目录不可写，JVM 无法创建 `logs/gc.log`；其余四个基础组件启动成功，七个业务容器尚未启动。已为 ES 配置同 UID/GID 的容器日志临时目录并把 GC 日志导向 stderr，等待云端重新拉取、构建和验证；期间严禁启动宿主机同一数据目录的服务。

第二次 `up` 证明 GC 日志权限已修复，但 Elasticsearch 的镜像内 `config` 目录仍因缺少补充组 GID 0 而无法创建 `elasticsearch.keystore.tmp`；四个其他基础组件继续健康，业务容器仍未启动。按 Elastic 对自定义 UID/GID 的容器要求，为 ES 增加补充组 0，保持现有数据目录 UID/GID 和只读插件挂载不变；等待 Linux 复验。

第三次 `up` 已使五个基础组件全部健康；阶段 2 的 file/speech 容器因共享镜像缺少 `libspdlog.so.1` SONAME 别名而以 127 重启，其他业务容器尚未启动。构建脚本此前只复制动态库真实文件，且容器自检的 `ldd | grep -q` 受 `pipefail`/提前结束影响可能漏报。已修改为复制实际文件及别名、检查完整 `ldd` 输出，并增加动态库别名/重复复制/冲突回归测试；待 Linux 部署测试 15/15、镜像重建与启动复验，不宣称完整栈验收通过。

第四次 `up` 的镜像自检和全部 12 个容器健康检查通过，`verify_stack()` 已越过六个 Etcd RPC 注册检查，但 `docker compose port` 在该环境输出 `invalid IP:0`，导致网关端口门槛失败。只读 `docker inspect` 显示 9000/9001 的 `HostConfig.PortBindings` 均为 `127.0.0.1`；已改为检查恰好两个端口、各自唯一绑定回环地址及预期端口，并保留本机 TCP 连通检查。等待 Linux 19/19 部署测试和新验证脚本复验，不能仅据容器健康宣称验收完成。

第五次 `verify` 的部署测试 19/19、十二容器健康和六项 Etcd 注册均通过，但宿主机 TCP 连接 127.0.0.1:9000 被拒绝。现有 `gateway` 仅接入 `internal: true` 网络；在 Docker 29 环境，这与端口请求保留在 `HostConfig.PortBindings`、但未真正发布的现象一致。已为网关单独增加普通桥接 `im_edge` 网络，其他 11 个容器仍只接入内部网络，并将实际发布状态 `NetworkSettings.Ports` 加入验证。等待 Linux 重建镜像、重建网关和完整复验；不得将当前状态称为部署完成。

第六次 `verify` 已通过部署测试 19/19、十二容器健康、六项 Etcd 注册和仅回环网关端口；旧消息在 Qt 双客户端仍可见。但 Qt 发出的新消息未持久化，刷新后消失。消息存储日志显示写入 Elasticsearch 时因 IK 字典初始化失败返回 500（`_StopWords` 为 null）；消费者当前失败后仍 ACK，故测试时的三条新消息不能靠刷新恢复。宿主机 `/etc/elasticsearch/analysis-ik` 有词典文件，而容器的 `config/analysis-ik` 和插件内 `config` 均不存在。已增加只读词典挂载、前置词典标记检查与 IK `_analyze` 健康检查；仍待 Linux 部署测试及重启后的 Qt 新消息端到端复验，不得宣称完整栈交付完成。

最终验收：云端按 `git pull --ff-only` → `bash -n` → `test_im_compose.sh` → `build` → `sudo ... up` 连续执行，最终输出 12/12 容器健康、6/6 RPC 注册和网关仅回环可达；由连续 `&&` 执行链可确认前置 Linux 部署测试、构建均成功。Qt 两个客户端重新登录后，`qt0904b` 发出的新 `hello` 在 `qt0912a` 端出现，用户确认双端收发与刷新复验无问题。网关重建后曾留下 `qt0904b` 的无 TTL 在线标记；在确认没有该账号的活动客户端后，仅删除其单个 Redis 在线键，登录恢复。此限制属于现有在线状态/会话生命周期的后续改进，不采用清空 Redis 的方式掩盖；失败期间已 ACK 且未持久化的测试消息也不能自动恢复。

审计结论：

- 老师 Compose 是课程结构参考，不能直接复制：硬编码 IP、示例凭据、全端口发布和仅等待端口都不符合当前项目边界
- 当前用户服务端口为 `8000`，不是课程配置的 `10003`；RabbitMQ 参数、数据库名和服务二进制名称也已经不同
- 现有 `scripts/linux/im_stack.sh` 已提供经 Qt-15 云端验收的七服务参数与顺序，应成为 Compose 映射依据
- 2 核/1.9 GiB 服务器不适合十二容器无序冷启动，也不适合在首次容器化时直接复用全部现有数据目录
- 已选择 `1B + 2A + 3B + 4A`：一次交付完整栈、七服务共用一个运行镜像、兼容性与备份门槛后复用现有数据、只发布回环网关端口并从本地环境注入敏感值
- `1B` 只合并交付范围，不取消内部受限启动顺序；`3B` 不能绕过版本检查直接打开现有数据

## 最近完成任务：Qt-15 稳定性与 Windows 交付实现

Qt-14 已完成并合并。Qt-15 已按 `1A + 2A + 3A + 4A` 完成生产实现、Windows 自动门槛、便携打包与云端真实验收；用户接受无法在另一台干净 Windows 启动的剩余风险，功能分支已安全快进合并到 `master`。

目标：完成显式注销、账号级网络取消与状态清理、Ready 断线回登录、在线全量同步恢复、非敏感设置、脱敏有界日志和可重复验证的 Windows 便携交付。

当前推进状态：

- [x] 核对老师客户端的关闭事件、本地 Session/未读持久化、日志与基础安装目标
- [x] 核对当前控制器代次、WebSocket 断线、HTTP 超时、UI 草稿/子窗口和配置边界
- [x] 核对服务端 WebSocket 关闭即移除 Session 的语义，明确不做透明重连
- [x] 输出 `docs/qt-stability-delivery-learning.md`，修正代码预算并提出四组候选语义
- [x] 用户确认 `1A + 2A + 3A + 4A`：条件确认注销/退出、全量同步、最小非敏感设置、目录/ZIP/哈希/自检交付
- [x] 从确认后的 `master@d247085` 创建 `feature/qt-stability-delivery`
- [x] 完成单阶段生产实现与自动测试
- [x] 完成 Windows 全新构建、全部 Qt CTest、便携包和云端双客户端真实验收
- [x] 提交验收记录并核对祖先关系后 fast-forward 合并

审计结论：

- 当前各业务控制器和实时连接已经具备旧回调代次隔离，但注销/关闭还缺统一编排，HTTP 也缺账号级物理取消
- `SessionPage` 的文字/语音草稿、待执行附件动作和账号相关非模态窗口需要在注销、认证失效与退出时统一清除
- 网关在 Ready 连接断开时会删除 Session，因此客户端必须回登录；透明重连需要新的服务端协议，不属于 Qt-15
- 全量恢复只在连接仍 Ready 时刷新资料、好友/申请、会话和当前消息，并保留未发送文字草稿；不能用它掩盖 Session 已失效
- 本地只应保存窗口几何和顶层页签等非敏感偏好；日志必须有界脱敏，不得包含凭证、正文和完整路径
- 推荐生成版本化便携目录、zip、SHA-256 清单和 `--self-check`；原路线图 `350～500` 行不足，审计后预计生产实现 `850～1,200` 行、测试 `750～1,050` 行、脚本/文档 `180～300` 行

已确认语义：

- `1A`：只有存在未发送文字/语音草稿、正在录音或发送中的操作时才确认注销/退出；否则立即执行统一清理
- `2A`：增加保留未发送文字草稿的“重新同步全部”，串联资料、好友/申请、会话和当前消息
- `3A`：仅通过 `QSettings` 持久化窗口几何和顶层页签；端点仍只来自默认值或命令行
- `4A`：生成版本化目录、ZIP、SHA-256 清单和 `--self-check`，并验证解压启动
- 固定排除：透明重连、Session 续期、通知 ACK、离线数据库、TLS、自动更新、代码签名和正式安装器

### 2026-09-15 - Codex - Qt-15 生产实现与 Windows 自动门槛

- 分支：`feature/qt-stability-delivery`；实现条件确认注销/退出、统一账号清理、HTTP 批量取消、主动 WebSocket 断开、在线全量同步、最小 `QSettings`、固定事件有界日志与 0.15 `--self-check`
- 会话页账号清理覆盖文字/语音草稿、附件待执行动作、历史/预览等子窗口；已有各控制器代次继续拒绝旧账号迟到响应
- 新增日志测试并扩展 HTTP、实时连接、主窗口和会话 UI 测试；测试程序由 33 增至 34
- Windows 全新 Release 构建与 CTest 34/34、0 失败、12.86 秒；消除编译警告并完成同步按钮反馈后，最终增量复验 34/34、0 失败、10.50 秒
- `package_qt_client.ps1` 已真实生成版本化目录、ZIP 和 SHA-256 清单，校验 Qt/Multimedia/FFmpeg/平台插件与 MSVC 运行库，目录内及 ZIP 解压后 `--self-check` 均通过
- 自动打包目录：`D:\im-qt-package\qt15-candidate`；目录、ZIP、SHA-256、目录内与解压后 `--self-check` 均通过，运行中的 Qt DLL 全部来自该便携目录
- 云端双客户端登录与权威快照正常，`QT15-ONLINE-ACCEPT` 在接收端无需刷新实时出现；全量同步保留文字草稿，文字及语音草稿均触发条件确认，确认退出后草稿清除且重新登录无跨账号残留
- Ready 隧道断开后客户端立即清理 Session 并回登录，重连后历史快照恢复；暂停好友服务后全量同步保留旧数据并显示可恢复错误，因 Etcd 租约过期执行好友服务重启后再次同步成功
- 窗口几何与顶层页签关闭后恢复；注册表仅含 `geometry`、`topLevelTab`，有界日志 1,283 字节且敏感样本命中 0、格式异常 0
- 本机未启用 Windows 沙盒，未在另一台无 Qt 开发环境的干净 Windows 上启动；用户接受 ZIP 解压自检、便携目录真实 GUI 启动和包内 DLL 实际加载作为替代证据，并接受该项剩余风险

## 最近完成任务：Qt-14 语音消息与模拟识别

目标：在 Qt-13 权威富媒体消息与附件懒加载基础上，引入 Qt Multimedia，完成固定 PCM 录音、语音发送/播放和手动模拟识别，并覆盖设备、生命周期、恢复与边界测试。

当前状态：老师固定提交、当前服务端语音/消息链路和 Qt 扩展点审计已提交至 `master@b86b15a`；用户于 2026-09-15 确认 `1A + 2A + 3A`，语义冻结提交为 `master@5d5c44b`。`feature/qt-voice-message@08e36e5` 已完成生产实现、音频设备格式适配、正式 Windows CTest 33/33 与云端双账号真实验收，并 fast-forward 合并到 `master`。

明确边界：不接真实 ASR SDK 或密钥，不实现降噪、回声消除、语音通话、流式/分块传输、编码压缩、WAV 转码、波形编辑、持久化转写结果或服务器协议扩展。

当前推进状态：

- [x] 核对老师固定提交中的 PCM 录音、语音发送、播放、懒加载和转文字调用链
- [x] 核对当前语音协议、模拟 ASR、网关路由、消息持久化和 Qt-13 扩展点
- [x] 核对本机 Qt 6.8.3 MSVC Kit 的 Multimedia 安装状态
- [x] 输出 `docs/qt-voice-message-learning.md` 并区分课程事实、项目事实、风险和候选语义
- [x] 用户确认 `1A + 2A + 3A`：点击录音形成可试听草稿、手动转文字、固定 PCM 0.5～60 秒
- [x] 安装并验证同 Kit 的 Qt Multimedia，冻结代码预算与测试范围
- [x] 从语义冻结基线创建 `feature/qt-voice-message`
- [x] 完成单阶段生产实现与自动测试
- [x] 完成 Windows 全新构建、全部 Qt CTest 与云端双账号真实验收
- [x] 提交验收记录并核对祖先关系后 fast-forward 合并

审计结论：

- 课程客户端使用 16 kHz、单声道、Int16 的裸 PCM，按住录音、松开发送，左键播放、右键转文字；协议没有格式、时长或转写结果字段
- 当前服务端已经支持 `SPEECH` 内联发送、文件持久化/查询补正文和受保护的 `/service/speech/recognition`；生产语音服务注入模拟 ASR，任意非空正文只返回固定识别文本
- Qt-13 已保留语音域对象、通知和按 `file_id` 懒加载能力，但主动隐藏语音消息，尚无发送、录音、播放、识别 API/控制器/UI
- 语音发送与识别都会内联完整 PCM，网关总正文上限为 16 MiB；建议固定 0.5～60 秒，60 秒为 1.92 MB（约 1.83 MiB），并沿用附件 30 秒总超时
- 当前 `D:\Qt\6.8.3\msvc2022_64` 已通过同一 Maintenance Tool 安装 Qt Multimedia；CMake 配置、`Qt6Multimedia.dll` 加载和语音相关测试均已验证，不混用其他 Qt 版本或 MinGW DLL
- 推荐 `1A + 2A + 3A`：点击录音并形成可试听/发送/取消草稿，手动转文字并按消息缓存/重试，固定 PCM 0.5～60 秒；预计生产代码 `850～1,150` 行、测试 `700～1,000` 行

已确认语义：

- `1A`：点击开始录音，再次点击停止并形成草稿；草稿可试听、发送或取消，停止录音不自动发送
- `2A`：只在用户手动触发时转文字；结果显示在语音气泡下方并按当前账号内存缓存，失败不影响播放且允许重试
- `3A`：固定裸 PCM 16 kHz、单声道、Int16，最短 0.5 秒、最长 60 秒；达到上限自动停止成草稿，发送与识别均使用 30 秒总超时

### 2026-09-15 - Codex - Qt-14 生产实现与增量自动验证

- 分支：`feature/qt-voice-message`；新增可注入音频设备、Qt Multimedia 适配器、固定 PCM 策略、语音控制器与模拟识别 API
- 主会话和历史窗口已支持语音气泡、按消息 ID 单路播放、缺正文懒加载、右键手动转文字，以及录音草稿的试听、发送、取消和设备失败恢复
- 语音发送继续复用 `new_message` 和发送端权威最近消息回查；Qt `speech_recognition.proto` 仅对齐 canonical optional presence，未修改字段号、wire 类型或服务器代码
- 新增 `speech_api_test`、`voice_controller_test`、`voice_policy_test`，并扩展消息 API、控制器、模型和 UI 测试；增量 Release 构建后 CTest 33/33、0 失败、8.12 秒
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-voice-message-final -BuildJobs 2`；`--fresh` 配置、完整 Release 构建、CTest 33/33、0 失败、9.77 秒，33 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- 运行时部署检查和云端双账号真实验收尚未执行，当前结果不得视为阶段关闭

### 2026-09-15 - 用户/Codex - Qt-14 Windows 与云端双账号真实验收

- 设备适配修复后的正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-voice-message-device-format -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建、CTest 33/33、0 失败、总测试 10.56 秒，33 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- `windeployqt` 后已核对 Qt Core、Network、WebSockets、Multimedia、Windows 平台插件、FFmpeg 多媒体插件与编译器运行库；双客户端均从该正式 Release 目录启动
- 初次真实录音暴露“麦克风不原生支持 16 kHz 单声道 Int16 PCM”；客户端随后改为用设备首选格式采集/播放并在边界转换为协议固定 PCM，未修改 wire 协议、服务端或引入 WAV/压缩编码
- `qt0904b` 与 `qt0907d` 完成在线真实语音收发：录音停止后可试听、发送或取消草稿，接收方无需刷新实时出现语音，发送方与接收方均确认可以播放
- 云端语音服务以本地忽略配置启用并在 10001 端口就绪；手动“转文字”返回固定的“语音识别模拟结果”，这里只证明鉴权、网关、Etcd、RPC 与 UI 状态链，不代表真实 ASR 准确率
- 小于 0.5 秒的真实录音被拒绝并显示“录音不足 0.5 秒”；清除提示后可立即重新录制 2.1 秒草稿并取消，验证失败恢复与草稿生命周期
- 接收方离线期间发送 2.1 秒语音，重新启动并登录后通过权威最近消息恢复且可播放；手动刷新后消息不重复
- 独立历史窗口按时间查询得到包含语音的 7 条消息，离线恢复语音可在历史窗口播放并手动转文字；账号内识别缓存、重复/迟到响应与缺正文懒加载等难以稳定人工制造的后备路径由 Windows 自动测试覆盖
- 阶段边界保持不变：没有接入真实 ASR、降噪、回声消除、通话、流式/分块传输、压缩编码、WAV、波形编辑或持久化转写结果

## 最近完成任务：Qt-13 图片与文件（1A + 2A + 3A）

目标：在 Qt-11 权威消息链和 Qt-12 独立历史窗口上完成图片/文件发送、可靠回查、富媒体展示、按 ID 懒加载、图片预览和文件原子保存，并通过 Windows 自动门槛与云端真实验收。

当前状态：用户于 2026-09-14 确认 `1A + 2A + 3A`；功能、Windows CTest 30/30、云端双账号真实验收与文档均已完成，`feature/qt-image-file-message` 已 fast-forward 合并并推送到 `master@56a6111`。

明确边界：实现图片预览、文件发送/接收、保存与缺失正文懒加载；不实现录音、语音识别、批量文件接口、服务端分块上传、断点续传或云盘能力，不修改服务器业务代码。

当前推进状态：

- [x] 核对老师固定提交中的图片与文件消息调用链
- [x] 核对当前文件服务、消息协议、网关路由和 Qt 消息模型边界
- [x] 输出 `docs/qt-image-file-message-learning.md` 并区分课程事实、项目事实、风险和候选语义
- [x] 用户确认 `1A + 2A + 3A` 并创建 `feature/qt-image-file-message`
- [x] 实现附件域模型、图片/文件 API、权威回查与单文件懒加载状态机
- [x] 实现图片安全解码/预览、文件卡片与 `QSaveFile` 原子保存
- [x] 覆盖 API、控制器、通知、模型、主会话、历史窗口及协议 presence 测试
- [x] 完成 Windows 全新配置、完整构建与全部 Qt CTest 30/30
- [x] 推送功能分支并完成云端双账号真实验收
- [x] 提交验收记录并核对祖先关系后 fast-forward 合并到 `master@56a6111`

审计结论：

- 课程客户端将图片/文件整块读入 `QByteArray` 并通过 `new_message` 内联发送；当前转发服务同样拒绝发送阶段携带 `file_id`，文件 ID 只能由 RabbitMQ 持久化链上传文件服务后产生
- 公开发送响应不含权威 `MessageInfo`，发送者也不接收自身 WebSocket 通知；Qt-13 必须复用 Qt-11 的有限回查，而不能在 HTTP 成功后本地伪造图片/文件气泡
- 当前最近/历史查询会批量补齐附件正文；`get_single_file` 只作为缺正文时的懒加载后备，并需具备账号代际、同 ID 去重、失败重试与严格回显校验
- 网关请求体硬上限为 16 MiB，整块附件还会叠加 Protobuf 和多份内存缓冲；建议图片 8 MiB/16 MP、文件 12 MiB、附件 30 秒总超时，明确不把本阶段包装成大文件传输
- Qt 消息模型目前会丢弃 `file_id`、文件名、大小和正文，主列表还只过滤文字；预计生产代码 `1,050～1,450` 行、测试 `800～1,150` 行，原路线图 `500～600` 行不足以覆盖安全解码、权威回查、原子保存和竞态测试
- Qt 协议副本仍保留文件字段 optional presence 与批量响应 map/repeated 的已知漂移；Qt-13 只需对齐 `base.proto` 的相关 presence 并验证生成，批量接口继续留待真正使用时处理，不修改服务器 wire 契约

已确认语义：

- `1A`：文字、图片、文件共用单会话串行发送；HTTP 成功后按新消息 ID 基线、本人、类型、SHA-256 与文件元数据识别权威结果，不制造临时最终气泡
- `2A`：图片等比缩略图，点击打开非模态预览并可另存；文件卡片显示名称/大小，选择路径后按需下载并使用 `QSaveFile` 原子保存；缺正文具备加载、失败、重试和同 ID 当前账号内存去重
- `3A`：图片最多 8 MiB 且不超过 16 MP；文件最多 12 MiB 并允许零字节；附件请求总超时 30 秒，其他 API 保持 5 秒

### 2026-09-14 - Codex - Qt-13 图片与文件实现及 Windows 自动门槛

- 分支：`feature/qt-image-file-message`；实现附件域模型、图片/文件内联发送、发送端权威回查、单文件后备下载和账号级去重缓存
- 图片在读取和解码前检查 8 MiB/16 MP，文件限制 12 MiB 且使用显式 presence 支持零字节；附件请求总超时 30 秒，既有 API 仍为 5 秒
- 主会话与历史窗口统一显示绿色图片/文件气泡和黑色正文；图片支持等比缩略图、非模态预览和原图另存，文件由用户选择路径后使用 `QSaveFile` 原子保存
- 新增 `file_api`、`attachment_controller`、`attachment_utils` 3 个测试程序，并扩展消息 API、控制器、通知、模型和 UI 测试，覆盖成功、失败、边界、竞态、零字节及深色调色板可读性
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-image-file-message-final -BuildJobs 2`；全新配置、完整 Release 构建、CTest 30/30、0 失败、总测试 10.49 秒，30 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- 服务器 C++ 与 canonical 协议未修改，不重复运行 Ubuntu 全量测试；Linux 稳定基线仍为 CTest 241/241
- 受保护的 `improve.md` 和 `myrealize.md` 未读取、未修改、未暂存；自动门槛与云端双账号真实验收已经完成，仅剩验收记录提交和 fast-forward 合并

### 2026-09-14 - 用户/Codex - Qt-13 云端真实验收

- Ubuntu 运行 `scripts/linux/status_im_stack.sh`，MySQL、Redis、Etcd、Elasticsearch、RabbitMQ 均为 `active`，file/user/message/friend/transmit/gateway 六个业务进程均为 `ready`；Windows 通过 SSH 本地转发连接网关，HTTP 根路径返回预期 `404`，证明 9000 隧道可达
- 双账号 `qt0904b` 与 `qt0907d` 完成图片实时发送：发送端等待权威回查后显示右侧缩略图与“消息已同步”，接收端无需刷新收到实时图片和 `[图片]` 会话摘要；主会话与历史窗口均可打开非模态原图预览
- 首次“另存原图”发现无扩展名时 Windows 无法识别文件；随后以 `QImageReader` 实际格式推导后缀，提交 `30cf9bf`，重建及 CTest 30/30 通过，重新部署后保存为可识别图片并验证恢复发送
- 普通 `.docx` 文件实时到达，名称、`21.2 KiB` 大小和会话摘要正确，另存后可打开且内容完整；零字节 `.bin` 文件显示 `0 B`，另存后 PowerShell 验证长度仍为 0；取消保存未产生报错、卡死或残留文件
- 伪造内容的 `.png` 在发送前被拒绝并显示“所选文件不是 Qt 可解码图片”，未产生新消息；随后无需重启即可发送合法图片，验证错误恢复路径
- 小时级历史查询返回 5 条图片/文件消息，顺序、发送方向、名称、大小和缩略图正确；从历史窗口点击图片可再次预览，主会话状态保持不变
- 当前云端最近/历史接口会直接补齐附件正文，因此 `file_id` 缺正文懒加载、重复点击去重、下载失败重试、超限和保存失败由 Windows 自动测试覆盖；不将这些项目记录为云端人工覆盖
- 修复后增量复验 CTest 30/30、0 失败、总测试 7.26 秒；`windeployqt` 的便携目录默认未复制测试专用 `qoffscreen.dll`，补入 Qt 官方 offscreen 平台插件后测试通过，该问题属于部署测试环境而非生产逻辑
- 功能提交 `eca3920` 与保存扩展名修复 `30cf9bf` 已推送 `origin/feature/qt-image-file-message`；服务器与 canonical 协议未改，继续继承 Linux CTest 241/241 基线

## 最近完成任务：Qt-12 历史与搜索（1A + 2A 小时级细化 + 3A）

目标：在 Qt-11 稳定实时消息链旁完成独立的时间历史和关键词搜索窗口，保持主会话消息、未读、草稿和通知状态不受历史查询污染，并完成 Windows 自动门槛与云端真实验收。

当前状态：Qt-12 已在 `feature/qt-message-history-search` 完成 `1A + 2A（小时级细化）+ 3A` 生产实现；Windows Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建与 CTest 27/27 已通过，云端真实关键词、自然小时历史、空结果与恢复路径验收完成。

明确边界：本阶段只实现历史时间范围、关键词搜索和独立结果模型；不实现图片、文件、语音正文预览，不新增服务端分页协议或离线数据库。

当前推进状态：

- [x] 核对老师固定提交中的历史消息、关键词搜索和时间筛选调用链
- [x] 核对当前消息存储 RPC、网关路由、公共 Qt 协议和 Qt-11 消息状态边界
- [x] 输出 `docs/qt-message-history-search-learning.md`，区分课程事实、项目事实、风险与候选语义
- [x] 用户确认 `1A + 2A（小时级细化）+ 3A`，冻结约 `750～1,050` 行生产代码与 `550～850` 行测试代码
- [x] 创建 `feature/qt-message-history-search` 并实现独立查询闭环
- [x] 完成 Windows 全新配置、完整构建与全部 Qt CTest 27/27
- [x] 完成云端真实时间历史、关键词与空结果验收；云端无非文字样本，占位显示由自动测试覆盖

审计结论：

- 课程实现使用模态历史窗口，关键词与时间查询共用结果容器和完成信号，没有独立失败/空状态或迟到响应保护；本项目不会直接照搬这些状态缺口
- 当前时间查询是秒级闭区间、按时间与消息 ID 升序且无上限；关键词查询只命中文字，保留 Elasticsearch 相关性顺序，当前查询未声明 `size`、`sort` 或总数
- Qt-12 将复用严格 `MessageInfo` 映射和气泡展示语义，但以独立控制器与结果模型隔离 Qt-11 的实时消息、通知、未读、草稿和发送同步状态
- 当前网关会注入可信用户 ID，但消息存储服务仍未执行会话成员授权；该既有服务端边界不伪装成 Qt 客户端已修复
- 实际约新增 `720` 行手写生产代码与 `470` 行测试代码；新增控制器/UI 两个测试程序并扩展 API、模型和既有 UI 测试，Windows 测试程序由 25 个增至 27 个；公共协议与服务器保持不变
- 已确认的小时级时间语义：开始小时取 `HH:00:00`，结束小时取 `HH:59:59`，同一小时合法，开始小时晚于结束小时才拒绝；底层仍复用现有秒级闭区间协议

### 2026-09-14 - Codex - Qt-12 历史与搜索实现及 Windows 自动门槛

- 分支：`feature/qt-message-history-search`；实现独立 `MessageHistoryController`、非模态 `MessageHistoryDialog`，并从当前会话页打开且隔离实时消息状态
- 时间查询按自然小时输入，开始端归一化为 `HH:00:00`、结束端归一化为 `HH:59:59`；关键词去除首尾空白后提交，API 严格校验请求 ID、会话 ID、重复消息 ID 和消息类型并保留服务端顺序
- 历史查询显示文字正文及图片/文件/语音占位；窗口具备加载、空结果、失败、重试和大结果集状态，新查询、关闭、会话变化与账号切换均能拒绝迟到回调
- Windows 最终构建目录：`D:\im-qt-build\qt-message-history-search-final2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建通过，复验 CTest 27/27、0 失败、总测试 12.51 秒
- 实际约新增 `720` 行生产代码与 `470` 行测试代码；9 份协议生成、客户端 EXE 和 27 个测试程序均已生成；服务器与公共协议未改，Linux 稳定基线仍为 CTest 241/241
- 实现提交 `27734e9` 已在云端验收前推送功能分支；验收记录提交后按 fast-forward-only 关系合并 `master`

### 2026-09-14 - 用户/Codex - Qt-12 云端真实验收

- 云端 MySQL、Redis、Etcd、Elasticsearch 与 RabbitMQ 均为 `active`，文件、用户、消息存储、好友、消息转发与网关六个业务服务均为 `ready`；Windows 本地 9000/9001 隧道分别连通 HTTP 与 WebSocket
- 真实登录后个人资料与实时连接 Ready；首次会话快照出现一次暂时不可用，点击“刷新会话”后权威会话和最近消息恢复，验证了可恢复失败路径
- 关键词搜索真实命中“测试”和“hello”；自然小时范围真实返回两条有序消息；不存在的数字关键词明确显示“没有找到消息”
- 云端现有会话没有图片、文件或语音消息，未伪造非文字真实截图；其 `[图片]`、`[文件]`、`[语音]` 占位和严格映射由 Windows 自动测试覆盖
- 本轮只补充验收文档，没有修改 C++、CMake、QSS 或验证脚本，因此不重复运行已通过的 Windows CTest 27/27；服务器与协议未改，Linux 基线仍为 241/241
- 阶段结论：Qt-12 自动门槛和适用的真实云端路径全部关闭，下一唯一任务切换为 Qt-13 图片与文件只读审计

## 最近完成任务：Qt-11 文字消息实时闭环（1A + 2A + 3A）

目标：在 Qt-10 稳定会话目录上实现文字消息发送、最近消息展示、实时通知、未读数与会话置顶，并以服务器 `MessageInfo` 作为正式气泡的唯一权威来源。

当前状态：Qt-11 已按 `1A + 2A + 3A` 完成生产实现、5 个新增测试程序、Windows CTest 25/25、双账号云端真实收发和界面对比度验收。

明确边界：进入 Qt-11 前不修改消息 UI、消息控制器或公共协议；图片、文件、语音、历史搜索和可靠消息增强继续留在后续阶段。

当前推进状态：

- [x] 只读核对老师固定提交中的文字发送、消息展示、最近消息和新消息通知链路
- [x] 核对当前网关、转发服务、存储服务、RabbitMQ 与 Qt-10 会话状态边界
- [x] 输出 `docs/qt-text-message-learning.md`，区分课程事实、项目事实、推断风险和候选语义
- [x] 识别公开发送响应不含权威消息、发送者不收自身通知及 RabbitMQ 异步落库造成的发送端可见性间隙
- [x] 将原 `500～650` 行低估修正为 `1,400～1,900` 行手写生产代码，保持 Qt-11 为一个完整阶段
- [x] 用户确认发送显示、未读清除和发送并发三项语义：`1A + 2A + 3A`
- [x] 实现最近消息 API、严格消息映射、通知路由、消息状态机、未读/置顶与聊天界面
- [x] 新增 5 个 Qt 测试程序并通过 Windows 完整验证门槛
- [x] 提交并推送 `feature/qt-text-message@5755c9b`
- [x] 新增 Linux 一键联调栈脚本，统一启停、状态检查和集中日志，避免每个业务服务占用独立终端
- [x] 完成云端双账号真实文字收发、在线通知、权威快照同步和界面对比度验收并 fast-forward 合并

### 2026-09-12 - Codex - Qt-11 文字消息实现与 Windows 自动门槛

- 分支：`feature/qt-text-message`；公共 Protobuf 与服务端代码不变，Ubuntu 服务器基线继续沿用 CTest 241/241
- 分层：新增 `MessageService/MessageApi`、严格 `MessageInfo` 映射、`MessageController`、消息通知路由、消息模型与气泡 delegate；会话控制器统一维护摘要、稳定活动顺序和未读数
- 1A：发送 HTTP 成功只进入“已提交，正在同步”，以新消息 ID、本人 ID 和正文从最近消息快照中识别权威结果；有限退避耗尽后进入“等待同步”并保留人工刷新
- 2A：非当前会话通知按消息 ID 只计一次未读；切换会话后只有最近消息请求成功并交付消息模型才清零，失败时保留提醒
- 3A：同一会话提交/同步期间禁用重复发送；业务或网络失败不发出草稿接受事件，界面保留原文
- 竞态：账号代际和请求版本隔离迟到响应；快照以请求时事件版本为基线合并更新通知；未知会话先缓存消息并请求会话快照，出现后补摘要与未读
- 界面：右侧演进为聊天工作区，支持左右气泡、Enter 发送、Shift+Enter 换行、按会话草稿、条件滚动和独立成员对话框；图片/文件/语音只更新摘要占位，不进入 Qt-11 文字气泡
- 测试：新增 `message_api/controller/notification_router/model/ui` 5 个测试程序，覆盖成功、失败、畸形、重复、快照/通知乱序、存储延迟、轮询超时、跨账号迟到、未知会话和 Enter 发送
- Windows 门槛：Qt 6.8.3 + MSVC 19.44 干净配置、完整 Release 构建、CTest 25/25、9 份协议生成与客户端 EXE 检查通过
- 提交与部署：实现提交 `5755c9b` 已推送且与 `origin/feature/qt-text-message` 一致；`windeployqt` 已部署 `Qt6WebSockets.dll` 与 `qwindows.dll`，并补齐自动测试需要的 `qoffscreen.dll`
- 保留文件：用户现有 `improve.md` 和 `myrealize.md` 未读取、未修改、未暂存

### 2026-09-13 - 用户/Codex - Qt-11 Windows 与云端双账号闭环

- 最终人工验收代码节点：`feature/qt-text-message@e7bfdd5`；主体实现为 `5755c9b`，Linux 一键联调栈为 `46f23ba`，后台进程切换等待修复为 `e655cce`，气泡对比度修复为 `e7bfdd5`
- Windows 最终命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-text-message-bubble-contrast -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建，CTest 25/25、0 失败、总测试 9.68 秒；25 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- 双账号真实路径：发送账号提交单聊文字后由最近消息快照形成权威右侧气泡，在线对端无需手动刷新即实时显示相同正文的左侧气泡；发送端继续提交短消息后仍能完成同步并按时间稳定排列
- 环境恢复路径：联调曾暴露消息表缺失和文件存储路径不一致，修正本地部署数据后客户端通过刷新恢复权威会话与消息；这些属于部署数据问题，未修改公共协议或服务端业务语义
- 人工验收发现并关闭气泡正文继承 Windows 深色系统文字色的问题：本人气泡改为绿色、对端气泡改为浅绿色，正文由独立绘制上下文固定为黑色；新增深色调色板回归测试
- 失败响应、畸形消息、重复通知、快照/通知乱序、存储延迟、轮询超时、跨账号迟到与未知会话由 5 个消息测试程序覆盖；本记录没有把这些自动化路径写成额外人工截图验收
- 服务端、公共 Protobuf 与 Linux 业务代码未修改，不重复运行 Ubuntu 全量测试；服务器正式稳定基线仍为 CTest 241/241
- 验收记录不保存密码、Session、用户 ID、手机号或消息正文；用户已有 `improve.md` 修改与受保护 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：Qt-11 自动门槛与双端真实文字消息链路全部关闭，下一唯一任务切换为 Qt-12 历史与搜索只读审计

## 最近完成任务：Qt-10 会话与群聊（1A + 2A + 3A）

目标：在 Qt-9 基础上一次完成会话列表、单聊/群聊详情、成员查询、可命名群聊创建与新会话通知；不拆分子阶段，不提前实现消息收发。

当前状态：Qt-10 已在 `feature/qt-session-group` 完成 `1A + 2A + 3A`、Windows CTest 20/20 与云端三账号真实验收。

明确边界：本阶段不加载或发送消息，不提前实现 Qt-11，也不修改已闭环的好友协议与通知语义。

当前推进状态：

- [x] 只读核对老师固定提交中的会话模型、会话列表、群聊创建、成员详情和新会话通知链路
- [x] 核对当前 `friend.proto`、`base.proto`、`notify.proto`、三条网关路由与好友服务既有 `1B + 2B` 边界
- [x] 明确课程客户端依赖 WebSocket 创建结果、快照覆盖通知、重复追加和只加载一次等不可照搬行为
- [x] 输出 `docs/qt-session-group-learning.md`，形成会话 ID 幂等合并、请求代际、成员缓存与测试设计
- [x] 保持 Qt-10 为一个完整阶段，并把原 `500～600` 行低估修正为 `1,300～1,700` 行生产代码
- [x] 用户确认 `1A` 右侧会话/好友导航与会话双栏、`2A` 可命名全局建群、`3A` HTTP/通知/快照幂等合并
- [x] 创建统一 `feature/qt-session-group` 分支并实现 Qt-10
- [x] 完成 Windows 全新构建与 CTest 20/20
- [x] 完成云端三账号单聊、群聊、成员、通知与离线快照恢复验收

### 2026-09-12 - 用户/Codex - Qt-10 Windows 与云端三账号闭环

- 功能分支与最终人工验收代码节点：Qt-10 主分支 `feature/qt-session-group@8666b24`，补充标签修复 `feature/qt-group-label-contrast@e1af5ff`；主体实现为 `52e62dd`，实时首屏状态修复为 `17a07ec`
- Windows 最终命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-group-label-contrast -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建，CTest 20/20、0 失败、总测试 7.87 秒；20 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- 运行库通过 `windeployqt` 部署，并确认 `Qt6WebSockets.dll`、`qwindows.dll` 与 `qoffscreen.dll` 齐全；Windows 本地 9000/9001 隧道连接云端网关 HTTP/WebSocket
- 单聊路径：好友关系建立后双方获得同一单聊；空快照后的在线新会话通知能够立即修正列表状态、自动选择首会话并加载成员，无需人工刷新
- 群聊路径：创建者选择两位好友创建命名群聊后，本机由 HTTP 结果立即显示，在线成员由 WebSocket 通知出现同一会话；详情稳定显示 3 位去重成员
- 离线恢复：一名成员完全离线时创建另一群聊；该成员重启登录后未点击刷新即由 HTTP 快照恢复遗漏会话，随后手动刷新仍保持 3 个会话、目标群聊不重复不消失且成员仍为 3
- 人工验收发现并关闭三项真实缺陷：空快照后的首个通知未同步列表状态、Windows 浅色背景下建群未选框边界不可见，以及两个字段提示继承深色系统文字色；三项均补充自动回归并重新通过全量 Windows 门槛
- 服务端、公共 Protobuf 与 Linux 代码未修改，不重复运行 Ubuntu 全量测试；服务器正式稳定基线仍为 CTest 241/241
- 验收记录不保存密码、Session 或其他凭据；用户已有 `improve.md` 修改与受保护 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：Qt-10 自动测试与真实链路全部关闭，下一唯一任务切换为 Qt-11 文字消息实时闭环只读审计

## 最近完成任务：Qt-9 好友申请处理、删除与实时通知（1A + 2A）

目标：在 Qt-8 基础上一次完成待处理申请列表、同意/拒绝、删除好友和申请/处理/删除三类通知；保持公共协议与服务器不变，通过幂等本地更新、通知增量与删除墓碑抵御重复和乱序，并完成 Windows 自动测试与云端双账号验收。

当前推进状态：

- [x] Qt-8 功能分支已完成 Windows CTest 15/15、云端双账号验收、文档收尾和 `master` 快进合并
- [x] 读取既有课程好友/通知审计和老师固定提交来源，核对申请处理、删除与通知缓存行为
- [x] 核对当前 `friend.proto`、`notify.proto`、网关通知、好友服务事件授权和 Qt 现有分层
- [x] 明确课程 Qt 缺失事件 ID、错误响应类型和通知依赖已加载缓存等不可照搬行为
- [x] 输出 `docs/qt-friend-management-learning.md`，包含并发顺序、幂等合并和最小测试计划
- [x] 修正原 450～600 行低估；用户确认 Qt-9 保持一个完整阶段，预计 850～1,200 行生产代码
- [x] 用户确认 1A：在好友内容区使用“好友 / 新的朋友”常驻视图
- [x] 用户确认 2A：HTTP 成功后立即幂等更新，通知与在途快照使用增量/墓碑合并，重连和手动刷新校准
- [x] 创建统一的 `feature/qt-friend-management` 功能分支并一次性完成 Qt-9
- [x] 实现 1,200 行手写生产代码与 API、控制器、通知、界面 4 组高价值 Windows Qt 测试
- [x] 完成 Windows `--fresh` 配置、完整 Release 构建和全量 CTest 16/16
- [x] 完成云端双账号申请处理、实时通知、删除和重启恢复验收

审计结论：Qt-9 不应把业务解析塞进 `RealtimeController`，而应由独立好友通知分派器同时校验通知类型、oneof 和必需字段。申请以事件 ID、好友以用户 ID 为稳定键；在途 HTTP 快照必须与通知增量、删除墓碑合并，避免乱序覆盖。HTTP 成功负责当前操作者的本地更新，WebSocket 负责对方在线时尽快同步，通知缺失由重连/手动查询恢复。

语义冻结：用户于 2026-09-10 确认 `1A + 2A`。申请列表作为好友内容区常驻视图；当前操作者只在 HTTP 业务成功后立即更新，远端通知按事件 ID/用户 ID 幂等合并，在途快照通过增量和墓碑防止旧数据复活，重连或手动刷新恢复权威状态。

明确边界：本阶段不修改公共协议、网关或好友服务；不实现会话、群聊或消息 UI，也不实现可靠通知 ACK、离线队列或自动无损重连。

### 2026-09-10 - 用户/Codex - Qt-9 Windows 与云端双账号闭环

- 分支与代码节点：`feature/qt-friend-management@482d735`；实现提交 `77f3bb9`，登录表单与用户详情深色系统调色板修复为 `570c5f0`、`482d735`
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-friend-management -BuildJobs 2`；Qt 6.8.3 + MSVC 19.44 全新配置、完整 Release 构建、CTest 16/16，0 失败，最终复验 4.35 秒
- 云端真实成功链：申请人发送后，处理人在线收到申请通知；同意后双方好友列表实时收敛；任一方删除后双方实时移除；再次申请后拒绝，申请人在线收到拒绝结果
- 离线恢复链：被申请人离线期间错过 WebSocket 通知，重启客户端并重新登录后，通过受保护 HTTP 快照恢复待处理申请，验证通知缺失不会永久丢失权威状态
- 服务端、公共 Protobuf 和 Linux 验证入口未修改，因此不重复运行已通过的 Ubuntu CTest 241/241；服务端只用于真实链路验收
- 验收记录不保存密码、Session 或其他凭据；外部修改的 `improve.md` 与受保护 `myrealize.md` 均未读取、未修改、未暂存、未提交

## 最近完成任务：Qt-7 资料修改（1A + 2A + 3A）

目标：在已完成的只读审计上实现昵称、签名、头像和手机号换绑；使用单个资料编辑对话框，允许清空签名，修改成功后立即更新本地资料并自动重新查询权威结果。

当前推进状态：

- [x] 读取老师固定提交中的个人资料编辑、头像选择和手机号换绑页面
- [x] 核对四条受保护接口、Session 身份覆盖、头像 2 MiB 边界和手机号通用凭证消费语义
- [x] 核对当前 `ProfileController/UserApi/AppWindow` 的状态更新与失败重试边界
- [x] 输出 Qt-7 学习说明并只提出会影响一致性、安全或交互的确认问题
- [x] 用户确认 `1A + 2A + 3A`，冻结生产范围与测试门槛
- [x] 创建 `feature/qt-profile-edit` 并实现资料编辑闭环
- [x] 完成 Windows Qt 干净构建与 CTest 12/12
- [x] 完成云端真实网关联调、文档收尾与安全快进合并

审计结论：

- 四条修改路由均为受保护路由；Qt 只发送 Session 和业务字段，网关通过 Redis 解析可信身份并覆盖任何客户端 `user_id`
- 昵称为 3～15 位 ASCII 字母、数字、下划线或连字符且全局唯一；签名最多 64 个 Unicode 码点，服务端允许空字符串用于清空
- 头像原始字节合法范围为 1 字节到 2 MiB；Qt 推荐额外拒绝不可解码图片并原样上传，不做裁剪、压缩或格式转换
- 手机号换绑复用 Qt-6 通用凭证与 60 秒冷却；验证码消费后即使 MySQL 失败也不恢复，同号换绑仍需有效凭证后幂等成功
- 老师客户端的全局验证码 ID、请求发出即倒计时、过早清理 ID 和敏感日志不能照搬；当前 `ProfileController` 应保留资料唯一来源并增加独立编辑状态
- 推荐修改成功后才应用已提交字段，并自动重新查询权威资料；写成功而读回失败时分开提示，不能把已完成的写入谎报成失败
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-08 - Codex - Qt-7 资料修改课程与现状审计

- 权威来源：老师固定提交 `0238559de87edc8abf2206df2144abecde98c8b3` 的 `SelfInfoWidget`、`DataCenter`、`NetClient` 与用户协议；只读参考，不复制完整实现
- 当前契约：四条修改路由由网关 `Forward<true>` 覆盖可信用户 ID；用户服务以 MySQL 为权威，头像经过文件服务，手机号使用一次性通用凭证，ES 均为尽力同步
- 当前 Qt：Qt-5 `ProfileController` 已有读取四态、Session 重试和请求代次，`ProfileService/UserApi` 尚无修改方法，`AppWindow` 仍是只读验收资料卡
- 推荐实现：单个资料编辑对话框，控制器内读取与编辑状态分离；服务器成功后才修改本地资料，再自动调用 `GetUserInfo` 校验权威结果
- 待用户确认：对话框或内联编辑、是否允许清空签名、成功后立即应用并重查或等待重查后再更新

### 2026-09-09 - 用户/Codex - Qt-7 语义与范围冻结

- 用户选择 1A：当前资料卡增加入口，使用单个 `ProfileEditDialog` 承载昵称、签名、头像和手机号换绑
- 用户选择 2A：允许提交空签名，与服务端“合法空 UTF-8 字符串表示清空”契约一致
- 用户选择 3A：修改 RPC 成功后立即应用已提交字段，再自动调用 `GetUserInfo`；读回失败只提示刷新失败，不把已经成功的写入改判为失败
- 冻结客户端范围：扩展 `ProfileService/UserApi/ProfileController/AppWindow/main`，新增资料编辑对话框，调整 QSS、CMake、版本和 Windows 验收脚本；不修改公共 Protobuf、网关或服务端
- 冻结输入语义：头像必须可解码且原始字节为 1 字节到 2 MiB，不裁剪、不压缩、不重编码；手机号继续绑定保存签发手机号、验证码 ID 和 60 秒冷却
- 冻结并发与清理：同一时刻只允许一个编辑请求在途；Session 清理作废全部回调并清除验证码、明文输入上下文和头像临时字节
- 冻结测试：Windows Qt 正式目标由 CTest 11/11 增至 12/12，覆盖五条 API、四类修改成功/失败、输入边界、迟到响应、写成功读回失败和跨账号清理；服务器未改，Linux 基线仍为 241/241
- 明确排除：完整主界面重做、头像裁剪/转换/删除、旧头像垃圾回收、真实短信 SDK、资料离线缓存、好友、会话和消息
- 保护文件：`myrealize.md` 不读取、不修改、不暂存、不提交

### 2026-09-09 - Codex - Qt-7 实现与 Windows 自动验收

- 分支与提交：`feature/qt-profile-edit@fbf96fb`；公共 Protobuf、网关和服务端未修改
- API：`ProfileService/UserApi` 新增资料页验证码与昵称、签名、头像、手机号五条调用；受保护请求只发送 Session 和业务字段，不主动设置 `user_id`
- 状态：`ProfileController` 保持当前资料唯一来源，增加独立编辑操作/状态、输入门禁、请求代次、手机号凭证与 60 秒冷却；普通失败保留旧资料和输入
- 一致性：四类写入只有业务成功后才应用本地字段，再自动读取权威资料；自动刷新失败保留写成功结果并开放人工重新加载
- 页面：新增单个 `ProfileEditDialog`，按字段显示错误；头像选择先检查文件可读、非空、不超过 2 MiB 且可解码，再原样上传
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-profile-edit -BuildJobs 2`
- Windows 结果：Qt 6.8.3 + MSVC 19.44 完成 `--fresh` 配置和完整构建，CTest 12/12、0 失败、3.49 秒；12 个测试程序、9 份协议生成和客户端 EXE 门禁通过
- 新增/扩展测试覆盖五条 API 字段、空签名、昵称/签名/头像边界、可解码头像选择、手机号凭证、错码保留、迟到响应、3A 自动重查、写成功读回失败和窗口入口
- 待完成：通过 SSH 隧道对真实网关依次验证昵称、清空/恢复签名、头像和手机号换绑，再补充结果并安全快进合并
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-09 - 用户/Codex - Qt-7 云端真实闭环与提示修复

- Windows 修复后再次执行 `--fresh` 配置、完整 Release 构建和 CTest 12/12，0 失败，总测试时间 4.08 秒；12 个测试程序、9 份协议生成与客户端 EXE 门禁通过
- 云端文件服务、用户服务与网关均正常运行，Windows Qt 经 SSH 隧道依次完成昵称修改、非空签名后清空、头像上传与权威下载、手机号换绑，以及换绑后重新签发验证码、手机号登录、WebSocket Ready 和资料加载
- 人工验收发现重新打开编辑对话框会显示上一次成功提示；`74938d1` 将反馈限制在发起操作的当前对话框，并增加重开回归测试，资料、验证码冷却和凭证状态保持不变
- 首次头像上传失败由嵌套存储目录未预先创建引起；创建可写目录后同一代码重试成功，确认不是 19.5 KiB 图片、Qt 解码、协议或服务逻辑缺陷
- 公共 Protobuf、网关和服务器业务代码未修改，不重复运行 Ubuntu 全量测试；服务器正式稳定基线仍为 CTest 241/241
- 验收记录不保存真实手机号、验证码、验证码 ID 或 Session；`improve.md` 的既有外部修改与受保护 `myrealize.md` 均未纳入本阶段提交
- 阶段结论：Qt-7 自动测试与真实链路全部关闭，下一唯一任务切换为 Qt-8 好友列表、搜索与申请只读审计

明确边界：不在审计前编码，不顺手重做主界面；头像裁剪、旧头像垃圾回收、真实短信 SDK、资料离线缓存、好友与会话继续留在后续阶段。

## 最近完成任务：Qt-6 手机号认证

目标：在约 450～650 行手写生产 C++/QSS 内，为现有认证页面增加手机号验证码、注册与登录，并复用同一 Session、WebSocket 鉴权和资料链；增加默认关闭的 3B 开发态固定码装配以完成真实联调，不提前实现手机号换绑或真实短信 SDK。

当前推进状态：

- [x] 只读核对老师固定提交中的 `PhoneLoginWidget → DataCenter → NetClient` 调用链
- [x] 核对当前三条网关公开路由、用户服务校验顺序、Redis 5 分钟凭证/60 秒冷却/5 次错误/一次性消费语义
- [x] 核对 Qt-3 `AuthPage + AuthController + UserApi` 与 Qt-4/Qt-5 下游组装点
- [x] 输出 `docs/qt-phone-auth-learning.md`，分离课程事实、当前能力、推荐状态机和模拟短信联调缺口
- [x] 用户回答文档末尾三个确认问题，确认验证码本地生命周期并选择 3B 云端联调方式
- [x] 冻结生产代码和测试范围，准备创建 `feature/qt-phone-auth`
- [x] 实现并完成 Windows 自动验收与所选云端联调

审计结论：

- 老师使用独立手机号窗口和 `DataCenter` 全局验证码 ID；本项目继续使用单 `AppWindow`，推荐扩展现有认证页与控制器，使用户名和手机号登录共享唯一 Session
- 当前协议不含验证码用途；沿用已确认的 1A 通用凭证，注册、登录和未来换绑可以消费同一凭证中的任意一条路径，但只能成功一次
- 客户端必须共同保存签发手机号、验证码 ID 和本地冷却；手机号改变立即作废旧 ID，60 秒倒计时只在服务端明确签发成功后启动
- 提交失败时推荐保留凭证供错码重试，不解析中文错误推断是否已消费；注册或登录成功一定清理凭证，手机号注册成功不创建 Session
- 当前 `MockSmsSender` 静默成功且 Redis 只存摘要，人工拿不到验证码；用户已选择 3B：仅在显式有效的 `IM_DEV_SMS_CODE` 下向模拟装配注入固定码，默认仍安全随机且日志/响应不暴露明文
- 公共 Protobuf、三条网关路由和手机号业务服务已经完成，无需为 Qt-6 改变课程接口；手机号换绑继续留在 Qt-7
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-08 - Codex - Qt-6 手机号认证课程与现状审计

- 权威来源：老师固定提交 `0238559` 的 `phoneloginwidget.cpp`、`datacenter.cpp`、`NetClient.cpp` 与 Qt 用户协议；只读参考，不复制完整实现
- 当前基础：Qt-2 异步 Protobuf HTTP、Qt-3 统一认证与内存 Session、Qt-4 WebSocket 鉴权、Qt-5 资料加载均已验收；服务器手机号链路已通过 Ubuntu CTest 164/164，完整服务器基线为 240/240
- 推荐实现：扩展 `AuthService/UserApi/AuthController/AuthPage`，增加认证方式、验证码请求门禁、手机号与 ID 绑定、60 秒 `QTimer` 和手机号注册/登录；登录成功继续发出既有 `authenticated(session)`
- 计划测试：新增独立手机号认证测试并扩展 UserApi/窗口测试，Windows 正式目标由 CTest 10/10 增至 11/11；3B 增加 1 项用户服务配置解析测试，Ubuntu 正式目标由 CTest 240/240 增至 241/241（brpc 105、用户闭环 49）
- 已确认：统一认证页面与 Session、通用凭证的本地清理/保留规则，以及 3B 模拟短信云端联调

### 2026-09-08 - 用户/Codex - Qt-6 语义与范围冻结

- 用户接受扩展现有 `AuthPage + AuthController`，用户名与手机号登录共用唯一内存 Session，并继续复用 Qt-4 WebSocket 与 Qt-5 资料链
- 用户接受本地保存 `issued_phone + verify_code_id + cooldown`：手机号改变立即作废 ID，登录/注册模式切换保留通用凭证，提交失败保留凭证供重试，成功一定清空
- 用户选择 3B；冻结 `IM_DEV_SMS_CODE` 为默认关闭的开发配置，严格 4 位数字，有效时只影响模拟短信装配，无效时拒绝启动，日志和响应不得输出明文
- 冻结 Qt 修改为 `AuthService/UserApi/AuthController/AuthPage`、QSS/CMake/版本和对应测试；服务端仅新增开发码解析小模块、入口装配、现有用户 RPC 目标中的 1 项测试与 Linux 计数
- 正式门槛冻结为 Windows Qt CTest 11/11、9 份协议生成和 EXE 门禁，以及 Ubuntu 全量 CTest 241/241；公共 Protobuf、网关路由、Redis 生命周期和 Qt-4/Qt-5 语义不变
- 明确排除真实短信 SDK、手机号换绑、验证码用途字段、持久化 Session、自动重连与错误文案解析
- 保护文件：`myrealize.md` 不读取、不修改、不暂存、不提交

### 2026-09-08 - Codex - Qt-6 实现与 Windows 自动验收

- 分支与提交：`feature/qt-phone-auth@9e5649a` 实现 Qt 手机号认证和 3B 服务端装配；`f821817` 调整 Linux RabbitMQ 版本只读核对，不改变业务语义
- 客户端：`AuthService/UserApi` 接入三条公开路由；`AuthController` 增加认证方式、请求代次、手机号与凭证 ID 绑定、60 秒 `QTimer` 冷却和统一 Session；`AuthPage` 复用单窗口展示手机号登录/注册
- 服务端：`IM_DEV_SMS_CODE` 默认关闭，严格四位数字才向现有模拟短信装配注入固定码；格式错误拒绝启动，日志和响应不包含明文
- Windows 正式命令：`scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-phone-auth -BuildJobs 2`
- Windows 结果：Qt 6.8.3 + MSVC 2022 x64 完成干净配置和完整构建，CTest 11/11、0 失败；9 份协议生成、客户端 EXE 和手机号成功/失败/边界门禁均通过
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-08 - 用户/Codex - Qt-6 Ubuntu 与云端真实闭环

- Ubuntu 验收节点：`feature/qt-phone-auth@f821817`；先执行正式脚本完成 182 步干净构建，再按本机环境设置 `IM_ES_HOST`、`IM_MYSQL_*`、`IM_REDIS_HOST` 与 `IM_RABBITMQ_URI` 执行完整 CTest
- 最终结果：CTest 241/241、0 失败、44.42 秒、退出码 0；标签为 `brpc` 105、`config` 8、`es` 9、`etcd` 3、`gateway` 21、`odb` 13、`rabbitmq` 3、`redis` 9，无意外 Skip
- 环境波动：正式脚本首轮只有既有 ES 消息索引测试发生一次瞬时连接失败，单项重试通过；最终未修改代码的完整复验全绿。一次手工命令遗漏 `IM_REDIS_HOST` 导致 Redis 9 项环境门禁失败，补齐变量后同一代码全绿
- 真实链路：用户服务以调用者临时输入且不回显的开发码启动，默认关闭语义不变；网关通过 Etcd 发现用户服务，Windows Qt 经 SSH 隧道完成验证码申请、手机号注册、60 秒冷却、重新取码和手机号登录
- 下游结果：手机号登录取得唯一内存 Session，随后 WebSocket 首帧鉴权 Ready，并通过受保护 HTTP 接口成功加载当前用户资料；未记录具体手机号、验证码、验证码 ID 或 Session
- 阶段结论：Qt-6 自动测试、正式 Linux 依赖回归和 3B 云端真实成功链全部关闭；下一唯一任务为 Qt-7 资料修改只读审计
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：Qt-5 个人资料只读

目标：沿用 Qt-3 的认证状态和 Qt-4 的 Ready 状态，审计并接入 `get_user_info`，展示当前用户的昵称、签名、手机号和头像；先核对协议、调用链与失败边界，不提前实现资料修改、好友、会话或聊天页面。

当前推进状态：

- [x] 只读核对老师固定提交中的个人资料读取页面、当前 `GetUserInfo` 协议、网关可信身份覆盖和 Qt-4 Ready 组装点
- [x] 输出最小 Qt-5 学习说明；用户授权在阅读和回答期间先按文档推荐语义实现
- [x] 冻结生产代码、测试与明确排除项，准备创建独立功能分支
- [x] 实现并完成 Windows 自动验收与云端真实纵向联调

审计结论：

- 老师客户端在 `MainWidget` 构造时并行请求本人资料和建立 WebSocket，资料弹窗读取 `DataCenter` 缓存；本项目 Qt-5 推荐利用已经完成的显式首帧鉴权，在 `RealtimeController::Ready` 后再请求资料
- 当前 `GetUserInfoReq` 支持 Session 与可选 user_id；查询本人时 Qt 只发送 Session，网关从 Redis 解析可信身份并覆盖 user_id，再经 Etcd/brpc 调用用户服务
- 用户服务以 MySQL 资料为权威；avatar_id 为空会成功返回空头像，avatar_id 非空但文件下载失败会严格返回业务失败
- 当前响应没有稳定错误码，Qt 不解析中文 errmsg 猜测 Session 状态；一般资料失败保留认证并允许重试，现有 `authenticationLost` 仍是清 Session、清资料和返回登录的唯一依据
- 拟新增独立资料四态与请求代次，避免鉴权前请求、重复在途、旧账号资料残留和迟到回调覆盖；空或不可解码头像使用本地默认头像
- 明确排除资料修改、头像上传/裁剪、好友/会话/消息、Session/资料持久化，以及服务端和公共协议改动
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-07 - 用户/Codex - Qt-5 推荐语义与实现范围冻结

- 用户考虑阅读与实现耗时，明确授权 Codex 先按学习说明中的推荐方案实现，三个理解问题可在实现期间补答；合并前如有不同选择再调整
- 临时冻结语义：只在 Qt-4 WebSocket `Ready` 后拉取资料；资料失败保留认证并提供人工重试；空或不可解码头像显示本地默认头像；只有既有 `authenticationLost` 路径清 Session、清资料并返回登录
- 冻结生产范围：新增资料值对象/服务接口、`ProfileController`，扩展 `UserApi`、`AppWindow`、`main`、CMake 与 QSS；不修改服务端和公共 Protobuf
- 冻结测试：扩展 `UserApi` 路由/字段映射测试和窗口纵向流程测试，新增资料控制器成功、失败、空 Session、重复请求、重试与迟到响应测试；正式 Windows 目标由 CTest 9/9 增至 10/10
- 明确排除：资料修改、头像选择/上传/裁剪、好友/会话/消息、Session/资料持久化、中文 errmsg 分型、自动重连，以及服务端或协议修改

### 2026-09-07 - Codex - Qt-5 实现与 Windows 自动验收

- 分支：`feature/qt-profile-read`，从审计与范围冻结基线 `master@20ba41c` 创建；服务端和公共 Protobuf 未修改
- API：`UserApi::fetchCurrentProfile` 只设置 Session 并映射本人资料；业务成功但缺少 `user_info` 时返回畸形协议错误，避免访问未设置的 Qt Protobuf message
- 状态：新增 `ProfileController` 四态、单请求门禁、人工重试、必要身份字段校验和请求代次；`clear` 会作废旧回调，避免跨账号展示资料
- 页面：`AppWindow` 只在 WebSocket `Ready` 后加载资料，展示用户 ID、昵称、签名、手机号和头像；空或不可解码头像使用本地默认头像，资料失败保留 Session，`authenticationLost` 仍统一清认证与资料
- 测试：新增资料控制器测试程序并扩展 UserApi/窗口纵向测试，覆盖成功、空 Session、重复请求、业务失败重试、缺字段/缺 message、迟到回调、Ready 前不请求、不可解码头像回退和断线清理
- Windows 验收：Qt 6.8.3 + MSVC 19.44，执行 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-profile-read -BuildJobs 2`，`--fresh` 配置、完整构建、CTest 10/10、9 份协议生成和客户端 EXE 门禁全部通过
- 首轮测试曾因单测直接读取未设置的 proto3 optional `user_id` 抛异常；改为检查 `hasUserId()==false` 后最终干净验收通过，生产代码未因测试缺陷改变
- 服务端与协议未修改，不重复执行既有 Ubuntu CTest 240/240；剩余门槛为复用 SSH 隧道完成云端真实资料显示、空头像与断线返回登录联调
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-09-08 - 用户/Codex - Qt-5 学习语义确认

- 用户确认等待 WebSocket `Ready` 后再加载资料，是为了让阶段顺序与错误归属更清楚
- 用户确认 MySQL、头像文件或网络等资料读取故障可以通过重试补救；单次资料失败不足以证明 Session 已失效，因此不直接退出登录
- 用户接受空或不可解码头像显示默认头像、资料失败留在主页面人工重试，以及只由现有 `authenticationLost` 清 Session、清资料并返回登录
- 本轮只补充用户选择记录，没有修改 C++、CMake、测试或协议，因此不重复运行已经通过的 Windows CTest 10/10

### 2026-09-08 - 用户/Codex - Qt-5 云端真实资料闭环

- 云端 MySQL、Redis、Etcd 与 Elasticsearch 均处于活动状态；用户服务监听 `127.0.0.1:8000` 并注册 Etcd，网关监听 HTTP `127.0.0.1:9000` 和 WebSocket `*:9001`，且已发现用户服务节点
- Windows Qt 通过 SSH 本地端口转发访问云端网关；成功路径依次完成用户名登录、WebSocket 首帧鉴权、受保护的 `get_user_info` 请求和资料 Ready 展示
- 页面真实显示 MySQL 中的昵称与用户 ID；该账号头像、签名和手机号为空，客户端分别显示本地默认“人”头像、“暂无个性签名”和“未绑定手机号”，验证空值回退语义
- 首轮登录曾返回“登录服务暂不可用”；用户服务日志明确给出 MySQL `1045 Access denied`，使用已验证的运行时密码重启用户服务后即恢复，确认属于启动环境凭据错误而非客户端、网关、Redis 或资料读取代码缺陷
- 资料失败保留 Session、人工重试和 `authenticationLost` 清理已由 Windows 自动测试覆盖；真实成功链与空头像由本轮云端联调补齐，因此 Qt-5 验收关闭
- 本轮只补充真实联调记录，没有修改 C++、CMake、服务端或公共协议，不重复运行已通过的 Windows CTest 10/10 与 Ubuntu CTest 240/240；保护文件 `myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：Qt-4 WebSocket 建连与首帧鉴权

目标：在约 400～550 行手写生产代码内，使用 Qt WebSockets 建立可测试连接状态机，以 Qt-3 保存的 Session 完成 `/ws` 首帧鉴权；先补学习说明并等待用户理解确认，不提前实现自动重连、好友通知或消息页面。

当前推进状态：

- [x] 只读核对老师固定提交 `0238559` 的 Qt `QWebSocket` 首帧行为、当前 canonical 鉴权协议和网关关闭语义
- [x] 核对 Qt-3 `AuthController::sessionId()`、`authenticated` 信号、`AppWindow` 组装点与现有 CMake 依赖
- [x] 输出 `docs/qt-websocket-auth-learning.md`，讲清 HTTP/长连接区别、三层成功、状态机、代次和 Session 断线边界
- [x] 确认当前 Qt 6.8.3 MSVC 2022 安装缺少 Qt WebSockets 组件，将补装作为编码前独立环境门槛
- [x] 用户回答学习说明末尾两个确认问题，理解连接成功不等于鉴权 Ready，以及 Ready 后断线的 Session 清理语义
- [x] 补装并验证 Qt 6.8.3 MSVC 2022 64-bit 的 Qt WebSockets 组件（DLL、CMake config 均为 6.8.3）
- [x] 冻结约 400～550 行生产代码、测试和排除项，再从当前 `master` 创建功能分支
- [x] 实现 `QWebSocket transport → 鉴权状态机 → AppWindow 状态展示` 最小闭环
- [x] 完成 Windows 干净构建/CTest 与本地真实 WebSocket 往返
- [x] 完成云端真实首帧鉴权与 Ready 后断线返回登录联调

审计结论：

- `connected()` 只代表网络和 WebSocket 握手完成；只有鉴权响应能解析、`request_id` 匹配且 `success=true` 才进入 Ready
- 纯连接/握手失败时鉴权请求尚未被接受，可保留 Qt-3 Session 人工重试；鉴权请求发出后断开可能存在“服务端已接受但响应丢失”的竞态，不能宣称 Session 一定有效；Ready 后当前连接断开则必须退出在线状态
- 沿用 1A 单连接所有权：新连接接管并关闭旧连接；客户端也使用连接代次忽略旧回调，防止迟到事件污染新状态
- Qt-4 只转交 Ready 后的原始二进制通知，不解释五类业务载荷；自动重连、TTL/续约与离线补偿继续保留在 `improve.md`
- 环境门槛已通过：`D:\Qt\6.8.3\msvc2022_64` 中 `Qt6WebSockets.dll` 与 `Qt6WebSocketsConfig.cmake` 均存在，运行库版本为 6.8.3
- 冻结生产文件：新增 `websocket_transport`、`qt_websocket_transport`、`realtime_controller`，修改 `AuthController`、`AppWindow`、`main`、CMake 与 QSS；测试新增状态机 fake 与本地 `QWebSocketServer` 往返，并更新窗口/认证测试
- 鉴权前失败保留 Session 且只提供人工重试；鉴权请求发出后的断线仍标记为结果不确定，不宣称 Session 有效；Ready 后断线清空本地 Session 并返回登录页
- 明确排除：不解析五类 `NotifyMessage`，不实现自动重连、Session 持久化、TTL/续约、好友/会话/聊天页面，也不修改服务端或公共协议

### 2026-09-04 - Codex - Qt-4 实现与 Windows 验收

- 分支：`feature/qt-websocket-auth`，从包含范围冻结提交 `master@98ff309` 创建；受保护文件 `myrealize.md` 未读取、未修改、未暂存
- 分层实现：`WebSocketTransport` 隔离测试接口，`QtWebSocketTransport` 只适配 `QWebSocket`，`RealtimeController` 负责五态、Protobuf 首帧、request_id、5 秒超时和连接代次，`AppWindow` 只展示状态并触发人工重试
- 状态语义：握手成功只进入 `Authenticating`；响应可解析、请求号匹配且 `success=true` 后才 Ready；鉴权前失败保留 Session，Ready 后断开清空本地 Session 并返回登录
- 范围统计：新增/修改约 500 行手写生产 C++、CMake 与 QSS，仍位于冻结的 400～550 行预算内；Ready 后二进制帧只原样转交，不解析五类通知
- 自动测试：状态机 fake 覆盖空 Session、发送失败、畸形帧、错请求号、业务失败、文本帧、20ms 测试超时、迟到旧回调、重复终止、Ready 后通知与断线；本地 `QWebSocketServer` 覆盖真实握手、`/ws` 路径、二进制往返和正常关闭
- Windows 验收：Qt 6.8.3 + MSVC 19.44 执行 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-websocket-auth -BuildJobs 2`，`--fresh` 配置、完整构建和 CTest 9/9 通过，9 份 Qt Protobuf 源码及客户端 EXE 均生成
- 服务端与 canonical 协议未修改，因此不重复运行 Ubuntu CTest 240/240；剩余唯一验收是复用 SSH 隧道完成云端真实首帧鉴权及 Ready 断线行为

### 2026-09-07 - 用户/Codex - Qt-4 云端真实 WebSocket 闭环

- 联调提交：`feature/qt-websocket-auth@0224053`；用户服务监听 `127.0.0.1:8000`，网关监听 HTTP `127.0.0.1:9000` 与 WebSocket `*:9001`，网关已从 Etcd 发现用户服务节点
- Windows 通过 SSH 本地端口转发访问云端网关；HTTP 端口可达且未知根路径返回 404，WebSocket 端口可达
- 成功路径：新测试账号完成用户名注册和登录，Qt 使用内存 Session 建立 `/ws` 二进制首帧鉴权，收到匹配的成功响应后显示“实时连接已就绪”
- 断线路径：保持网关进程运行，只终止 SSH 隧道；客户端清除本地认证状态并返回登录页，Redis `DBSIZE` 从 18 降至 16，证明当前连接的 Session 与在线状态各删除一条
- 边界发现：直接对网关按 `Ctrl+C` 会由默认信号行为终止进程，WebSocket `OnClose` 来不及完成，Redis `DBSIZE` 曾保持 16 不变；这不是连接断线验收路径，已作为网关优雅关停与无 TTL 残留风险记录到 `improve.md`
- 本轮只补充真实联调记录，没有修改 C++、CMake 或公共协议，因此不重复运行已通过的 Windows CTest 9/9 与 Ubuntu CTest 240/240；保护文件 `myrealize.md` 未读取、未修改、未暂存、未提交
- 阶段结论：Qt-4 自动测试、Windows 干净构建、本地真实 WebSocket 和云端真实鉴权/断线清理全部通过；下一唯一任务为 Qt-5 个人资料只读

## 最近完成任务：Qt-3 用户名登录与注册

目标：在约 400～550 行手写生产代码内，用 1A 分层和 2A 简化视觉完成用户名登录/注册表单、输入校验、模式切换、重复提交保护、两条真实网关 API 与内存 Session；不提前实现手机号认证或 WebSocket。

当前推进状态：

- [x] 只读核对用户名注册/登录协议、网关公开路由、服务器输入规则、Session 语义与老师客户端调用方向
- [x] 输出 `docs/qt-login-register-learning.md`，先建立 Widgets 表单、状态驱动 UI、busy 和内存 Session 认知
- [x] 用户回答学习说明末尾两个确认问题，理解服务端复验、乱序覆盖与 Session 边界
- [x] 从 `master@2f8a6c3` 创建 `feature/qt-username-auth` 并冻结本阶段文件和测试范围
- [x] 实现 `AuthPage → AuthController → UserApi → ProtobufHttpClient` 最小闭环
- [x] 覆盖成功、失败、空输入、长度/字符边界、密码不一致、重复点击和失败不污染 Session
- [x] 完成 Windows `--fresh` 干净构建、全量编译和 CTest 7/7；用户再次复验 7/7、0 失败
- [x] 补齐正式用户服务实例的 Etcd 自注册，并在 Ubuntu 22.04 完成 CTest 240/240、0 失败回归
- [x] 云端联调环境将占用 6379 的 Redis 5.0.14 安全备份并切换为 systemd 管理的 6.0.16，12 个既有 Key 完整保留
- [x] 根据当前 ODB 实体生成并核对生产表结构，补充无 `DROP TABLE` 的幂等 `create_user_table.sql`
- [x] 在云端创建 `im.user` 并核对乐观锁列、密码长度与唯一索引
- [x] 完成云端真实注册、重复注册、错误密码和正确登录联调

范围边界：

- 只接入 `/service/user/username_register` 和 `/service/user/username_login` 两条公开路由
- 注册成功只切回登录模式，不创建 Session；只有成功登录且 Session 非空才更新内存状态
- 不保存密码或 Session，不记录敏感请求正文；协议遗留验证码字段保持为空
- 手机号认证留到 Qt-6，WebSocket 鉴权留到 Qt-4，好友与聊天页面留到后续阶段
- 保护文件：`myrealize.md` 不读取、不修改、不暂存、不提交

审计结论：

- 用户名为 3～15 位 ASCII 字母、数字、下划线或连字符；密码为 6～15 位 ASCII 字母或数字
- Qt 客户端提前校验只改善体验，服务器验证仍是安全边界
- busy 状态确保同一时刻只有一个认证请求在途，避免乱序结果覆盖有效状态
- 继续使用 Qt-2 的异步 callback 和统一错误，不嵌套 `QEventLoop::exec()` 阻塞 GUI
- 自动测试使用 fake API 保证确定性，并由云端真实网关联调补充端到端证据

实现结论：

- 新增认证抽象、用户 API、控制器和复用登录/注册表单，共新增 471 行非空生产 C++，没有超过本阶段约 500 行预算
- `UserApi` 只映射两条公开路由，遗留验证码字段保持为空；Qt-2 继续负责 request_id、总超时和统一错误
- `AuthController` 统一执行本地校验、busy 单请求门禁和内存 Session 更新，异步回调用 `QPointer` 防止访问已销毁控制器
- `AuthPage` 复用一套 Widgets 表单，通过模式状态控制确认密码、按钮文字、提示和禁用状态
- Windows Qt 6.8.3 + MSVC 2022 已完成干净配置、全量构建和 CTest 7/7，9 份协议与客户端可执行文件一并验证
- 用户于 2026-09-03 独立复验 CTest 7/7、0 失败、总耗时 1.86 秒；Windows 自动验收已关闭
- 联调前核对发现 `services/user/src/main.cpp` 尚未像文件、语音、转发等正式入口一样持有 Etcd Registry；必须先补齐实例自注册，否则网关无法通过服务发现选择用户节点
- 自注册修复冻结为 `services/user/src/main.cpp` 与用户服务链接关系：保留现有监听地址配置，复用公共 `Registry`、`BuildServiceKey`、3 秒租约和统一 `instance_name/access_host` 参数，不修改协议或认证语义
- `feature/qt-username-auth@6f555d3` 于 2026-09-03 在 Ubuntu 22.04 通过正式脚本完整回归：CTest 240/240、0 失败、总耗时 75.24 秒、退出码 0；标签为 brpc 104、config 8、es 9、etcd 3、gateway 21、odb 13、rabbitmq 3、redis 9
- 首轮完整回归仅 `EsMessageIndexIntegrationTest.CreateUpsertAndSearchRoundTrip` 瞬时失败；设置 `IM_ES_HOST` 后该用例真实单跑 1/1 通过，未改代码再次执行正式脚本即 240/240，验收轮次无意外 Skip
- 该回归确认自注册改动能够在完整 Linux 依赖环境编译并且既有行为未回退；随后云端端到端联调已确认真实 Etcd key、网关发现和 Qt 请求往返
- 云端运行依赖检查确认 MySQL、Etcd 和 Elasticsearch 7.17.21 健康；旧 Redis 5.0.14 占用 6379，经 `SAVE` 和独立 RDB 备份后切换到 Redis 6.0.16，`DBSIZE` 仍为 12
- 云端使用无 `DROP TABLE` 的幂等脚本创建 `im.user`，实表包含 ODB 乐观锁 `version`、`varchar(255)` 密码列以及 `user_id_i`、`nickname_i`、`phone_i` 三个唯一索引
- 2026-09-04 以 `feature/qt-auth-integration@9e64db4` 完成真实联调：用户服务注册 `/service/user_service/instance-1 → 127.0.0.1:8000`，网关成功发现节点，Windows Qt 经 SSH 隧道访问本地映射的 9000/9001
- 成功路径为新用户名注册后切回登录页、正确密码登录后进入 Overview；失败路径为重复注册提示用户名已存在、错误密码登录留在登录页
- 登录前 Redis `DBSIZE=12`，登录后为 14，符合新增一条 `session_id → user_id` 与一条用户在线状态记录；检查过程未输出 Session、密码或请求正文

## 最近完成任务：Qt-2 HTTP/Protobuf 基础

目标：在约 400～550 行手写生产代码内，实现可替换、可测试的 HTTP POST + Protobuf 传输基础，包括请求 ID、统一错误、有界超时、响应 ID 与反序列化校验；不编写登录界面、WebSocket 或具体业务状态。

当前推进状态：

- [x] 只读核对 Qt 6.8 Network API、网关 2A HTTP 200 + Protobuf 错误语义和老师 `NetClient` 调用链
- [x] 在编码前输出 `docs/qt-http-protobuf-learning.md`，只覆盖异步事件和请求生命周期两个核心概念
- [x] 用户回答学习说明末尾两个确认问题，理解异步事件循环、`deleteLater()` 和单次完成语义
- [x] 从 `master@6c1eb04` 创建 `feature/qt-http-transport`，冻结 6 个生产文件、约 430～520 行和 2 组测试
- [x] 实现 `transport → api` 最小边界，不让 UI 直接持有 `QNetworkReply`
- [x] 覆盖 fake HTTP 成功、业务失败、畸形 PB、超时、拒绝连接和响应 ID 不匹配
- [x] 完成 Windows 干净配置、完整构建和 CTest 5/5 验收

范围边界：

- Qt Network 已在 Qt-2 正式加入 CMake，具体业务 API 仍留到对应业务阶段
- 不记录密码、验证码、Session 或完整请求正文，不在 transport 层解释具体业务页面
- WebSocket 留到 Qt-4，登录/注册表单留到 Qt-3
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

冻结文件与测试：

- 生产文件：统一错误/结果、抽象 HTTP transport、Qt Network transport、泛型 Protobuf HTTP API，共 6 个 `.h/.cpp`、322 行非空代码
- transport 测试：本地 `QTcpServer` 覆盖 POST/Content-Type/正文、HTTP 状态、总超时单次完成和拒绝连接
- api 测试：注入 fake transport 覆盖成功、业务失败、畸形 PB、响应 request_id 不匹配和传输错误透传
- CMake 仅新增 Qt Network 与两项测试入口；不新增页面、WebSocket、具体登录接口或敏感日志

审计结论：

- 保留老师 `QNetworkAccessManager` POST、`QNetworkReply` 异步回调和 Protobuf 正文的课程方向，但不沿用硬编码地址和巨型 `NetClient + DataCenter` 耦合
- Qt 6.8 的 transfer timeout 是传输静默超时；本项目的有界总耗时将使用总期限定时器、`abort()` 和单次完成门闩
- 网关 2A 中 HTTP 200 仍可能是 `success=false` 的业务失败，客户端还要区分网络、HTTP、畸形 PB、request_id 错配和业务错误
- Qt-2 使用 fake/local 测试制造六类确定性结果；Qt-3 登录/注册闭环再首次连接云端真实网关

实现结论：

- `QtHttpTransport` 使用长期 `QNetworkAccessManager`、每请求 `QNetworkReply`、`QTimer` 总期限、`abort()`、`deleteLater()` 和共享单次完成门闩
- HTTP 状态优先于 Qt 对 4xx/5xx 的网络错误枚举分类；无 HTTP 响应的连接故障保持为 Network，总期限保持为 Timeout
- `ProtobufHttpClient` 注入 UUID、序列化请求，并依次检查传输、空/畸形 PB、request_id 和 `success/errmsg`
- Windows Qt 6.8.3 + MSVC 2022 完成 `--fresh` 配置、Release 全量构建和 CTest 5/5，9 份协议与客户端可执行文件一并验证
- 本轮未修改公共协议或服务器代码，因此不重跑 Linux CTest 240/240；`myrealize.md` 继续完全排除

## 最近完成任务：Qt-1 工程骨架

目标：在 300～500 行手写生产代码内，建立 Qt6-only CMake、`QApplication`、最小窗口、页面容器、资源入口和可注入地址配置；只做工程骨架和协议契约。

完成状态：

- [x] 从 `master@d98411f` 创建 `feature/qt-client-shell`，冻结为 392 行生产代码和 3 组 Qt Test
- [x] 固定 Qt6-only CMake，生成并链接 9 份客户端协议
- [x] 实现 `AppConfig` 默认/注入地址与 HTTP、WebSocket 协议/路径/敏感部分校验
- [x] 实现 `QApplication`、`AppWindow`、`QStackedWidget` 页面容器、对象树和 QRC/QSS 资源入口
- [x] 覆盖配置默认/覆盖/非法参数、窗口显示/对象树/页码边界，以及登录/鉴权/资料协议往返和截断失败
- [x] `scripts/windows/verify_qt_client.ps1` 完成干净配置、Release 全量构建和 CTest 3/3；真实 EXE 事件循环冒烟 2 秒通过
- [x] 明确未加入 Qt Network、WebSockets、真实 HTTP、真实 WebSocket 或业务页面
- [x] 补充 `docs/qt-client-shell-learning.md`，用普通 C++ 映射解释事件循环、对象树、页面容器、AUTOMOC/AUTORCC、配置和测试

实现结论：

- 默认地址与服务器实际网关一致：`http://127.0.0.1:9000`、`ws://127.0.0.1:9001/ws`，部署时可用 `--http-url` 和 `--websocket-url` 注入
- `AppWindow` 通过 Qt 父子对象树管理页面，不手工删除子控件；`Q_OBJECT`、AUTOMOC 和 QRC/AUTORCC 已进入正式构建
- 测试目录使用 `QT_QPA_PLATFORM=offscreen`，窗口测试仍真实调用 `show()`；Windows 正式构建目录保持纯英文
- 第一条纵向闭环继续按 Qt-2 HTTP、Qt-3 登录注册、Qt-4 WebSocket 鉴权、Qt-5 个人资料只读推进
- 后续每个 Qt 阶段先输出只覆盖当前概念的短学习说明，完成理解确认后再编写该阶段生产代码
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：手机号验证码、注册、登录与换绑（1A + 2A）

目标：在已验收的用户名注册/登录、资料和 Redis Code 数据层基础上，实现可替换模拟短信、手机号绑定的一次性验证码、手机号注册、手机号登录和可信身份换绑；不提前编码网关、Qt 或真实短信密钥。

当前推进状态：

- [x] 读取老师固定提交 `0238559` 的手机号验证码、注册、登录、换绑及网关调用链
- [x] 对照当前 `user.proto`、Redis `VerificationCodeStore`、ODB 用户表、ES 与 B1 登录状态接口
- [x] 输出 `docs/user-phone.md`，登记模拟短信、验证码一次性消费、并发唯一性与失败补偿边界
- [x] 用户确认 `1A + 2A`，创建 `feature/user-phone`，冻结新增 16 项，正式目标 CTest 164/164、`brpc` 69 项、`redis` 9 项
- [x] 实现验证码原子签发、pending/active 生命周期、60 秒冷却、5 次尝试与原子一次性消费
- [x] 实现模拟短信抽象、手机号仓储接口、四个手机号 RPC、B1 登录复用与 ES 尽力同步
- [x] 新增 4 项真实 Redis、10 项手机号 RPC、2 项真实 MySQL 测试
- [x] 完成本地 C++17 语法、静态计数、CMake/脚本审查与 `git diff --check` 门禁
- [x] 提交并推送 `feature/user-phone@3cb056f`，确认不包含 `myrealize.md`
- [x] Ubuntu 22.04 完成 CTest 164/164，MySQL、Redis、ES 集成测试均真实执行
- [x] 记录验收结果；验收记录提交后核对提交关系并 fast-forward 合并到 `master`

### 2026-08-12 - Codex - 手机号验证码、注册、登录与换绑课程核对

- 权威来源：老师固定提交 `0238559` 的用户服务、Redis、MySQL、短信 DMS、用户协议与四条网关路由
- 课程事实：验证码只保存 `code_id -> code`；注册和换绑不消费，登录采用非原子的查询后删除；换绑由网关解析 Session 并覆盖可信 `user_id`
- 当前能力：四个手机号 RPC 协议、5 分钟 Redis Code、唯一手机号列、ES 手机号侧写与 B1 登录状态均已具备，但正式手机号仓储、RPC、短信抽象与装配尚未实现
- 推荐边界：模拟短信、验证码绑定手机号并原子消费、MySQL 唯一索引最终裁决、消费后失败不恢复、MySQL 权威且 ES 尽力同步
- 用户已确认：1A 通用手机号控制权凭证；2A 可信 Session + 新手机号验证码，换绑到原手机号在消费有效验证码后幂等成功
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-12 - 用户/Codex - 1A + 2A 选择与测试冻结

- 分支：从 `master@29fe15f` 创建 `feature/user-phone`
- 1A：不修改 `user.proto`，验证码绑定手机号并作为注册、登录、换绑共用的一次性控制权凭证
- 2A：内部换绑 RPC 只接受可信调用方注入的 `user_id`，验证新手机号；原号码在消费有效验证码后幂等成功
- 测试冻结：新增 4 项真实 Redis、10 项手机号 RPC、2 项真实 MySQL，正式目标 CTest 164/164、`brpc` 69 项、`redis` 9 项
- 范围外：真实短信密钥、短信网关、人机验证、公网网关路由、Qt 接入、用途枚举与更强重新认证
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-12 - Codex - 手机号业务闭环实现与本地门禁

- 实现节点：`feature/user-phone@3cb056f`，已推送至 Gitee 同名分支
- Redis：新增 `code:` 命名空间与 Lua 原子签发、pending 激活、条件清理、5 次错码计数、当前签发校验和一次性消费
- 用户服务：新增可注入短信发送器、OpenSSL CSPRNG 验证码适配器、手机号仓储接口和四个正式 RPC；注册/换绑以 MySQL 为权威，登录复用 B1，ES 失败仅待补偿
- 测试：新增 4 项真实 Redis、10 项真实 brpc 手机号 RPC、2 项真实 MySQL；静态计数为 163 个 GTest 加 1 个 bootstrap，正式目标 164/164
- 本地门禁：内存仓储、ODB 适配器、Redis 手机号适配器、验证码 Store 与用户服务核心五组 C++17 `-fsyntax-only` 通过，`git diff --check` 通过
- Windows 限制：基础 CMake 配置成功，但旧本地静态库绝对路径在中文工作区被 MinGW 链接器错误解码；完整 brpc/ODB/MySQL/Redis/ES 以 Ubuntu 22.04 验收为准
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-13 - 用户/Codex - 1A + 2A 手机号链路 Linux 验收

- 验收分支：`feature/user-phone@678c753`，实现节点为 `3cb056f`
- 验证命令：设置 `IM_ES_HOST` 与 `IM_MYSQL_*` 后执行 `bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验收结果：CTest 164/164，0 失败，总耗时 33.32 秒，退出码 0
- 标签结果：`brpc` 69 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 4 项、`redis` 9 项；MySQL、Elasticsearch/IK、临时 Redis 与头像文件服务发现集成均由脚本强制实测
- 阶段结论：模拟短信与手机号控制权凭证、注册、B1 登录复用、可信换绑、MySQL 唯一性和 ES 尽力同步闭环通过正式 Linux 门槛；真实短信 SDK、网关路由和 Qt 接入仍在范围外
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

## 最近完成任务：消息转发服务（1B + 2B）

目标：在已验收的用户资料、Etcd/Channel、ODB/MySQL 和服务骨架基础上，实现已确认的 1B + 2B 课程最小消息转发闭环：信任网关注入用户 ID，不做成员授权；AMQP-CPP 本地 `publish()` 返回 true 即 RPC 成功，不等待 Publisher Confirm。本轮不实现 RabbitMQ consumer、消息存储、网关或 Qt。

当前推进状态：

- [x] 读取老师消息转发服务、网关发送消息路由及 RabbitMQ 发布调用链
- [x] 对照当前协议与公共组件，列出已有能力、缺口和跨服务失败边界
- [x] 输出 `docs/message-transmit-service.md`，登记课程事实、失败语义与两项选择
- [x] 用户确认 `1B + 2B`，创建 `feature/message-transmit`，冻结新增 9 项，正式目标 CTest 173/173
- [x] 为已完成的用户注册/登录/资料/头像/手机号闭环登记对应 Qt 接入任务，待网关逐路由开放后实施
- [x] 实现 ODB 会话成员表、查询故障分型与生产仓储适配器
- [x] 实现可替换 `MessagePublisher`、AMQP-CPP/libev 2B 发布器与正式服务装配
- [x] 实现用户资料 brpc 读取、转发 RPC 请求校验、完整消息和目标去重
- [x] 新增 6 项消息转发 RPC、2 项真实 MySQL 与 1 项真实 RabbitMQ 测试
- [x] 完成本地 CMake/静态计数、Bash 语法、`git diff --check` 与暂存范围门禁
- [x] 提交并推送 `feature/message-transmit@0b7130a`，确认不包含 `myrealize.md`
- [x] Ubuntu 22.04 完成 CTest 173/173，真实 RabbitMQ/MySQL 测试均未 Skip
- [x] 记录验收结果；验收记录提交后核对提交关系并 fast-forward 合并到 `master`

### 2026-08-13 - Codex - 消息转发服务课程调用链核对

- 权威来源：老师固定提交 `0238559` 的 `TransmiteServiceImpl::GetTransmitTarget`、`GatewayServer::NewMessage`、RabbitMQ/会话成员封装及消息存储消费入口
- 课程顺序：网关 Session 覆盖可信用户 ID → 用户服务补发送者 → 查询会话成员 → 生成完整消息 → RabbitMQ 本地 publish → 返回消息与成员列表 → 网关通知在线目标
- 课程风险：不校验发送者会话成员关系，成员查询故障折叠为空列表，消息正文缺少业务校验，进程内 UUID 不能证明跨实例唯一，MQ 无 Publisher Confirm，消费者回调返回后无条件 ACK
- 当前能力：协议、用户资料、Etcd/Channel、ODB 工厂和服务骨架已验收；会话成员仓储、RabbitMQ 抽象/CMake、转发服务与业务测试均不存在
- 待用户确认：1A 服务内强制成员校验或 1B 课程最小行为；2A Broker Confirm 后成功或 2B 本地 publish 后成功
- 范围外：RabbitMQ consumer、消息存储业务、网关 HTTP/WebSocket、Qt 和真实端到端联调
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-13 - 用户/Codex - 1B + 2B 选择与测试冻结

- 分支：从 `master@048cdc7` 创建 `feature/message-transmit`
- 1B：保持课程最小身份边界，转发服务信任网关注入的 `user_id`，不额外验证发送者是否属于目标会话；该越权风险明确保留，不声称已完成成员授权
- 2B：保持课程本地发布语义，AMQP-CPP `publish()` 本地接受后即返回成功，不启用 Publisher Confirm；成功不表示 Broker 已确认或消息已持久化
- 仍保留的工程修正：请求正文校验、MySQL 查询故障分型、可替换依赖、测试可注入 ID/时钟，以及目标列表去重
- 测试冻结：新增 1 项真实 RabbitMQ 投递、6 项消息转发 RPC、2 项真实 MySQL；正式目标 CTest 173/173
- 范围外：成员授权、Publisher Confirm、RabbitMQ consumer、消息存储、网关、Qt、Outbox 与消费幂等
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-13 - Codex - 1B + 2B 消息转发实现与本地门禁

- 实现节点：`feature/message-transmit@0b7130a`，已推送至 Gitee 同名分支
- 会话成员：在 ODB 映射中新增 `chat_session_member`，查询明确区分空列表与存储故障，并提供现有数据库建表脚本
- RabbitMQ：新增可替换发布接口与 AMQP-CPP/libev 实现；brpc 线程只排队，实际 `publish()` 串行到独立事件线程，返回值仍是 2B 本地接受语义
- 转发服务：通过用户服务补全发送者，由服务端生成消息 ID/时间，校验正文、查询并去重成员、发布完整 `MessageInfo`；按 1B 不检查发送者成员资格
- 测试：静态计数为 172 项 GTest + 1 项 bootstrap，目标 CTest 173/173；6 项转发测试全部经过真实 brpc Server/Channel，另有 2 项 MySQL 和 1 项 RabbitMQ
- 本地门禁：CMake 基础配置成功，Bash `-n`、静态计数和 `git diff --check` 通过；Windows 链接仍受已知中文工作区静态库路径乱码限制，完整 brpc/ODB/RabbitMQ 以 Ubuntu 22.04 为准
- Linux 环境预检：RabbitMQ 4.3.4 已启动并通过 ping，AMQP-CPP 为 4.3.27；课程参考版本 3.9.13 与服务器实际版本的差异已登记，完整 CTest 173/173 仍待执行
- 首次 Linux 验收为 172/173；唯一失败由 RabbitMQ 4.3.4 默认禁止 `transient_nonexcl_queues` 引起，生产发布器和集成测试按固定共享队列语义改为 durable 后已复验通过
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-14 - 用户/Codex - 1B + 2B 消息转发 Linux 验收

- 验收分支：`feature/message-transmit@45e8fa0`，实现节点为 `0b7130a`，RabbitMQ 4.3 兼容修复节点为 `45e8fa0`
- 验证命令：设置 `IM_ES_HOST`、`IM_MYSQL_*` 与 `IM_RABBITMQ_URI`，刷新 `sudo` 凭据后执行 `IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验收结果：CTest 173/173，0 失败，总耗时 38.26 秒，退出码 0
- 标签结果：`brpc` 75 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 6 项、`rabbitmq` 1 项、`redis` 9 项；真实 MySQL 会话成员与真实 RabbitMQ 投递均由脚本强制实测
- 修复闭环：首轮 172/173 暴露 RabbitMQ 4.3.4 禁止非持久非独占命名队列，固定共享队列改为 durable 后复验全通过，未打开 Broker 弃用兼容开关
- 阶段结论：1B 信任网关注入身份、2B 本地 publish 成功语义、完整消息组织、成员去重、ODB 查询故障分型与 RabbitMQ 投递通过正式 Linux 门槛；成员授权、Publisher Confirm、消费者、消息存储、网关和 Qt 仍在范围外
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

## 最近完成任务：消息存储服务（1B + 2B）

目标：按已确认的 1B 无条件 ACK 与 2B 暂不做成员授权，实现 RabbitMQ 消费、消息落库/索引/文件依赖、最近消息、历史消息和关键字搜索闭环；网关、Qt 与 `improve.md` 中的 1A + 2A 仍不提前实施。

当前推进状态：

- [x] 读取老师消息存储服务、RabbitMQ 消费与三条查询 RPC 调用链
- [x] 对照当前协议和公共组件，列出已有能力、缺口、ACK/失败补偿与跨存储一致性边界
- [x] 输出精简课程核对说明，登记实现选择与首个可验收测试范围
- [x] 用户已确认 1B + 2B；创建 `feature/message-storage` 并冻结新增 19 项，正式目标 CTest 192/192
- [x] 实现 ODB/MySQL 消息实体、稳定查询、重复与存储故障分型
- [x] 实现 Elasticsearch 文字消息索引、文件/用户 brpc 生产适配器和三条查询 RPC
- [x] 实现 RabbitMQ 1B 消费器、四类消息持久化处理器与正式服务装配
- [x] 补齐 19 项成功、失败、边界和真实依赖测试，并更新 Linux 数量门禁
- [x] 完成测试静态计数、C++ 语法抽查与 `git diff --check`
- [x] 提交并推送功能分支，在 Ubuntu 22.04 完成 CTest 192/192 且真实依赖测试不得 Skip
- [x] 记录 Linux 结果，核对提交关系并 fast-forward 合并到 `master@32e9620`

### 2026-08-14 - Codex - 消息存储服务课程调用链核对

- 权威来源：老师固定提交 `0238559` 的消息服务、RabbitMQ、ODB/MySQL、Elasticsearch、网关查询路由与好友服务内部调用
- 课程事实：消费者业务回调返回后无条件 ACK；文本先写 ES、附件先写文件服务，最后写 MySQL；三条查询没有会话成员授权，部分存储故障会折叠成成功空列表
- 当前能力：消息协议、完整 `MessageInfo` 发布、ODB 工厂、会话成员、用户/文件服务和 ES 客户端均已验收；尚无消费者、消息实体/仓储、消息索引和消息存储服务装配
- 对照建议：以 MySQL 为权威、处理结果驱动 ACK、完整幂等与成员授权均已识别，但不替换课程基线，后续转入 `improve.md`
- 用户已确认：当前采用 1B 课程无条件 ACK + 2B 信任网关且不做成员授权
- 测试状态：只登记成功、失败、重投、重复、依赖故障和三条查询范围；未创建分支，未冻结新增测试数或 Linux 目标
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-14 - 用户/Codex - 消息存储 1B + 2B 选择

- 1B：保持课程 `void` 消费回调，业务回调返回后无条件 ACK；解析、ES、文件或 MySQL 失败不重投，丢消息风险明确保留
- 2B：保持课程最小查询边界，消息存储服务忽略 `user_id/session_id` 且不校验会话成员；依赖网关作为公网可信入口，内部直连越权风险明确保留
- 工程修正：请求与消息正文校验、存储故障分型、稳定排序、严格用户/文件批量补全、可替换依赖和真实集成测试仍纳入当前实现
- 延期改进：1A 处理结果驱动 ACK、受限重试/死信、完整幂等与 2A 查询成员授权已写入 `improve.md`，待项目主体基本结束后另建分支实施
- 当前状态：选择记录已先提交到 `master@ee8633c`；实现分支与测试冻结见下一条记录
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-14 - 用户/Codex - 阶段六分支与测试冻结

- 分支：从 `master@ee8633c` 创建 `feature/message-storage`
- 冻结新增 19 项：消息持久化/三条 RPC/生产适配器 11 项、ODB/MySQL 消息表 3 项、Elasticsearch 消息索引 3 项、RabbitMQ 1B 消费确认 2 项
- 正式目标：CTest 192/192；`brpc` 86 项、`odb` 9 项、`es` 7 项、`rabbitmq` 3 项，其他已验收标签不得回退
- 1B 门禁：真实 RabbitMQ 必须证明正常回调和抛异常回调最终都被 ACK；不得加入 nack、重投或 DLX
- 2B 门禁：三条查询在缺少或伪造身份字段时仍按会话 ID 执行；测试必须明确记录该越权边界，不得伪装成授权完成
- 范围外：网关、Qt、好友服务、`cur_time` 分页、Publisher Confirm/Outbox、文件垃圾回收及 `improve.md` 中的 1A + 2A
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-14 - Codex - 消息存储 1B + 2B 实现与本地门禁

- 数据层：新增 ODB `message` 实体、按会话/时间/消息 ID 的稳定最近与历史查询；新增 ES 五字段文字索引，并把合法空结果与索引故障分开
- 写入链：RabbitMQ 消费字节严格解析 `MessageInfo`；文字按课程顺序先 ES 后 MySQL，附件先文件服务后 MySQL；全部失败由处理器隔离返回，再由 1B 消费器 ACK
- 查询链：三条 RPC 严格补全全部用户和附件后才返回；最近与历史保持稳定顺序，`cur_time` 与身份字段按 2B 明确忽略
- 正式装配：接入 MySQL、Elasticsearch、Etcd 用户/文件服务发现、RabbitMQ 消费器与 brpc 消息存储服务；未提交真实密码、Broker URI 或其他密钥
- 测试：新增 19 项，静态统计为 191 项 GTest + 1 项 bootstrap；目标标签为 `brpc` 86、`odb` 9、`es` 7、`rabbitmq` 3
- 本地门禁：`git diff --check` 通过；消息实体已用 C++17 `g++ -fsyntax-only` 抽查；Windows 缺少 CMake、Bash 与正式依赖，完整干净构建和 192/192 只在 Ubuntu 22.04 验收
- 保留边界：无 nack/重投/DLX、无成员授权、无 `cur_time` 分页；1A + 2A 只保留在 `improve.md`
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-14 - 用户/Codex - 消息存储 Linux 验收与快进合并

- 验收节点：`feature/message-storage@32e9620`，实现提交为 `15773b2`，首轮 Linux 编译仅补充测试所需的 `user.pb.h` 直接包含
- 验证命令：设置 `IM_ES_HOST`、`IM_MYSQL_*`、`IM_RABBITMQ_URI`，刷新 `sudo` 凭据后执行 `IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 正式结果：CTest 192/192，0 失败，总耗时 46.77 秒，退出码 0
- 标签结果：`brpc` 86 项、`config` 8 项、`es` 7 项、`etcd` 3 项、`odb` 9 项、`rabbitmq` 3 项、`redis` 9 项；真实 MySQL/ES 与 RabbitMQ 投递、消费均实际执行
- 环境排错：一次 178/192 由当前 Shell 中错误的 `IM_MYSQL_PSWD` 导致全部真实 MySQL 用例拒绝连接；重设测试账号密码并刷新 `sudo` 凭据后全量通过，不属于代码或 schema 缺陷
- 合并关系：`master@ee8633c` 与 `origin/master` 一致且均为 `feature/message-storage` 祖先，已执行 `git merge --ff-only feature/message-storage` 到 `master@32e9620`
- 阶段结论：课程 1B 无条件 ACK、2B 无成员授权、四类消息持久化、三条查询和真实依赖闭环；可靠消费、完整幂等与查询授权继续保留在 `improve.md`
- 保留文件：`myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：网关服务实现（1A + 2A）

目标：在课程调用链核对与用户确认的 1A + 2A 语义上，实现 28 条 HTTP 路由、Redis Session 可信身份覆盖、六服务 brpc 转发、单连接代际所有权和五类 WebSocket 通知；本阶段不实现 Qt 页面或 Docker。

当前推进状态：

- [x] 读取老师网关入口、28 条 HTTP 路由、Session 身份覆盖和服务发现链路
- [x] 核对登录连接、离线清理、消息/好友五类 WebSocket 通知与失败边界
- [x] 对照当前 `proto/`、Redis Session、Etcd/Channel 与六个已验收业务服务
- [x] 输出 `docs/gateway-service.md`，只登记课程事实、当前差距和待确认语义
- [x] 用户确认 1A 单连接代际所有权与 2A HTTP 200 + Protobuf 错误；2B 已写入 `improve.md`
- [x] 从 `master@6e98a7d` 创建 `feature/gateway-service`，冻结新增 24 项，正式目标 CTest 240/240
- [x] 接入 canonical 网关鉴权协议、cpp-httplib 0.16.0 与 websocketpp 0.8.2 固定依赖
- [x] 实现 28 条 HTTP 路由、Session 三态、可信身份覆盖、有界 brpc 与 2A 错误响应
- [x] 实现 1A WebSocket 单连接代际所有权、鉴权回包、关闭清理与五类通知
- [x] 新增 3 项协议、9 项 HTTP、7 项 WebSocket、5 项通知/真实传输测试
- [x] 完成本地门禁，提交并推送功能分支，在 Ubuntu 22.04 完成 CTest 240/240
- [x] 记录 Linux 结果，核对提交关系并 fast-forward 合并到 `master`

本任务不接真实短信/语音 SDK，不实现 Qt 页面、Docker 部署、好友 1A + 2A、可靠消费/Outbox 或 Session TTL 心跳续约。

### 2026-08-18 - Codex - 网关服务课程调用链核对

- 权威来源：老师固定提交 `0238559` 的网关入口、28 条 HTTP 路由、连接管理、Redis/Channel 封装、服务端/Qt 网关协议与 Qt `NetClient`
- 课程事实：5 条认证前公开路由直接转发，23 条保护路由以 Redis Session 覆盖可信 `user_id`；六个业务服务由 Etcd/Channel 发现并经同步 brpc 调用
- WebSocket：课程首帧鉴权没有显式状态机或成功回包，60 秒 ping 不检查 pong；断线删除 Session/Status，五类通知只对当前有连接的目标尽力发送
- 关键风险：课程连接表用 `insert` 导致同用户后连不覆盖且关闭时可误删先连状态；本地错误丢 `request_id`、Content-Type 拼写错误、RPC 无限超时，通知补充失败可能污染已成功业务响应
- 当前能力：六个业务服务、Session/Status、Etcd/Channel、五类通知协议和 Qt 协议生成入口均已验收；网关服务、canonical 鉴权协议、HTTP/WS 依赖、连接注册表与 Qt 网络层尚不存在
- 建议共同基线：23 条路由强制身份覆盖、Session 三态、有界 RPC、完整业务响应、通知失败不回滚、鉴权回包、可控线程退出和敏感日志约束
- 待用户确认：1A 单连接代际所有权或 1B 同 Session 多连接；2A HTTP 200 + Protobuf 业务错误或 2B HTTP 状态码 + Protobuf 错误正文
- 保留文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-08-25 - 用户/Codex - 网关 Linux 正式验收与收尾

- 验收节点：`feature/gateway-service@028103c`；核心实现提交为 `7930970`，`028103c` 仅修正网关 fake RPC 测试的 `brpc` 标签和正式门禁计数
- 验证命令：准备正确的 `IM_ES_HOST`、`IM_MYSQL_*`、`IM_RABBITMQ_URI` 并刷新 `sudo` 凭据后，执行 `IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 正式结果：CTest 240/240，0 失败，总耗时 95.96 秒，退出码 0
- 标签结果：`brpc` 104 项、`config` 8 项、`es` 9 项、`etcd` 3 项、`gateway` 21 项、`odb` 13 项、`rabbitmq` 3 项、`redis` 9 项
- 依赖结论：brpc 1.16.0、Etcd、ODB/MySQL、Elasticsearch、Redis、RabbitMQ/AMQP-CPP、cpp-httplib 0.16.0 与 websocketpp 0.8.2 均通过正式脚本检查和完整回归
- 门禁修正：首轮完整构建发现实际 `brpc` 标签为 104 而脚本预期 125；21 项网关测试使用 fake RPC，不是 brpc 集成测试，因此改为独立 `gateway` 标签，未减少测试总数
- 阶段结论：28 条 HTTP 路由、Session 三态与可信身份覆盖、六服务发现/有界 RPC、1A 单连接代际所有权、2A Protobuf 业务错误和五类 WebSocket 通知已形成服务器闭环
- 下一唯一任务：只读核对 Qt 首个最小纵向闭环，范围为用户名登录、WebSocket 鉴权与个人资料；确认后再创建 Qt 功能分支
- 保留文件：用户误触的 `http_processor.cpp` 尾随空格已恢复，`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-08-18 - 用户/Codex - 网关 1A + 2A 选择与测试冻结

- 分支：从 `master@6e98a7d` 创建 `feature/gateway-service`
- 1A：一个用户只保留一个当前 WebSocket；新连接原子替换旧连接，旧连接关闭不得清理新所有者的 Session/Status，当前连接关闭仍按课程语义注销
- 2A：能够生成对应 Protobuf 响应时统一返回 HTTP 200，以 `success=false + errmsg` 表达网关或业务错误，并保留可解析时的 `request_id`
- 共同修正：23 条保护路由覆盖可信身份、Session 三态、有界 RPC、正确 Content-Type、完整业务响应、通知失败不回滚、鉴权回包和可控线程退出
- 测试冻结：新增 3 项网关协议、9 项 HTTP 路由/鉴权/RPC、7 项 WebSocket 所有权/鉴权/关闭、5 项通知与真实传输集成；正式目标 CTest 240/240
- 延期项：2B HTTP 4xx/5xx + Protobuf 错误正文写入 `improve.md`；Session TTL/心跳续约、可靠通知、Qt 页面和 Docker 仍不在本分支
- 保留文件：`myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：好友管理服务实现（1B + 2B）

目标：在已完成课程调用链核对和 192/192 稳定基线之上，实现好友列表/搜索、申请/处理/删除、单聊与群聊会话、成员和最近消息组合的 9 个 RPC；采用课程最小的 1B 多事务顺序与 2B 网关信任，不提前编码网关或 Qt。

当前推进状态：

- [x] 读取老师好友服务、网关路由和相关内部 RPC 调用链
- [x] 对照当前协议、ODB/MySQL、Elasticsearch、用户服务与消息存储能力
- [x] 输出 `docs/friend-service.md`，登记课程事实、当前缺口、并发/幂等/授权边界和首个测试范围
- [x] 用户确认 1B：保留课程多事务顺序与非幂等边界；2B：信任网关身份且不强制成员授权
- [x] 将完整 1A 原子/幂等事务与 2A 资源授权方案登记到 `improve.md`
- [x] 创建 `feature/friend-service`，冻结新增 24 项，正式目标 CTest 216/216
- [x] 实现好友仓储、ES 搜索分型、用户/最近消息适配器和 9 个 RPC
- [x] 新增 16 项 RPC、4 项真实 MySQL/ODB、2 项 ES、2 项生产适配器测试
- [x] 完成 24 项测试静态计数、敏感信息扫描、`git diff --check`、精确提交并推送 `feature/friend-service@7d974bc`
- [x] Ubuntu 22.04 完成 CTest 216/216，真实依赖测试无意外 Skip
- [x] 记录验收结果并 fast-forward 合并到 `master@88f592f`

2026-08-17 只读核对记录：课程 9 个好友 RPC、网关 Session 身份覆盖与 WebSocket 通知、关系/申请/会话/成员 ODB 表，以及用户服务、ES 搜索和消息存储最近消息依赖均已对照。好友服务本身不直接依赖 RabbitMQ。

2026-08-17 语义冻结记录：用户选择 1B + 2B，允许课程多事务产生部分成功，不把重复删除升级为幂等成功；好友服务信任网关注入身份，不强制会话成员授权，不自动修正群创建者/成员列表。事件 ID 闭环、故障分型、唯一约束、稳定输出和最近消息降级仍作为共同工程修正；1A + 2A 已转入 `improve.md`。

2026-08-17 实现交接：`feature/friend-service@7d974bc` 已提交并推送；新增关系/申请/会话 ODB 映射与 1B 分步仓储、ES 用户搜索三态、用户/最近消息 brpc 适配器、9 个好友 RPC、服务装配和建表脚本。新增测试静态计数为 24（RPC 16、生产适配器 2、ODB/MySQL 4、ES 2），正式目标 CTest 216/216。本机缺少 CMake、brpc、ODB、MySQL/ES 正式工具链，未执行编译，不能把静态检查写成 Linux 通过；`myrealize.md` 未读取、未修改、未暂存、未提交。

### 2026-08-17 - 用户/Codex - 1B + 2B 好友管理服务 Linux 验收

- 验收节点：`feature/friend-service@88ce917`；核心实现提交 `7d974bc`，验收门禁修复提交 `88ce917`
- 首次干净构建已完成 164 个构建步骤并注册 216 项测试，但旧脚本仍期待消息存储基线 192，因数量门禁退出；这不是编译或业务测试失败
- 修复：把正式门禁更新为 CTest 216、`brpc` 104、`odb` 13、`es` 9，并新增好友闭环 24 项独立计数；Redis 9 与 RabbitMQ 3 保持不变
- 正式结果：Ubuntu 22.04 CTest 216/216，0 失败，总耗时 67.17 秒，验收脚本退出码 0
- 标签结果：`brpc` 104 项、`config` 8 项、`es` 9 项、`etcd` 3 项、`odb` 13 项、`rabbitmq` 3 项、`redis` 9 项
- 强制实测：真实 ODB/MySQL 好友表、Elasticsearch 用户搜索分型、用户/最近消息 brpc 适配器，以及既有 RabbitMQ/Redis/Etcd 回归均实际执行
- 阶段结论：课程 1B 多事务与 2B 网关信任边界已按选择闭环；1A 原子/幂等与 2A 资源授权继续保留在 `improve.md`
- 合并关系：`master@efb9f59` 与 `origin/master` 一致且均为功能分支祖先；验收记录提交后已 fast-forward 合并并推送到 `master@88f592f`
- 下一唯一任务：网关服务课程调用链只读核对；不提前编码网关、Qt 或 Docker
- 保留文件：`myrealize.md` 未读取、未修改、未暂存、未提交

## 最近完成任务：用户头像查询与修改（1A + 2A）

目标：在已验收的资料元数据链路与文件存储服务基础上，实现 `SetUserAvatar`、单个/批量资料头像补全、文件服务发现与失败响应路径；采用 1A 非空且最多 2 MiB、2A 暂不删除旧文件的语义，不提前编码手机号、短信、网关或 Qt。

当前推进状态：

- [x] 读取老师固定提交 `0238559` 的头像上传、文件下载与用户表 `avatar_id` 调用链
- [x] 对照当前文件服务 RPC、Etcd/Channel、用户资料 DTO、ODB 与 ES 覆盖写入接口
- [x] 输出 `docs/user-avatar.md`，登记文件大小、空头像、跨服务故障与旧头像清理边界
- [x] 用户确认 1A：空头像非法、合法范围 1 字节到 2 MiB；2A：本阶段不扩展删除 RPC
- [x] 创建 `feature/user-avatar`，冻结新增 8 项测试，正式目标为 CTest 148/148、相关门禁 36 项
- [x] 实现头像文件访问抽象、Etcd/Channel 生产适配器、字段级 ODB 更新、三个头像相关 RPC 路径与 ES 尽力同步
- [x] 新增 5 项头像 RPC、1 项真实 MySQL 并发和 2 项真实文件服务发现/适配器测试
- [x] 完成 C++17 内存仓储语法、测试静态计数（148/36/5）、`git diff --check` 与 CMake/脚本改动审查
- [x] 精确暂存、提交并推送 `feature/user-avatar@4532ddb`，确认未包含 `myrealize.md`
- [x] Ubuntu 22.04 完成 CTest 148/148，真实 MySQL/ES/Redis/Etcd 文件服务测试未 Skip
- [x] 记录验收结果；本记录提交后 fast-forward 合并到 `master`

### 2026-08-12 - 用户/Codex - 1A + 2A 用户头像 Linux 验收

- 分支与验收节点：`feature/user-avatar@46cb5c4`，实现提交 `4532ddb`
- 验证结果：Ubuntu 22.04 CTest 148/148，0 失败，总耗时 31.26 秒，验收脚本退出码 0
- 标签结果：`brpc` 57 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 4 项、`redis` 5 项
- 强制实测：ODB/MySQL 真实头像字段并发、Elasticsearch 7.17.21/IK、临时 Redis、Etcd/Channel 与真实头像文件服务发现均实际执行
- 阶段结论：1A 非空且最大 2 MiB、2A 暂缓删除、严格头像补全与批量去重调用闭环；下一唯一任务切换为手机号链路课程只读核对
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

## 最近完成任务：用户资料查询与修改（1A + 2A）

目标：在已验收的注册、索引同步与 B1 登录基础上，实现 `GetUserInfo`、`GetMultiUserInfo`、`SetUserNickname` 和 `SetUserDescription`。批量查询采用 1A 严格全命中，资料修改采用 2A MySQL 权威且 ES 尽力同步；不提前接头像、手机号、网关或 Qt。

当前推进状态：

- [x] 读取老师固定提交 `0238559` 的用户服务、MySQL 封装与网关资料路由
- [x] 对照当前 `user.proto`、`UserRepository`、ODB 用户表、ES 写入接口与文件服务边界
- [x] 输出 `docs/user-profile.md`，登记身份边界、批量查询、字段级更新和一致性风险
- [x] 用户确认 1A：去重后任意用户缺失则整批失败；2A：MySQL 成功即 RPC 成功，ES 失败留待补偿
- [x] 创建 `feature/user-profile`，冻结范围为四个资料 RPC，正式目标为 CTest 140/140、相关门禁 28 项、Redis 5 项
- [x] 实现资料 DTO、参数化批查、ODB 乐观并发更新、四个 RPC 与 ES 尽力同步
- [x] 新增 5 项资料 RPC 和 2 项真实 MySQL 持久化/并发测试
- [x] 完成 Windows C++17 核心语法、Bash 语法、测试静态计数和 `git diff --check` 门禁
- [x] 精确暂存本任务 18 个文件并确认未包含 `myrealize.md`
- [x] 提交并推送 `feature/user-profile@8339504`
- [x] Ubuntu 22.04 完成 CTest 140/140，真实 MySQL/ES 测试未 Skip
- [x] 记录验收结果；本记录提交后执行 fast-forward 合并到 `master`

### 2026-08-11 - 用户/Codex - 用户资料首轮 Linux 验收与测试修复

- 首轮结果：CTest 139/140，唯一失败为 `UserProfileRpcTest.UpdatesUtf8DescriptionAndRejectsInvalidBoundaries`，其余 ODB/MySQL 并发更新、资料 RPC、ES 与 Redis 回归通过
- 根因：测试把截断字节 `0xC3` 写入 Protobuf `string` 后要求真实 brpc 传输成功，但协议层要求 `string` 是合法 UTF-8，消息会在进入服务前被序列化边界拒绝
- 修复：真实 RPC 测试保留中文成功与 65 码点超长失败；服务内部继续保留 UTF-8 结构防御校验
- 复验结果：修复后单项 1/1 通过；完整 CTest 140/140、0 失败、总耗时 26.95 秒、脚本退出码 0

### 2026-08-12 - 用户/Codex - 1A + 2A 用户资料元数据 Linux 验收

- 分支与验收提交：`feature/user-profile@8339504`，实现提交 `ad265c1`，UTF-8 测试修复 `8339504`
- 验证结果：Ubuntu 22.04 CTest 140/140，0 失败，总耗时 26.95 秒，验收脚本退出码 0
- 标签结果：`brpc` 49 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 4 项、`redis` 5 项
- 强制实测：ODB/MySQL 真实注册、登录、资料持久化与乐观并发，Elasticsearch 7.17.21/IK 用户索引同步，以及临时 Redis B1 会话状态均实际执行
- 阶段结论：1A 严格批量查询、2A MySQL 权威修改、ES 尽力同步和 UTF-8/并发边界闭环；下一唯一任务切换为用户头像链路课程只读核对
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-11 - Codex - 用户资料查询与修改课程核对

- 权威来源：老师固定提交 `0238559` 的 `user_server.hpp`、`data_mysql.hpp` 与网关资料路由
- 当前建议范围：单个/批量资料元数据查询、昵称修改、签名修改；头像和手机号继续拆分
- 安全边界：公网客户端提供 Session，网关解析并覆盖可信 `user_id`；内部用户服务不信任客户端自报身份
- 实现修正：批量 ID 先校验去重且不拼接 SQL；昵称/签名采用字段级更新避免并发丢失；昵称唯一索引处理最终竞态
- 一致性建议：继续以 MySQL 为权威，ES 失败记录待补偿；Outbox 留待项目后期
- 待用户确认：批量缺失用严格全失败还是部分结果；ES 故障是否继续采用 A
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-11 - Codex - 1A + 2A 用户资料元数据实现

- 分支与基线：`feature/user-profile`，基于 `master@a8dea1f`
- 业务链路：可信 `user_id` 单查；批量 ID 校验、去重和严格全命中；昵称唯一修改；UTF-8 签名边界；MySQL 成功后 ES 覆盖写入
- 并发处理：ODB 用户实体增加乐观版本列；冲突后重新读取最新行并重试目标字段，避免昵称与签名并发修改互相覆盖
- 失败语义：用户缺失、存储故障和昵称唯一冲突分别返回；ES 失败只记录待补偿日志，RPC 保持 MySQL 权威成功
- 测试冻结：新增 5 项真实 brpc 资料测试与 2 项真实 MySQL 测试；正式目标 CTest 140/140、相关门禁 28 项、Redis 标签 5 项
- 本地门禁：核心 C++17 语法、`bash -n` 与 `git diff --check` 已通过；ODB 代码生成和真实依赖留待 Ubuntu
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

## 最近完成任务：用户登录与 Redis Session/Status 接线（B1 + A）

目标：按用户确认的 B1 + A 实现用户名登录。MySQL 读取 PBKDF2 表示，Redis `SET NX` 原子抢占在线状态并保存 Session；写 Session 失败时补偿删除 Status。本轮不加 TTL，不提前接网关鉴权、短信 DMS、好友搜索或 Qt。

当前推进状态：

- [x] 读取老师固定提交 `0238559` 的 `UserLogin`、Redis 封装、网关转发与 WebSocket 清理链路
- [x] 对照现有 PBKDF2、`UserRepository`、`SessionStore`、`OnlineStatusStore` 与正式用户服务接线
- [x] 输出 `docs/user-service-login.md`，登记明文密码、Redis 故障、并发双登录与无 TTL 残留风险
- [x] 用户确认 B1 原子抢占与 A 无 TTL；TTL + 心跳续约登记为项目闭环后优化
- [x] 创建 `feature/user-login` 并冻结正式目标为 CTest 133/133、Redis 5 项、相关门禁 21 项
- [x] 实现认证查询、PBKDF2 登录、Redis B1 抢占、Session 写入与失败补偿
- [x] 增加登录 RPC、真实 MySQL 与 Redis 并发抢占测试
- [x] 完成本地 C++17 语法、Bash 语法、测试计数与 `git diff --check` 门禁
- [x] 精确暂存、提交并推送 `feature/user-login@0459334`
- [x] Ubuntu 22.04 完成 CTest 133/133，真实 MySQL/ES/Redis 测试未 Skip
- [x] 记录验收结果并 fast-forward 合并到 `master`

### 2026-08-11 - 用户/Codex - B1 + A 用户登录 Linux 验收

- 分支与实现提交：`feature/user-login@0459334`
- 验证结果：Ubuntu 22.04 CTest 133/133，0 失败，总耗时 24.05 秒，脚本退出码 0
- 标签结果：`brpc` 42 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 4 项、`redis` 5 项
- 强制实测：正式脚本确认 MySQL 真实注册与登录、Elasticsearch 7.17.21/IK、Redis B1 会话状态与临时 Redis 集成均实际执行
- 语义结论：PBKDF2 登录、`SET NX` 单赢家、Session 写入失败补偿均闭环；Session/Status TTL 与网关心跳续约继续保留为项目闭环后优化
- 下一唯一任务：只读核对用户资料查询与修改链路，不提前编码头像、手机号、网关或 Qt
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-11 - Codex - 用户登录与 Redis 接线课程核对

- 权威来源：老师固定提交 `0238559` 的 `user_server.hpp`、`data_redis.hpp`、`mysql_user.hpp`、网关登录转发与 WebSocket 关闭清理
- 课程流程：昵称查用户 → 密码判断 → 在线状态检查 → 生成 Session → 写 Session/Status → 返回登录 Session ID
- 当前改进边界：使用 PBKDF2 `Verify`、禁止日志记录密码、MySQL/Redis 故障安全失败、失败写入补偿
- 待确认项：是否用 `SET NX` 解决并发双登录；TTL 与心跳续约是否留到网关阶段
- 未编码事项：未创建功能分支，未修改协议、CMake、生产代码或测试
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-11 - Codex - B1 + A 用户登录实现

- 分支与基线：`feature/user-login`，基于本地登录课程核对提交 `4afc3a6`；该提交与实现将一起推送功能分支
- 业务链路：ODB/MySQL 按昵称读取用户 ID 与 PBKDF2 表示 → `Verify` 校验 → UUID Session → Redis `SET NX` 抢占在线状态 → 保存 Session
- 故障语义：不存在与密码错误统一响应；MySQL/Redis 故障安全失败；Session 保存失败补偿删除本次 Status
- 测试冻结：新增 5 项登录 RPC、1 项真实 MySQL 登录、1 项 Redis 并发抢占；正式目标 CTest 133/133、Redis 标签 5 项、相关门禁 21 项
- 后期优化：Session/Status 当前无 TTL；项目闭环后统一实现 TTL、网关心跳续约、正常关闭立即删除与异常过期测试
- 本地门禁：核心服务、内存仓储与 Redis 适配器 C++17 语法检查通过；`bash -n`、测试静态计数和 `git diff --check` 通过，仅见第三方 spdlog/fmt 编译器警告
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

## 最近完成任务：注册后同步 Elasticsearch 用户索引（A 方案）

目标：在已验收的 ODB/MySQL 真实注册与独立 `UserIndex` 基础上，把注册成功用户写入 Elasticsearch。MySQL 是权威结果；ES 同步失败只记录待补偿日志，注册仍返回成功。本阶段不提前接入登录、短信、Redis 会话、好友查询、网关或 Qt。

用户已选择 A 作为当前小闭环：先完成尽力同步；B 的 MySQL Transactional Outbox、后台幂等重试和崩溃恢复明确保留为项目基本完成后的可靠性优化。

验收基线：Ubuntu 22.04 已完成 CTest 124/124，0 失败，总耗时 28.83 秒。当前新增 2 项索引同步语义测试，正式目标为 CTest 126/126，三个相关测试套件共 15 项，真实 MySQL 与 Elasticsearch 测试不得 Skip。

当前推进状态：

- [x] ODB/MySQL 真实注册通过 Ubuntu CTest 124/124 并 fast-forward 合并到 `master@eaec34c`
- [x] 读取老师固定提交 `0238559` 的注册后 ES 写入、`ESUser` 和 `FriendSearch` 调用链
- [x] 对照当前 `UserServiceImpl`、`UserRepository`、`UserIndex`、正式 `main` 与测试，确认最小接线缺口
- [x] 输出 `docs/user-registration-es-sync.md`，说明查询归属和三种跨系统一致性方案
- [x] 用户选择 A：MySQL 成功即注册成功；B Outbox 留作项目后期可靠性优化
- [x] 创建 `feature/user-registration-es-sync` 并实现索引写入接口、正式 ES 接线和 2 项同步语义测试
- [x] 完成本地静态门禁并推送功能分支
- [x] Ubuntu 22.04 完成 CTest 126/126，相关测试 15 项且真实 MySQL/ES 测试未 Skip
- [x] 记录验收结果并 fast-forward 合并到 `master`

### 2026-08-11 - 用户/Codex - 注册后 Elasticsearch 尽力同步 Linux 验收

- 分支与实现提交：`feature/user-registration-es-sync@2766a82`
- 验证结果：Ubuntu 22.04 CTest 126/126，0 失败，总耗时 25.34 秒，脚本退出码 0
- 标签结果：`brpc` 36 项、`config` 8 项、`es` 4 项、`etcd` 3 项、`odb` 4 项、`redis` 4 项
- 强制实测：正式脚本确认 MySQL、Elasticsearch 7.17.21/IK 与临时 Redis 集成均实际执行
- 一致性结论：A 方案闭环；MySQL 为权威结果，ES 写入失败不误报注册失败；B Transactional Outbox 保留为项目后期优化
- 下一唯一任务：只读核对用户登录与 Redis Session/Status 接线，不提前编码网关、短信或 Qt
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-10 - Codex - 注册后 Elasticsearch 尽力同步实现

- 分支与基线：`feature/user-registration-es-sync`，基于 `master/origin/master@eaec34c`
- 一致性选择：采用 A，以 MySQL 创建结果为权威；ES 写入失败记录用户 ID 与待补偿日志，注册仍返回成功
- 生产接线：新增 `UserIndexWriter` 注入边界；正式用户服务按 `es_host` 组装 `UserIndex`，启动与每次写入时幂等确保索引存在
- 测试：新增索引字段与同一 uid 写入测试、ES 失败仍保持注册成功测试；相关测试静态计数由 13 提升为 15，完整目标由 124 提升为 126
- 后期优化：B Transactional Outbox 已登记到 `docs/user-registration-es-sync.md` 与任务队列，用户搜索保留到好友服务阶段
- 本地门禁：核心注册与 ES 实现完成 C++17 `-fsyntax-only`，仅有预期 ODB pragma 警告；`git diff --check` 通过
- 后续验收：Ubuntu 22.04 已确认 CTest 126/126，真实 MySQL/ES 测试未 Skip
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-10 - 用户/Codex - ODB/MySQL 真实注册 Linux 验收

- 分支与实现提交：`feature/user-registration`，`635602a` 实现真实注册与密码哈希，`356b219` 修正相关测试套件计数
- 验证结果：Ubuntu 22.04 CTest 124/124，0 失败，总耗时 28.83 秒
- 覆盖范围：真实 brpc 注册、PBKDF2 密码安全、跨服务实例持久化、昵称唯一索引，以及既有 MySQL、Elasticsearch/IK 和 Redis 集成均通过
- 相关门禁：三个注册与密码测试套件共 13 项；正式脚本要求两项真实 MySQL 注册测试不得 Skip
- 阶段结论：ODB/MySQL 真实注册与 B1 密码存储闭环；随后已完成课程核对，并进入注册后 Elasticsearch 索引尽力同步实现
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-10 - Codex - ODB/MySQL 真实注册与 B1 密码存储实现

- 分支与基线：`feature/user-registration`，基于 `master/origin/master@315c705`
- 注册链路：格式校验 → 昵称预查询 → PBKDF2-HMAC-SHA256 → UUID → ODB/MySQL 插入；预查询和写入均保留 `storage_error`，数据库唯一索引处理并发竞态
- 密码安全：OpenSSL 600000 次迭代、16 字节随机盐、32 字节摘要、常量时间验证；`password` 列扩为 `varchar(255)`，提供精确迁移 SQL
- 正式接线：用户服务启动时按 gflags 构造 `DatabaseFactory`、`UserTable` 与 `OdbUserRepository`，不再静默使用进程内仓储
- 测试：真实注册与密码安全共 13 项，新增密码安全、存储故障、插入竞态、跨服务实例持久化与真实 MySQL 唯一索引测试
- 本地状态：密码组件与核心生产源 C++17 语法检查通过，Linux 脚本 `bash -n` 通过；默认 Windows 配置、构建与 CTest 13/13 通过
- Linux 验收：CTest 124/124，0 失败，总耗时 28.83 秒；相关测试 13 项且两项真实注册 MySQL 测试未 Skip
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-10 - Codex - 真实用户名注册课程核对

- 权威来源：老师仓库固定提交 `0238559` 的 `UserServiceImpl::UserRegister`、`UserTable`、`User`、`uuid()` 与 `user.sql`
- 课程流程：校验 → 按昵称预查询 → 生成 uid → MySQL 插入 → ES 写索引 → 响应成功
- 当前范围：本阶段只用 ODB/MySQL 替换 `InMemoryUserRepository`，ES 同步留在下一独立任务，避免制造跨系统半成功状态
- 接口缺口：现有仓储只能登记昵称，需要扩展为接收 uid/昵称/密码表示并区分 created、already_exists、storage_error
- 风险：预查询存在并发竞态，数据库唯一索引才是最终防线；老师明文密码方案需要用户明确选择是否升级为带盐慢哈希
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-09 - 用户/Codex - Redis 临时状态数据层 Linux 验收

- 环境：Ubuntu 22.04，Redis Server/CLI 6.0.16，hiredis 0.14.1，redis-plus-plus 1.3.15
- 结果：CTest 115/115，0 失败，总耗时 31.74 秒；Redis 标签 4 项全部真实执行，未 Skip
- 同时回归：brpc 25 项、config 8 项、ES 4 项、Etcd 3 项、ODB 4 项全部通过
- 修复记录：移走 `/usr/local/bin` 中遮蔽系统包的 Redis 5.0.14 旧二进制；验收脚本兼容 AWK 内置名称限制和 Ubuntu `/usr/lib/x86_64-linux-gnu` 多架构 hiredis 路径
- 结论：Redis 独立数据层闭环，下一唯一任务切换为真实用户注册的课程只读核对

### 2026-08-09 - Codex - Redis 临时状态数据层实现

- 分支与基线：`feature/user-redis`，基于 `master/origin/master@7863708`
- 生产代码：新增懒连接 `RedisClientFactory`、`SessionStore`、三态 `OnlineStatusStore` 与原子带 TTL 的 `VerificationCodeStore`
- 测试：新增 4 项真实 Redis 测试，使用进程号+纳秒唯一 Key，只精确删除自己的 Key，不使用 `FLUSHDB`
- 构建：新增默认 `OFF` 的 `IM_ENABLE_REDIS`，固定 `/opt/im-deps/redis` 共享库并与系统 hiredis 显式链接
- Linux 脚本：启动独占端口、无 RDB/AOF、64 MB `noeviction` 的临时 Redis，验证版本并在退出时精确清理
- 本地验证：Redis ON/OFF CMake 配置通过；默认 Windows 构建与 CTest 13/13 通过；用 redis-plus-plus 1.3.15 + hiredis 0.14.1 真实头文件完成 C++17 `-fsyntax-only`；脚本 `bash -n` 通过
- Linux 验收：Ubuntu CTest 115/115，Redis 4 项真实执行且全部通过
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-09 - Codex - Redis 会话与在线状态课程核对

- 分支与基线：`master/origin/master@8b070bd`；本轮只写学习与范围文档，不创建实现分支
- 权威来源：老师仓库固定提交 `0238559` 的 `data_redis.hpp`、用户服务、网关、配置和 Redis 手工测试
- 课程契约：Session=`session_id → user_id`、Status=`user_id → 空字符串`，二者无 TTL；Codes=`code_id → 验证码`，默认 TTL 5 分钟；三类均为 DB 0 String 且无前缀
- 业务位置：登录写 Session/Status，网关按 Session 鉴权并在 WebSocket 关闭时删除 Session/Status；验证码只在短期校验链路使用
- 实现边界：下一小阶段只新增独立 `common/redis/` 与 4 项真实 Redis 测试，不接登录、网关、DMS 或 Qt
- 依赖事实：课程固定 Redis 6.0.16，但没有固定 redis-plus-plus/hiredis 版本；实现前先在 Ubuntu 记录实际版本
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：用户阅读 `docs/user-service-redis.md` 并回答 2 个理解题；确认后才创建 `feature/user-redis`

### 2026-08-07 - 用户 - brpc Channel 管理模块 Linux 验收

- 结果：CTest 89/89，0 失败，总耗时 9.25 秒（brpc 标签 11 项），退出码 0
- 新增：3 项 Channel 测试（`ServiceChannel` 生命周期与 RR 轮转、`ServiceManager` 关注过滤、未知服务取空）；基线由 86 提升至 89
- 修复记录：测试补 `gtest/gtest.h` 头文件；构造初始化列表按声明顺序；修正 `return` 笔误
- 结论：brpc Channel 管理模块验收通过，阶段 2 第三项闭环

### 2026-08-07 - Codex - brpc Channel 管理学习核对

- 启动基线：`master/origin/master@a248049`（Etcd 模块闭环）
- 权威来源：老师固定提交 `0238559` 的 `common/channel.hpp`
- 老师实现：`ServiceChannel` = `_channels`（vector 轮转）+ `_hosts`（map host→channel 定位删除）+ `_index` RR 轮转；`ServiceManager` = `declared` 关注声明 + `onServiceOnline/Offline` 回调 + `choose`；`getServiceName` 取 key 最后一个 `/` 之前作为服务名
- 关键点：`baidu_std` 协议、`max_retry=3`、双结构去重定位、按需关注（未声明服务忽略上下线）
- 依赖：仅 brpc（已有）与项目 `im::logging`
- 修改范围：新增 `docs/channel-manager.md`，同步任务/路线文档；未修改协议、CMake、测试或业务代码，未创建实现代码，未安装依赖
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：用户阅读学习说明并回答理解题；通过后实现 `common/channel/` 与测试

## 课程阶段队列

完整依据和组件接入点见 [docs/course-roadmap.md](docs/course-roadmap.md)。每个条目都是独立可验收小任务，不代表一次性全部实现。

### 阶段 1：公共 Protobuf 协议

- [x] 只新增并测试 `base.proto`：`UserInfo`、`ChatSessionInfo`、`MessageType`、`MessageContent`、`MessageInfo` 和文件数据结构
- [x] 对齐并测试用户服务 RPC
- [x] 对齐并测试文件服务 RPC
- [x] 对齐并测试语音识别 RPC
- [x] 学习并对齐 `transmite` 消息转发 RPC
- [x] 学习并对齐 `message` 消息存储 RPC
- [x] 对齐并测试好友管理 RPC
- [x] 快速学习并对齐 WebSocket 通知协议
- [x] 最后整理网关 HTTP 路径、请求/响应正文和 WebSocket 通知协议（`master@4248456`）
- [x] 建立 Qt 可复用的公共协议生成入口，保持客户端与内部 RPC 边界（`master@678a1ad`）

验收：每次只改一组协议；C++ 生成成功；正常、截断、字段存在性和 oneof 边界测试通过；Linux 干净构建通过。

### 阶段 2：公共模块与统一服务框架

- [x] UUID/ID 生成模块（`master@a7e325f`，CTest 83/83）
- [x] Etcd 客户端、服务注册、发现和上下线处理（`master@a248049`，CTest 86/86）
- [x] brpc Channel 管理及服务节点生命周期（CTest 89/89）
- [x] 固化“gflags → 依赖构造 → brpc Server → Etcd 注册 → 优雅退出”服务骨架（`master@667ed71`，CTest 93/93）

验收：只建立第一个正式服务需要的通用框架；其他数据组件留到实际使用它的服务阶段。

### 阶段 3：低依赖服务

- [x] 可替换语音识别模拟服务：成功、外部失败、超时和非法音频（`master@114e32b`，CTest 98/98）
- [x] 文件存储服务：上传、下载、缺失文件、空文件和大小边界（`master@4ebeac3`，CTest 103/103）
- [ ] 外部 ASR 真实 SDK 放在核心聊天链路稳定之后

### 阶段 4：正式用户管理服务

- [x] 独立验证 ODB 编译链路、MySQL 连接池和用户实体（CTest 107/107）
  - [x] 只读核对老师 user.hxx 实体、mysql.hpp 连接池工厂、mysql_user.hpp 仓储与 conf 的 mysql_* 参数
  - [x] 输出 `docs/user-service-data.md` 学习说明
  - [x] 用户阅读学习说明并回答理解题
  - 问题 1（nullable 字段与判空 getter）：不同创建方式下部分字段可能为空，必要字段不可空；解引用前必须判空
  - 问题 2（事务 + 异常隔离）：调用方只关注请求是否成功，ODB 异常不漏出仓储
- [x] 在功能分支实现 `common/odb/` 与测试并完成静态核对
- [x] Ubuntu 正式验收（安装 ODB/MySQL 依赖后）并 fast-forward 合并
- [x] 独立验证 Elasticsearch 客户端与用户索引（CTest 111/111，合并节点 `8bef145`）
  - [x] 只读核对老师 data_es.hpp、icsearch.hpp、conf 的 es_host 参数与 make_es_object 接线
  - [x] 输出 `docs/user-service-es.md` 学习说明
  - [ ] 用户阅读学习说明并回答理解题
  - 问题 1（uid 作为文档 ID 与覆盖语义）：
  - 问题 2（keyword 字段 `.keyword` 子字段不存在与查询修正）：
- [x] 在功能分支实现 `common/es/` 与测试并完成静态核对
- [x] Ubuntu 正式验收（安装 elasticlient/cpr/jsoncpp 与 ES+IK 后，CTest 111/111）
- [x] 推送验收记录并 fast-forward 合并到 `master@8bef145`
- [x] 独立验证 Redis 会话、在线状态和验证码 TTL（CTest 115/115）
  - [x] 只读核对老师 Redis 工厂、Session、Status、Codes、配置与业务调用点
  - [x] 输出 `docs/user-service-redis.md` 并登记最小范围、4 项测试和 Linux 原则
  - [x] 用户阅读学习说明并回答 2 个理解题
  - [x] 创建 `feature/user-redis`
  - [x] 实现 `common/redis/`、CMake 与 4 项测试
  - [x] Ubuntu 真实 Redis 验收（CTest 115/115，Redis 4 项）并 fast-forward 合并
- [x] 用 MySQL/ODB 仓储替换 `InMemoryUserRepository`，完成真实注册（CTest 124/124）
- [x] 注册成功后按 A 方案尽力同步 Elasticsearch 用户索引（CTest 126/126；用户搜索留到好友服务阶段）
- [ ] 项目基本完成后实现 Transactional Outbox、后台幂等重试与索引重建监控
- [x] 用户名登录与 Redis Session/Status（B1 + A；CTest 133/133）
- [ ] 项目基本完成后为 Session/Status 增加 TTL、网关心跳续约与异常过期测试
- [x] 短信 DMS 模拟实现和网关鉴权所需接口
- [x] 用户资料、头像和手机号业务
- [x] 为完成的用户闭环登记对应 Qt 登录/资料接入任务（待阶段 8 网关逐路由开放后实施）

### 阶段 5：消息转发服务

- [x] 会话成员查询、发送者信息补全和完整消息构造（1B）
- [x] RabbitMQ/AMQP-CPP 发布封装（2B）
- [x] 本地发布成功/失败、依赖故障和请求边界测试；Publisher Confirm 保留为后续增强

### 阶段 6：消息存储服务

- [x] RabbitMQ 消费和 1B 无条件确认
- [x] 消息元数据写 MySQL，文字内容写 Elasticsearch，二进制内容交给文件服务
- [x] 最近消息、历史消息和关键字搜索
- [x] 重复投递、消费失败和幂等边界已测试并把可靠增强登记到 `improve.md`

### 阶段 7：好友管理服务

- [x] 用户搜索、好友申请处理和好友关系
- [x] 单聊会话创建、成员关系和最近消息组合
- [x] 重复申请、自加好友、不存在用户与 1B 部分成功边界已测试；完整并发原子性延期到 `improve.md`

### 阶段 8：网关与 Qt 逐业务联调

- [x] 使用 cpp-httplib 实现 HTTP POST 路由和 Protobuf 正文
- [x] 使用 Redis 完成 `session_id` 鉴权
- [x] 通过 Etcd 发现并调用 6 个 brpc 业务服务
- [x] 使用 websocketpp 管理连接并推送二进制 Protobuf 通知

#### Qt 里程碑 A：基础与可测试网络

- [x] Qt-0 Windows Qt 6.8.3 + MSVC 2022 x64 环境准备（9 协议生成/链接通过）
- [x] Qt-1 工程骨架、九协议生成、最小窗口和配置（392 行生产代码，CTest 3/3）
- [x] Qt-2 HTTP/Protobuf 可测试网络基础（322 行非空生产代码，CTest 5/5）

#### Qt 里程碑 B：用户首个纵向闭环

- [x] Qt-3 用户名登录与注册（471 行生产代码，Windows CTest 7/7、Linux CTest 240/240、云端真实联调通过）
- [x] Qt-4 WebSocket 建连与鉴权状态机（约 500 行生产代码，Windows CTest 9/9、云端 Ready 与断线清理通过）
- [x] Qt-5 个人资料只读，关闭首条真实纵向链路（Windows CTest 10/10、云端真实资料联调通过）
- [x] Qt-6 手机号验证码、注册与登录（Windows CTest 11/11、Linux CTest 241/241、云端真实注册/登录通过）
- [ ] Qt-7 昵称、签名、头像和手机号换绑（预计 450～600 行）

#### Qt 里程碑 C：好友与会话

- [x] Qt-8 好友列表、搜索和申请（实际新增 1,438 行生产实现；Windows 15/15 与云端双账号验收通过）
- [x] Qt-9 申请处理、删除与好友三类通知（Windows CTest 16/16 与云端双账号验收通过）
- [x] Qt-10 会话列表、群聊创建和成员（实际按 1A + 2A + 3A 完成；Windows CTest 20/20 与云端三账号验收通过）

#### Qt 里程碑 D：消息与媒体

- [x] Qt-11 文字消息、最近消息、实时通知和未读数（1A + 2A + 3A；Windows CTest 25/25 与云端双账号验收通过）
- [x] Qt-12 历史消息与关键词/时间搜索（1A + 2A 小时级细化 + 3A；Windows CTest 27/27 与云端真实验收通过）
- [x] Qt-13 图片与文件消息（1A + 2A + 3A；Windows CTest 30/30 与云端双账号验收通过）
- [x] Qt-14 语音消息与模拟识别（Windows CTest 33/33 与云端双账号验收通过）

#### Qt 里程碑 E：稳定性与 Windows 交付

- [x] Qt-15 生命周期、故障恢复、隐私日志和 Windows 便携目录（Windows CTest 34/34、便携包与云端验收通过）

### 阶段 9：部署与简历验收

- [x] 完成课程固定 Compose、当前七服务和云端资源约束审计，输出四组候选语义
- [ ] 按课程版本编写 Docker Compose 和受限资源启动顺序
- [ ] 完成注册/登录、好友/会话、文字消息实时推送与历史查询主闭环
- [ ] 再接入图片、文件、语音、短信和真实 ASR
- [ ] 整理压测数据、故障演示、架构取舍和个人实现边界
- [ ] Qt 客户端打包与端到端演示

## Qt 客户端待确认项

- [x] 确认使用 Qt 6
- [x] 跟随老师客户端使用 Qt Widgets
- [x] 确认客户端目标系统为 Windows
- [x] 确认老师提供完整的后续课程资料
- [x] 已建立 `client/qt/` 九份公共协议和 Qt Protobuf 生成入口（尚无可执行应用）
- [x] 确认每个实施阶段约 300～600 行手写生产代码，测试和生成代码不计入
- [x] 确认使用 1A：`transport → api → state → ui` 分层结构
- [x] 确认使用 2A：功能等价、保留三栏聊天布局思路的简化视觉

## 任务交接记录

每次交接追加：日期、负责人、分支、修改文件、验证命令、结果和剩余问题。禁止只写“已完成”。

### 2026-09-04 - 用户/Codex - Qt-3 云端真实认证闭环

- 分支与提交：云端和 Windows 联调使用 `feature/qt-auth-integration@9e64db4`；Qt-3 生产实现基线为 `c52c729`，用户服务 Etcd 自注册修复为 `6f555d3`
- 数据初始化：云端全新 `im` 库应用 `scripts/sql/create_user_table.sql`，`SHOW CREATE TABLE im.user` 核对 `version`、`password varchar(255)` 及三个唯一索引，初始用户数为 0
- 运行链路：用户服务监听 `127.0.0.1:8000` 并注册到 Etcd，网关监听 HTTP 9000/WebSocket 9001 并发现用户节点；Windows Qt 通过 SSH 本地端口转发访问网关
- 成功路径：新用户 `qt0904a` 注册成功并切回登录页；正确密码登录成功、保存非空 Session 并切换到 Overview
- 失败路径：同一用户名重复注册显示“用户名已存在”；错误密码显示“用户名或密码错误”，页面与认证状态未被污染
- Redis 证据：登录前 `DBSIZE=12`，登录后 `DBSIZE=14`，符合 Session 映射与在线状态各新增一条；全程未输出密码或 Session 内容
- 自动验收：Windows Qt 6.8.3 + MSVC 2022 CTest 7/7；Ubuntu 22.04 正式脚本 CTest 240/240、0 失败、75.24 秒、退出码 0且无意外 Skip
- 本轮仅把真实联调结果补入文档，没有修改 C++、CMake 或公共协议，因此不重复运行已经通过的自动化测试；保护文件 `myrealize.md` 未读取、未修改、未暂存、未提交
- 阶段结论：Qt-3 三层验收关闭；下一唯一任务为 Qt-4 WebSocket 建连与首帧鉴权，先写学习说明并等待用户理解确认

### 2026-08-26 - Codex - Qt-1 工程骨架 Windows 验收

- 分支：`feature/qt-client-shell`，从 `master@d98411f` 创建；只修改 `client/qt/`、Windows Qt 验收脚本和项目状态文档
- 生产范围：392 行手写 CMake/C++/QRC/QSS；新增 `AppConfig`、`AppWindow`、`QApplication` 入口和 Qt6-only 构建，不包含测试、文档或自动生成代码
- 地址契约：默认 HTTP `9000` 与 WebSocket `9001/ws`，支持命令行注入；拒绝错误协议、HTTP 业务路径、错误 WS 路径以及 URL 凭据/查询/片段
- 测试范围：3 个 Qt Test 程序，覆盖配置成功/失败/边界、窗口显示/对象树/页面切换和登录/鉴权/资料协议往返及截断失败
- 验收命令：`powershell -NoProfile -ExecutionPolicy Bypass -File scripts\windows\verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-client-shell -BuildJobs 2`
- 验收结果：Qt 6.8.3 + MSVC 19.44 Release 干净配置/完整构建通过，CTest 3/3、0 失败；9 份 `.qpb.cpp`、`im_qt_proto.lib` 与 `im_qt_client.exe` 均生成
- 窗口冒烟：真实客户端 EXE 在隐藏窗口下保持事件循环 2 秒后由测试命令结束，未异常退出
- 范围边界：未加入 Qt Network/WebSockets、真实网络请求、业务状态或登录页面；服务器协议未修改，因此未重跑 Linux CTest 240/240
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-08-26 - 用户/Codex - Qt-0 Windows 工具链验收

- 分支：`master`；Qt-0 只引入环境清单、验收脚本和文档，未编写 Qt 功能代码
- 工具链：Qt 6.8.3 MSVC 2022 64-bit + Qt Protobuf/GRPC，Visual Studio 2022 17.14，MSVC 19.44，CMake 3.31.6-msvc6，Ninja 1.12.1
- Protobuf：`client/qt/vcpkg.json` 只声明 `protobuf`，Gitee registry 固定于 `7f3781e`；实际安装 `protobuf:x64-windows` 6.33.4，`protoc` 33.4
- 路径边界：vcpkg 安装根放在中文工作区时，MSVC 链接器错误转码并无法打开 `utf8_validity.lib`；改用 `D:\vcpkg-current\installed\im-qt-client` 后通过
- 验收命令：`powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\windows\verify_qt_environment.ps1`
- 验收结果：CMake 配置成功，9 份 Qt Protobuf 源码生成，Release `D:\im-qt-build\qt-proto\Release\im_qt_proto.lib` 链接成功
- 脚本边界：首轮修正 Windows PowerShell 5.1 对无 BOM UTF-8 中文脚本的解析问题，并排除 AUTOMOC 生成的 9 份 `moc_*.qpb.cpp` 重复计数
- 保护文件：`myrealize.md` 未读取、未修改、未暂存、未提交

### 2026-08-02 - Codex - GTest 与 Spdlog 基础接入

- 分支：`feature/gtest-spdlog-foundation`
- 基线提交：`f245c6e docs(project): 记录首次仓库同步状态`
- 修改文件：顶层与子目录 CMake、`apps/bootstrap/`、`common/logging/`、`tests/`、`README.md`、`TASKS.md`
- Windows 验证：使用 MinGW GCC 15.2.0、Spdlog 1.9.2、GoogleTest 1.11.0；通过 Ninja 规避 MinGW Makefiles 的中文路径编码问题
- 验证命令：干净执行 `cmake -S . -B build/cmake-verify-x`、`cmake --build build/cmake-verify-x --parallel 2`、`ctest --test-dir build/cmake-verify-x --output-on-failure`
- 验证结果：CTest 共 10 项、10/10 通过；日志包含时间、进程/线程、名称、级别、源码文件和行号，文件日志成功落盘
- 交付方式：按用户要求提交功能分支、合并到 `master` 并推送 Gitee
- 剩余问题：在 Ubuntu 22.04 安装 `libspdlog-dev`、`libgtest-dev` 后拉取 `master`，执行标准 CMake 全量构建与测试

### 2026-08-03 - Codex - brpc 资料预研与接入准备

- 分支：`master`
- 基线提交：`e64f590`（本次未提交、未推送）
- 修改文件：`docs/brpc-preparation.md`、`README.md`、`TASKS.md`
- 保留修改：用户已有的 `AGENTS.md` 修改未触碰
- 验证命令：`git diff --check`
- 验证结果：通过；本次仅修改文档，未安装 brpc、未修改主 CMake、未执行代码构建
- 剩余问题：先完成 Linux 基础复验、Protobuf 生成规则和配置骨架，再固定课程兼容的 brpc 发布标签并运行官方 Echo

### 2026-08-03 - Codex - Protobuf 生成闭环骨架

- 分支：`master`
- 基线提交：`e64f590`（本次未提交、未推送）
- 修改文件：顶层 CMake、`proto/`、`tests/CMakeLists.txt`、`tests/protobuf_echo_test.cpp`、`README.md`、`TASKS.md`、`docs/brpc-preparation.md`
- 保留修改：用户已有的 `AGENTS.md` 修改未触碰；上一项 brpc 准备文档修改继续保留
- Windows 验证：使用 MinGW GCC 15.2.0、CMake 3.31.6 和 Ninja 1.11.1；通过临时 `X:` 映射规避中文路径链接问题
- 成功验证：`IM_ENABLE_PROTOBUF=OFF` 时完成配置、编译和 CTest，原有 10 项测试全部通过
- 失败验证：`IM_ENABLE_PROTOBUF=ON` 时因本机未安装 Protobuf，在 `find_package(Protobuf REQUIRED)` 阶段明确失败
- 剩余问题：在 Ubuntu 22.04 安装 Protobuf 开发包，以 `IM_ENABLE_PROTOBUF=ON` 完成生成、编译及新增 4 项测试

### 2026-08-03 - 用户 - Ubuntu Protobuf 生成闭环复验

- 分支：`master`
- 基准提交：`4248e2d Protobuf 生成闭环骨架`
- 环境：Ubuntu 22.04、GCC 11.4.0、Protobuf/protoc 3.12.4
- 验证方式：启用 `IM_ENABLE_PROTOBUF=ON` 配置 `build-protobuf-linux`，随后全量编译并执行 `ctest --output-on-failure`
- 验证结果：工程完成 12/12 构建步骤；CTest 14/14 全部通过，0 个失败，总测试时间 0.07 秒
- 已覆盖：基础启动、GTest、日志成功/失败/边界测试，以及 Protobuf 序列化、截断数据拒绝、空消息边界和通用服务描述符生成测试
- 剩余问题：确定与课程环境兼容的 brpc 固定版本，并完成官方 Echo 示例的独立构建和运行验证

### 2026-08-03 - Codex - brpc 官方 Echo 验证脚本

- 分支：`master`
- 基准提交：`4248e2d Protobuf 生成闭环骨架`
- 固定组合：Apache brpc 1.16.0（提交 `37efd2e2b26aa6408fd308490acf14d86713c3fc`）、Protobuf/protoc 3.12.4、Ubuntu 22.04、GCC 11.4.0
- 修改文件：`scripts/linux/verify_brpc_echo.sh`、`README.md`、`TASKS.md`、`docs/brpc-preparation.md`
- 脚本能力：校验 Protobuf 编译器与链接库版本、浅克隆固定标签、限制为 2 个并行任务、构建 brpc 与官方 Echo，并验证成功路径和服务端关闭后的失败路径
- 本地验证：已浅克隆并核对 brpc 1.16.0 标签中的官方 Echo CMake 构建文件；`git diff --check` 通过
- 本地限制：Windows 当前没有 WSL/Git Bash，Shell 语法和实际构建必须在 Ubuntu 22.04 验证
- 剩余问题：在 Ubuntu 22.04 先执行 `bash -n scripts/linux/verify_brpc_echo.sh`，再运行脚本并保存实际构建与运行结果；通过前不把 brpc 加入主工程

### 2026-08-03 - 用户 - brpc 官方 Echo Linux 复验

- 分支：`master`
- 基准提交：`62d9d67 brpc.0`
- 固定组合：Apache brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证结果：官方 `echo_server` 与 `echo_client` 构建完成；成功响应路径和服务端关闭后的失败路径均通过
- 日志目录：`/home/py/git/im-brpc-work/logs`
- 剩余问题：使用项目自己的 CMake 与 `proto/rpc/echo.proto` 完成真实 brpc RPC 集成测试

### 2026-08-03 - Codex - 项目 brpc RPC 集成骨架

- 分支：`master`
- 基准提交：`62d9d67 brpc.0`
- 修改文件：顶层 CMake、`cmake/Findbrpc.cmake`、`tests/CMakeLists.txt`、`tests/brpc_echo_integration_test.cpp`、`scripts/linux/verify_project_brpc.sh` 及相关文档
- 构建策略：新增默认关闭的 `IM_ENABLE_BRPC`；仅允许在 Linux 且 `IM_ENABLE_PROTOBUF=ON` 时启用；通过 `IM_BRPC_ROOT` 使用仓库外的固定 brpc 构建产物
- 测试覆盖：普通消息成功回显、空消息边界、服务未启动连接失败、服务响应超过截止时间
- Windows 验证：关闭 Protobuf/brpc 完成干净配置、7/7 构建步骤和 CTest 10/10，通过且未影响原有基础工程
- CMake 保护验证：`IM_ENABLE_BRPC=ON` 但未启用 Protobuf 时配置失败；Windows 启用 brpc 时配置失败，两项均返回预期错误信息
- 剩余问题：在 Ubuntu 22.04 执行 `scripts/linux/verify_project_brpc.sh`，完成 brpc 开启模式的正式编译与测试

### 2026-08-03 - 用户 - 项目 brpc RPC Linux 复验

- 分支：`master`
- 基准提交：`ffad65f brpc.1`
- 验证方式：执行 `scripts/linux/verify_project_brpc.sh`
- 验证结果：项目 CMake 成功接入 brpc 1.16.0；CTest 全部通过，其中 `brpc`/`rpc` 标签包含 4 项真实 RPC 集成测试
- 剩余问题：建立 gflags 配置入口，为第一个业务服务提供监听地址、端口、超时和线程数配置

### 2026-08-03 - Codex - gflags RPC 服务配置骨架

- 分支：`master`
- 基准提交：`ffad65f brpc.1`
- 修改文件：`common/config/`、`cmake/Findbrpc.cmake`、顶层与测试 CMake、`tests/rpc_server_config_test.cpp` 及相关文档
- 配置项：`im_rpc_listen_address`、`im_rpc_listen_port`、`im_rpc_idle_timeout_s`、`im_rpc_thread_count`
- 测试覆盖：合法命令行解析、合法上下边界、空地址、越界端口、非法空闲超时、越界线程数和空解析参数
- 构建边界：配置库只在 Linux brpc 模式下启用，Windows 默认关闭模式不新增 gflags 依赖
- 剩余问题：在 Ubuntu 22.04 重新执行 `scripts/linux/verify_project_brpc.sh`，完成新增配置库与 8 项测试的正式复验

### 2026-08-03 - 用户 - gflags RPC 服务配置 Linux 复验

- 分支：`master`
- 基准提交：`2d2538e 加入gflags`
- 验证方式：执行 `scripts/linux/verify_project_brpc.sh`
- 验证结果：CTest 26/26 全部通过，0 个失败；其中 `config` 标签包含 8 项配置测试，`brpc` 标签包含 4 项真实 RPC 测试
- 剩余问题：正式实现第一个用户业务 RPC，并继续保持 Linux 干净构建验证

### 2026-08-03 - Codex - 用户名注册 RPC 原型（原记录称第一闭环）

- 分支：`master`
- 基准提交：`2d2538e 加入gflags`（本次未提交、未推送）
- 修改文件：`proto/rpc/user.proto`、`services/user/`、`tests/user_registration_rpc_test.cpp`、相关 CMake、脚本和文档
- 协议策略：保留课程 `UserRegisterReq`、`UserRegisterRsp`、`UserRegister` 的核心字段和命名，使用项目内部包 `im.rpc.user`
- 实现边界：内存仓储只保存昵称并保证进程内唯一；密码只做格式校验，不保存明文；MySQL/ODB、Redis、ES 和 cpp-httplib 暂不引入
- 测试覆盖：合法注册、重复昵称、昵称最小/最大长度和非法字符、密码最小/最大长度和非法字符，均通过真实 brpc Stub/Server 链路
- 剩余问题：在 Ubuntu 22.04 执行 `scripts/linux/verify_project_brpc.sh` 完成干净构建和全部 CTest

### 2026-08-04 - Codex - 按老师仓库重整执行路线

- 分支：`master`
- 本项目基准提交：`cdf7053`；老师仓库核对基线：`master` 提交 `0238559`
- 修改文件：`README.md`、`TASKS.md`、`docs/course-roadmap.md`、`docs/architecture.md`、`docs/environment.md`
- 核对内容：课程组件顺序、7 个服务及默认端口、注册/消息/历史链路、课程中间件版本、Qt Widgets 客户端和当前原型边界
- 路线调整：首屏只保留一个活动任务；锁定顺序为 Linux 复验 → `base.proto` → 公共模块 → Speech → File → User → Transmit → Message → Friend → Gateway → Docker/Qt 联调
- 验证命令：`git diff --check`，并检查修改文档的相对链接和行尾空白
- 验证范围：本次只修改文档，未修改 C++/CMake、未安装或启动依赖，因此不执行代码构建和 CTest
- 剩余问题：用户需在 Ubuntu 22.04 对 `cdf7053` 运行 `scripts/linux/verify_project_brpc.sh` 并回传完整输出

### 2026-08-04 - 用户 - 用户注册 RPC 原型 Linux 复验

- 分支：`master`
- 验收提交：`aad1ccc 工作流程更改`；其中业务代码基线为父提交 `cdf7053 第一次用户注册实现`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 30/30 通过，0 个失败，总测试时间 0.53 秒；`brpc`、`rpc` 和 `config` 标签各包含 8 项测试
- 脚本结论：项目 CMake 已接入 brpc 1.16.0，并完成 Echo、配置和用户注册 RPC 测试
- 退出状态：`0`
- 阶段结论：用户注册 RPC 原型验证门槛已关闭；当前唯一任务切换为学习、实现并测试课程 `base.proto`

### 2026-08-04 - Codex - base.proto 公共协议初版

- 分支：`feature/base-proto`
- 基线提交：`aad1ccc 工作流程更改`
- 修改文件：`proto/base.proto`、`proto/CMakeLists.txt`、`tests/base_proto_test.cpp`、`tests/CMakeLists.txt`、`docs/base-protocol.md` 及当前任务文档
- 协议范围：`UserInfo`、`ChatSessionInfo`、四类消息正文、`MessageContent`、`MessageInfo`、`FileUploadData`、`FileDownloadData`
- 课程对齐：保留 `bite_im` 包、老师服务端字段名称/类型/编号/枚举值；不加入老师 Qt 目录中未发现实际使用的通用 `Message` 包装
- 构建策略：通过 `protobuf::protoc` 显式传入 `--experimental_allow_proto3_optional`，兼容固定 Protobuf 3.12.4 和 CMake 3.22
- 测试覆盖：字段编号与枚举值、包含零字节的头像/文件、optional presence、oneof 覆盖、类型与 oneof 不一致、嵌套往返和截断失败，共 8 项
- 本地验证：`git diff --check` 通过；协议结构与老师服务端版本一致（仅注释/格式和无效 `cc_generic_services` 选项不同）；8 个 C++ 测试函数均有匹配的简体中文尾注释
- 本地限制：当前 Windows 终端未找到 CMake、Ninja 和 protoc，因此未声称完成本机编译
- 剩余问题：用户先完成 `docs/base-protocol.md` 的学习验收，再将分支同步到 Ubuntu 22.04，运行完整构建与 CTest

### 2026-08-05 - 用户 - base.proto 学习验收

- 分支：`feature/base-proto`
- 学习材料：`docs/base-protocol.md`
- 公共协议边界：能够说明 `base.proto` 为多个服务共享用户、会话、消息和文件结构，`user.proto` 负责用户服务 RPC；当前 `user.proto` 仅实现注册原型，其余用户资料接口将在后续正式用户服务阶段补充
- 字段存在性：能够区分 `optional file_size` 未设置与显式设置为 `0`；前者可表示客户端漏传或未知，后者表示客户端明确提供零值，最终由业务规则决定是否接受
- 消息边界：能够说明 `message_type` 与 `oneof` 在编码层面相互独立，因此接收端仍需验证二者是否匹配
- 验收结论：学习验收通过；剩余工作是同步功能分支，并在 Ubuntu 22.04 完成干净构建与预计 38 项 CTest

### 2026-08-05 - 用户 - base.proto Ubuntu Linux 复验

- 分支：`feature/base-proto`
- 验收提交：`83da6bc feat(proto): 添加公共协议`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 38/38 通过，0 个失败，总测试时间 0.60 秒；验证脚本退出码为 `0`
- 回归结论：新增 8 项 `base.proto` 契约测试全部通过，原有基础、Protobuf、Echo、配置和用户注册 RPC 共 30 项测试未回退
- 阶段结论：`base.proto` 的学习、实现和 Linux 验收门槛已关闭；剩余工作是提交本验收记录并将功能分支合并到 `master`

### 2026-08-05 - 用户与 Codex - base.proto 合并与用户协议任务启动

- 合并结果：`feature/base-proto` 以 fast-forward 方式合并并推送到 `master@bc1afe6`
- 新分支：从 `master@bc1afe6` 创建 `feature/user-proto`
- 老师核对基线：公开仓库固定提交 `0238559` 的服务端与 Qt 客户端 `user.proto`
- 差异结论：服务端额外包含内部 `GetMultiUserInfo`；用户名注册/登录验证码字段在服务端为 optional，Qt 版本为普通字符串字段
- 当前边界：先学习并建立完整用户 RPC 协议契约，不实现新增业务，不接入新的第三方组件

### 2026-08-05 - 用户 - 用户服务 RPC 协议学习验收

- 分支：`feature/user-proto`
- 学习材料：`docs/user-protocol.md`
- 内外部边界：能够说明 Qt 不需要也不应直接获得任意批量查询用户资料的 `GetMultiUserInfo`，该接口用于可信服务之间补全用户信息
- 字段存在性：能够说明 optional 可通过生成的 presence 接口区分未设置与显式空值，但不能自动保证 `user_id`、`session_id` 至少提供一个
- 包名影响：能够说明字段号和 wire type 兼容时普通消息正文仍可能解析，但 package 改名会改变生成 C++ 类型以及 brpc 完整服务名，使旧 Stub 调用失败
- 实现边界：能够说明其余 RPC 依赖尚未进入对应阶段，伪造“永远成功”会掩盖未实现的认证、持久化和外部依赖行为
- 验收结论：学习验收通过，进入协议、生成规则和契约测试实现阶段

### 2026-08-05 - Codex - 用户服务 RPC 协议初版

- 分支：`feature/user-proto`
- 基线提交：`bc1afe6 docs(project): 记录base.proto Linux验收`
- 协议范围：22 个请求/响应消息和 11 个 `UserService` RPC；以老师服务端固定提交 `0238559` 为 canonical 版本
- 协议迁移：package 从阶段性 `im.rpc.user` 统一为 `bite_im`，同步迁移现有注册服务、Stub 和测试中的生成类型引用
- 构建策略：为 Protobuf 3.12.4 显式传入 `--experimental_allow_proto3_optional`，生成 `user.pb.*` 并显式依赖 `im::base_proto`
- 测试覆盖：package 与 11 个方法描述符、关键字段号、optional presence、认证消息往返、repeated/map 与嵌套 `UserInfo`、二进制头像和截断失败，共新增 7 项
- 业务边界：只保留已实现的 `UserRegister`；登录、验证码、资料查询和修改方法不增加伪业务实现
- 静态验证：协议去除注释和空白后与老师服务端版本一致，旧 C++ 命名空间引用已清除，新增 7 个测试均有简体中文函数尾注释，`git diff --check` 通过
- 本地限制：当前 Windows 终端没有 CMake、Ninja 和 protoc，未声称完成本机编译
- 剩余问题：同步功能分支，在 Ubuntu 22.04 干净构建并验证预计 45 项 CTest

### 2026-08-05 - 用户 - 用户服务 RPC 协议 Ubuntu Linux 复验

- 分支：`feature/user-proto`
- 验收提交：`51436e6 feat(proto): 对齐用户服务RPC协议`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 45/45 通过，0 个失败，总测试时间 0.55 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试，原有真实 RPC 与配置测试未回退
- 回归结论：新增 7 项用户协议契约测试全部通过，此前 38 项基础、Protobuf、Echo、配置、注册 RPC 和 `base.proto` 测试未回退
- 阶段结论：用户服务 RPC 协议的学习、实现和 Linux 验收门槛已关闭；剩余工作是提交本验收记录并将功能分支合并到 `master`

### 2026-08-05 - 用户与 Codex - 用户协议合并与文件协议任务启动

- 合并结果：`feature/user-proto` 以 fast-forward 方式合并并推送到 `master@cec1d62`
- 新分支：从 `master@cec1d62` 创建 `feature/file-proto`
- 老师核对基线：公开仓库固定提交 `0238559` 的服务端与 Qt 客户端 `file.proto`
- 接口范围：单个下载、批量下载、单个上传和批量上传共 4 个 RPC
- 差异结论：服务端批量下载响应使用以文件 ID 为键的 map，Qt 版本使用 repeated；单文件响应的 message presence 写法也不同
- 当前边界：先学习并建立文件 RPC 协议契约，不实现文件存储、服务注册或其他业务协议

### 2026-08-05 - 用户 - 文件服务 RPC 协议学习验收

- 分支：`feature/file-proto`
- 学习材料：`docs/file-protocol.md`
- 上传响应：能够说明返回 `FileMessageInfo` 便于消息系统保存和转发文件引用，也避免重复回传完整内容
- 大小边界：能够说明 Protobuf 不校验声明大小与真实字节数，必须由后续文件服务拒绝不一致输入
- 容器语义：理解 repeated 保留顺序和重复元素，map 按唯一键查询且不保证顺序；重复键赋值会覆盖旧值
- 兼容风险：理解服务端 map 与 Qt repeated 可能发生静默误解析，而不一定明确报错
- 文件存在性：能够区分未返回 `file_data` 与返回了内容为空的零字节文件，并结合 `success`、`errmsg` 和 presence 判断
- 验收结论：学习验收通过，进入协议、生成规则和契约测试实现阶段

### 2026-08-05 - Codex - 文件服务 RPC 协议初版

- 分支：`feature/file-proto`
- 基线提交：`master@cec1d62`
- 修改文件：`proto/rpc/file.proto`、`proto/CMakeLists.txt`、`tests/file_proto_contract_test.cpp`、`tests/CMakeLists.txt` 及本阶段说明文档
- 课程对齐：采用老师公开仓库固定提交 `0238559` 的服务端版本，包含 8 个消息、4 个 RPC 和 9 个 proto3 optional 字段；去除注释与空白后逐 token 一致
- 生成规则：新增 `im_rpc_file_proto` / `im::rpc_file_proto`，显式启用 Protobuf 3.12.4 的 optional 开关并依赖 `im::base_proto`
- 测试覆盖：新增 7 项契约测试，覆盖描述符、关键字段、presence、含零字节的二进制与空文件、repeated/map、大小不一致仍可编码及截断失败
- 业务边界：没有实现文件读写、大小和权限校验、Etcd 注册或文件服务进程
- 静态验证：协议归一化比对通过，8 个消息、4 个 RPC、9 个 optional、7 个测试和 7 个中文函数尾注释计数正确，`git diff --check` 通过
- 本地限制：当前 Windows 终端没有 CMake、Ninja 和 protoc，未声称完成本机编译
- 剩余问题：用户阅读代码后同步功能分支，在 Ubuntu 22.04 干净构建并验证预计 52 项 CTest

### 2026-08-05 - 用户 - 文件服务 RPC 协议 Ubuntu Linux 验收

- 分支：`feature/file-proto`
- 验收提交：`7917b25 feat(proto): 对齐文件服务RPC协议`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 52/52 通过，0 个失败，总测试时间 0.60 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试，原有真实 RPC 与配置测试未回退
- 回归结论：新增 7 项文件协议契约测试全部通过，此前 45 项基础、Protobuf、Echo、配置、注册 RPC、`base.proto` 和用户协议测试未回退
- 阶段结论：文件服务 RPC 协议的学习、实现和 Linux 验收门槛已关闭；剩余工作是提交本验收记录并将功能分支合并到 `master`

### 2026-08-05 - 用户与 Codex - 文件协议合并与跨账号交接

- 合并结果：`feature/file-proto` 以 fast-forward 方式合并并推送到 `master@0d7b8a5`
- 合并状态：本地 `master` 与 `origin/master` 一致，合并后工作树干净
- 稳定基线：Ubuntu 22.04 在文件协议代码提交 `7917b25` 通过 CTest 52/52、总耗时 0.60 秒、退出码 0
- 交接文件：`docs/account-handoff.md`，包含新对话提示词、项目事实、协作方式、环境、技术边界和规划
- 下一任务：新账号先核对仓库状态，再学习、对齐并测试课程语音识别 RPC 协议
- 下一任务边界：不实现 ASR、Etcd 或语音服务进程，不引入真实密钥和外部 SDK，不并行创建其他协议

### 2026-08-05 - Codex - 语音识别 RPC 协议初版

- 分支：`feature/speech-proto`
- 基线提交：`master@bd10c31`
- 老师核对基线：固定提交 `0238559` 的服务端 `code/server/proto/speech.proto` 与 Qt `code/client/ChatClient/proto/speech_recognition.proto`
- 协议范围：`SpeechRecognitionReq`、`SpeechRecognitionRsp` 和 `SpeechService.SpeechRecognition`；以老师服务端为 canonical
- 版本差异：两端请求一致；服务端响应的 `errmsg`、`recognition_result` 为 optional，Qt 版本为普通字符串，字段编号和 wire type 不变但 Qt 会丢失 presence 区分
- 修改文件：`proto/rpc/speech.proto`、`proto/CMakeLists.txt`、`tests/speech_proto_contract_test.cpp`、`tests/CMakeLists.txt`、`docs/speech-protocol.md`、`TASKS.md`
- 生成边界：新增 `im_rpc_speech_proto` / `im::rpc_speech_proto`，显式启用 Protobuf 3.12.4 optional 开关；协议不导入 `base.proto`，因此不依赖或链接 `im::base_proto`
- 测试覆盖：新增 7 项契约测试，覆盖 package/唯一 RPC、8 个字段编号与类型、4 个 optional presence、含零字节的音频往返、成功/失败响应、可编码但业务矛盾的组合和截断解析失败
- 静态验证：`git diff --check` 通过；2 个消息、4 个 optional、1 个 RPC、7 个测试和 7 个简体中文函数尾注释计数正确；新增文件未发现行尾空白
- 本地限制：当前 Windows 终端只有 `g++`，未找到 CMake、Ninja 和 protoc，因此未执行生成、编译或 CTest，也未声称预计 59 项测试已经通过
- 剩余问题：用户手动提交并推送功能分支，随后在 Ubuntu 22.04 执行干净构建和完整 CTest，确认原有 52 项不回退且新增 7 项通过

### 2026-08-06 - 用户 - 语音识别 RPC 协议代码阅读验收

- 依赖边界：能够说明 `speech.proto` 没有 import 或引用 `base.proto` 的消息类型，因此生成目标不应机械依赖 `im::base_proto`
- optional 契约：能够区分描述符测试锁定协议元数据，以及 `has_*()` 测试锁定生成 C++ API 的实际 presence 行为
- 失败边界：能够说明空音频符合 Protobuf 线格式、应由业务层决定是否拒绝，而截断的非空载荷应由 Protobuf 解析器直接拒绝
- 验收结论：代码阅读验收通过；下一步由用户手动提交并推送 `feature/speech-proto`，再回传 Ubuntu 22.04 完整构建和 CTest 输出

### 2026-08-06 - 用户 - 语音识别 RPC 协议 Ubuntu Linux 验收

- 分支与提交：`feature/speech-proto@8e60edf`，跟踪 `origin/feature/speech-proto`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4，构建并发为 2
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 59/59 通过，0 个失败，总测试时间 0.66 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试，原有真实 RPC 与配置测试未回退
- 回归结论：新增 7 项语音协议契约测试全部通过，此前 52 项基础、Protobuf、Echo、配置、注册 RPC、`base.proto`、用户协议和文件协议测试未回退
- 工作树核对：旧的 `build-linux/` 与 `build-protobuf-linux/` 经 `realpath`、容量和 CMake 文件确认后删除；清理后 `git status --short --branch` 只显示干净的跟踪分支
- 阶段结论：语音识别 RPC 协议的学习、实现、代码阅读和 Linux 验收门槛已关闭；剩余工作是提交本验收记录并快进合并到 `master`

### 2026-08-06 - 用户 - 语音识别 RPC 协议 fast-forward 合并

- 来源分支：`feature/speech-proto@f99112a`，包含语音协议代码 `8e60edf` 和 Linux 验收记录
- 合并结果：`master`、`origin/master`、`feature/speech-proto` 与 `origin/feature/speech-proto` 均指向 `f99112a`
- 合并方式：`git merge --ff-only feature/speech-proto`，随后推送 `master`
- 阶段结论：语音识别 RPC 协议闭环完成；当前唯一任务切换为课程 `transmite` 消息转发 RPC 协议学习

### 2026-08-06 - Codex - `transmite` 原始协议核对与学习说明

- 启动基线：`master@5e46501`，跟踪 `origin/master`；Linux 完整回归基线保持 CTest 59/59
- 老师核对基线：固定提交 `0238559` 的服务端 `code/server/proto/transmite.proto` 与 Qt `code/client/ChatClient/proto/message_transmit.proto`
- 主协议结论：两端 package、import、3 个消息、全部字段编号/类型/optional/repeated、唯一服务和唯一 RPC 完全一致；文件名与注释不同
- 依赖差异：两端均 import `base.proto`，但 Qt 版本的 `FileMessageInfo.file_size/file_name` 没有 optional，且额外定义通用 `Message` 包装；本项目继续使用服务端 canonical
- 双边界结论：Qt 通过 HTTP 使用 `NewMessageReq/NewMessageRsp`；网关通过 brpc 使用 `NewMessageReq/GetTransmitTargetRsp`，Qt 不直接创建 brpc Stub
- 身份结论：Qt 设置 `session_id`，网关从 Redis 鉴权后补充 `user_id`；optional presence 不替代鉴权和组合合法性校验
- Qt 教学调整：用户没有 Qt 基础，学习说明从信号槽、事件循环、`QString`/`QByteArray`、QtProtobuf 和异步 HTTP 回调讲起
- 修改范围：只新增 `docs/transmite-protocol.md` 并更新 README、TASKS 和交接偏好；未修改协议、CMake、测试或业务代码，未安装依赖
- 下一步：用户阅读学习说明并回答 4 个理解题；通过前不创建 `transmite` 协议实现

### 2026-08-06 - 用户 - `transmite` 协议学习验收

- 身份边界：能够说明客户端 `user_id` 可被伪造，Qt 应提交 `session_id`，由网关鉴权后补充可信 `user_id`
- 双响应边界：能够区分 Qt ↔ 网关的 `NewMessageRsp` 与网关 ↔ 转发服务的 `GetTransmitTargetRsp`
- 消息结构：经纠正后能够说明 `MessageContent` 是客户端正文，`MessageInfo` 由转发服务组织；其中会话 ID 从请求带入，消息 ID、服务端时间戳和发送者资料由服务端生成或可信补全
- 服务职责：能够区分网关鉴权/协议转换、转发服务组织消息与目标、存储服务持久化和查询
- Qt 异步边界：经零基础讲解后能够说明 `QNetworkReply::finished` 只表示网络请求结束；解析成功且 `success == true` 后才发出本地 `sendMessageDone` 信号
- 验收结论：学习门槛通过；先提交学习记录，再创建独立功能分支实现协议、生成规则和契约测试

### 2026-08-06 - Codex - `transmite` 消息转发 RPC 协议初版

- 分支：`feature/transmite-proto`，基线为 `master@57b4100`
- 修改文件：`proto/rpc/transmite.proto`、`proto/CMakeLists.txt`、`tests/transmite_proto_contract_test.cpp`、`tests/CMakeLists.txt`、`docs/transmite-protocol.md`、`README.md`、`TASKS.md` 及阶段状态文档
- 协议范围：`NewMessageReq`、`NewMessageRsp`、`GetTransmitTargetRsp` 和 `MsgTransmitService.GetTransmitTarget`；有效 schema 与老师服务端固定提交 `0238559` 一致
- 生成规则：新增 `im_rpc_transmite_proto` / `im::rpc_transmite_proto`，显式依赖并链接 `im::base_proto`，传入 Protobuf 3.12.4 optional 实验开关
- 测试覆盖：新增 7 项契约测试，覆盖 package/import/唯一 RPC、13 个字段、optional 与嵌套消息 presence、含零字节正文、两类响应的成功失败、业务非法组合和截断解析失败
- 独立复审：补齐 `NewMessageRsp` 正常成功、`GetTransmitTargetRsp` 正常失败及完整成功响应断言后再次复审，无阻塞问题
- 静态验证：schema 归一化比对、CMake 接线、7 个测试与 7 个简体中文函数尾注释核对通过，`git diff --check` 通过
- 本地限制：Windows 当前缺少 CMake、Ninja 和 protoc，尚未执行生成、编译或 CTest；完整测试数 66 仅为待验证预期
- 业务边界：未实现消息转发服务，未接入 RabbitMQ、Etcd、MySQL、Qt 或语音 SDK
- 剩余问题：功能分支同步后，在 Ubuntu 22.04 以 2 个并发任务执行干净构建和完整 CTest

### 2026-08-06 - 用户 - `transmite` 协议代码阅读验收

- 生成依赖：能够说明 `transmite.proto` 位于 `rpc/`，但导入位于公共 `proto/` 的 `base.proto` 并使用其中的消息类型，因此生成时需要两个查找路径并依赖公共协议目标
- 双响应边界：能够说明 `GetTransmitTargetRsp` 必须携带服务端组织的完整 `MessageInfo` 和目标用户列表，而 `NewMessageRsp` 只是网关返回 Qt 的简化业务结果
- presence 与鉴权：能够区分 optional 字段未设置与显式设置为空，但理解 Protobuf 能解析这两种状态，不会自动验证身份，仍需网关按登录会话鉴权
- 业务校验：能够说明字段组合矛盾仍可能通过 Protobuf 编解码，需由网关和转发业务层按各自边界拒绝；转发服务不得生成矛盾内部响应，网关也应防御性检查
- 验收结论：代码阅读验收通过；由 Codex 自主同步功能分支，再执行 Ubuntu 22.04 干净构建和预计 66 项完整 CTest

### 2026-08-06 - 用户 - `transmite` 协议 Ubuntu Linux 验收

- 分支与提交：`feature/transmite-proto@9cdff2e`
- 环境：Ubuntu 22.04、brpc 1.16.0、Protobuf/protoc 3.12.4，构建并发为 2
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 66/66 通过，0 个失败，总测试时间 0.66 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试
- 回归结论：新增 7 项消息转发协议契约测试全部通过，此前 59 项基础、Protobuf、Echo、配置、注册 RPC、`base.proto`、用户、文件和语音协议测试未回退

### 2026-08-06 - Codex - `transmite` 协议 fast-forward 合并

- 来源分支：`feature/transmite-proto@9cdff2e`，本地与 `origin/feature/transmite-proto` 一致
- 提交关系：`master/origin/master@57b4100` 是 `9cdff2e` 的祖先，满足 fast-forward 条件
- 合并方式：在无跟踪文件改动的 `master` 上执行 `git merge --ff-only feature/transmite-proto`，合并节点为 `9cdff2e`
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：消息转发 RPC 协议闭环完成；当前唯一任务切换为学习课程 `message` 消息存储 RPC 协议

### 2026-08-06 - Codex - `message` 原始协议与调用链学习说明

- 核对基线：当前稳定分支 `master@c05e7d0`；已验收代码节点 `9cdff2e` 在 Ubuntu 22.04 通过 CTest 66/66
- 权威来源：只读核对老师固定提交 `0238559` 的服务端 `code/server/proto/message.proto`、Qt `code/client/ChatClient/proto/message_storage.proto` 及两端关键调用点
- 协议结论：两份主 schema 归一化后完全一致，共 6 个 message、29 个字段、7 个 optional、3 个 repeated、0 个 map、1 个 service 和 3 个查询 RPC
- 职责边界：写入链为 Qt → 网关 → `transmite` → RabbitMQ → 消息存储；查询链为 Qt HTTP → 网关 brpc → MySQL/Elasticsearch/文件服务/用户服务
- 关键语义：`NewMessageRsp.success` 不保证 Broker 确认、WebSocket 送达或最终持久化；`cur_time` 当前未使用；成功空列表是合法协议形状，但课程实现可能把后端异常折叠为空成功
- Qt 说明：明确三个 HTTP 路径、QtProtobuf 生成 API、DataCenter 缓存语义，以及 `finished`、网络无错误、反序列化成功、业务成功四层结果
- 课程实现风险：记录无 Publisher Confirm、消费失败仍无条件 ACK、跨存储无事务、批量依赖缺项可能生成默认对象、会话成员权限未校验等边界，后续不直接照搬
- 修改范围：仅新增 `docs/message-protocol.md` 并更新任务与阶段状态文档；没有创建实现分支，没有修改协议、CMake、测试、业务或 Qt 代码，没有安装依赖
- 下一步：用户阅读学习说明并回答 4 道理解题；通过前不进入 `message` 协议实现

### 2026-08-06 - 用户 - `message` 协议学习验收

- 写入链：经纠正后能够说明消息存储服务才是 RabbitMQ 消费者，数据库和文件服务不会直接消费队列
- 存储职责：能够说明文本正文写入 Elasticsearch 与 MySQL，图片/文件/语音二进制写入文件服务，引用和元数据写入 MySQL
- 查询语义：能够区分历史区间、最近 N 条和关键词搜索，说明成功空列表合法、`cur_time` 当前未使用，最近结果最终按时间正序返回
- 身份边界：能够说明 Qt 设置 `session_id`、网关从 Redis 补可信 `user_id`、好友服务两者都不设置，并理解 optional presence 不等于鉴权或会话成员授权
- Qt 异步边界：能够准确列出关键词/时间搜索请求与路径，并区分 `finished`、网络无错误、反序列化成功和业务成功
- 验收结论：学习门槛通过；先提交并推送学习记录，再创建 `feature/message-proto` 实现协议、生成接线和契约测试

### 2026-08-06 - Codex - `message` 消息存储 RPC 协议初版

- 分支与基线：`feature/message-proto`，基线为已推送的学习验收提交 `master@e23fedd`
- 协议文件：新增 `proto/rpc/message.proto`；去掉注释和空白后与老师服务端固定提交 `0238559` 完全一致
- 生成接线：新增 `im_rpc_message_proto` / `im::rpc_message_proto`，使用两个 proto 查找根、Protobuf 3.12.4 optional 实验开关，并显式依赖和链接 `im::base_proto`
- 测试范围：新增 7 项契约测试，覆盖 package/import/3 个 RPC、6 个消息/29 个字段、7 个 optional、3 个 repeated、三类请求、成功空列表、完整成功/失败响应、二进制嵌套与重复顺序、业务非法组合和截断解析失败
- 独立复审：服务端 schema/CMake、测试编译与覆盖、Qt/wire 边界三路复审均无阻塞问题；补强完整响应、oneof 和嵌套 presence 断言后再次复核通过
- 静态验证：schema 归一化两边长度均为 1023 且完全一致；7 个 TEST 与 7 条简体中文函数尾注释一一对应；括号/花括号和尾随空白检查通过
- 本地限制：Windows 仅发现 `g++`，缺少 CMake、Ninja、protoc 和生成头文件，尚未配置、编译或运行 CTest；73 项仅为 66 项基线上新增 7 项后的待验证预期
- 业务边界：未实现消息存储服务，未接入 RabbitMQ、MySQL/ODB、Elasticsearch、Etcd、文件服务、网关或 Qt 工程
- 下一步：用户按建议顺序阅读协议、生成接线和测试并完成代码理解验收，再由 Codex 决定提交推送并提供 Linux 正式验证命令

### 2026-08-06 - 用户 - `message` 协议代码阅读验收

- 生成查找：能够说明两个 `--proto_path` 分别让 protoc 找到 `rpc/message.proto` 和其导入的顶层 `base.proto`
- 构建依赖：能够区分 `add_dependencies` 保证先生成 `base.pb.h`，`target_link_libraries` 提供公共协议与 Protobuf 运行库链接
- presence：能够说明普通 `msg_count = 0` 无法区分未设置，而 optional `cur_time = 0` 可通过 `has_cur_time()` 判断是否显式设置
- repeated：能够说明成功空列表表示查询成功但没有符合条件的消息，列表只保留生产者插入顺序和重复项，不自动规定数据库查询排序
- 校验边界：能够区分反向时间等合法 wire 由业务层拒绝，截断 length-delimited 载荷由 Protobuf 解析器拒绝
- 验收结论：代码阅读门槛通过；由 Codex 提交推送 `feature/message-proto`，随后在 Ubuntu 22.04 执行预计 73 项完整 CTest

### 2026-08-06 - 用户 - `message` 协议 Ubuntu Linux 验收

- 分支与代码提交：`feature/message-proto@1487057`；Linux 最终状态显示与 `origin/feature/message-proto` 同步且无工作区改动
- 环境门槛：验证脚本成功接入 brpc 1.16.0，并按脚本固定规则校验 Protobuf/protoc 3.12.4 与最多 2 个编译任务
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 73/73 通过，0 个失败，总测试时间 0.70 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试
- 回归结论：新增 7 项消息存储协议契约测试全部通过，此前 66 项基础、Protobuf、Echo、配置、注册 RPC 及已完成公共协议测试未回退

### 2026-08-06 - Codex - `message` 协议 fast-forward 合并

- 来源分支：`feature/message-proto@888629e`，其中协议代码节点为 `1487057`；本地与 `origin/feature/message-proto` 一致
- 合并前基线：`master/origin/master@e23fedd`，且祖先检查 `git merge-base --is-ancestor master feature/message-proto` 返回 0
- 合并方式：在仅保留未跟踪私人文件的 `master` 上执行 `git merge --ff-only feature/message-proto`，没有创建合并提交
- 合并节点：`888629e docs(project): 记录消息存储协议Linux验收`
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：消息存储 RPC 协议闭环完成；当前唯一任务切换为学习课程 `friend` 好友管理 RPC 协议

### 2026-08-06 - Codex - `friend` 原始协议与调用链学习说明

- 启动基线：`master@b44634b`，与 `origin/master` 一致；Linux 完整回归基线保持 CTest 73/73
- 权威来源：只读核对老师固定提交 `0238559` 的服务端/Qt `friend.proto`、好友服务、网关、通知协议及 Qt `NetClient`、`DataCenter` 和相关界面调用点
- 协议统计：服务端 canonical 共 19 个 message、73 个字段、21 个 optional、6 个 repeated、0 个 map/oneof、1 个 service 和 9 个 RPC
- 两端差异：Qt 仅把 `FriendEvent.event_id = 1` 从 optional 写成普通 string；字段号和 wire type 不变但丢失 presence；导入的 Qt `base.proto` 仍有已知文件字段 presence 差异
- 身份与传输：Qt 通过 9 个 `/service/friend/...` HTTP 路径提交 `session_id`，网关从 Redis 鉴权并覆盖 `user_id`，再发现 `/service/friend_service` 并调用 brpc
- 依赖边界：好友服务使用 MySQL 维护关系/申请/会话，使用 Elasticsearch 搜索用户，经用户/文件服务补资料，并为每个会话调用消息服务补最近一条消息
- Qt 初学者说明：记录信号槽、事件循环、异步 `QNetworkReply::finished`、DataCenter 缓存和 WebSocket 更新链，并区分网络、反序列化、业务、字段一致性和通知送达
- 课程偏差：明确记录申请事件 ID 未闭环、Qt 错用 `FriendAddRsp` 解析处理响应、群成员/资源授权校验缺失、多步写入非原子、列表排序与依赖降级等现状；这些不是后续应照搬的协议要求
- 修改范围：新增 `docs/friend-protocol.md`，同步 `TASKS.md`、`README.md`、`docs/course-roadmap.md` 和 `docs/account-handoff.md`；未修改协议、CMake、测试或业务代码，未安装依赖，未创建实现分支
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未修改、未暂存
- 下一步：用户回答学习说明第 12 节的 4 个理解题；通过前不进入 `friend` 协议实现

### 2026-08-06 - 用户 - `friend` 协议学习验收

- 身份边界：能够说明 Qt 提交 `session_id`、网关覆盖出可信 `user_id`，并理解 optional presence 只能判断字段是否设置，不能代替鉴权
- 事件边界：经补充讲解后能够说明只按申请人和被申请人处理会混淆旧申请与后来重新发起的新申请，事件 ID 应绑定一次具体申请
- 会话恢复：能够确认群聊 WebSocket 通知丢失后应重新调用 `GetChatSessionList` 完整拉取会话列表
- Qt 类型边界：能够确认申请处理应解析 `FriendAddProcessRsp`，课程 Qt 错误地解析为 `FriendAddRsp`
- 异步分层：能够列出网络层、Protobuf 层、业务层、契约层、本地缓存层和通知层六层检查
- 验收结论：学习门槛通过；先提交并推送学习记录，再创建 `feature/friend-proto` 实现 canonical 协议、CMake 接线和契约测试

### 2026-08-06 - Codex - `friend` 好友管理 RPC 协议初版

- 分支与基线：`feature/friend-proto`，基线为已提交并推送的学习验收节点 `master@7d04118`
- 协议文件：新增 `proto/rpc/friend.proto`；去掉注释和空白后与老师服务端固定提交 `0238559` 完全一致
- 生成接线：新增 `im_rpc_friend_proto` / `im::rpc_friend_proto`，使用 `rpc/` 与顶层 `proto/` 两个查找根、Protobuf 3.12.4 optional 实验开关，并显式依赖和链接 `im::base_proto`
- 测试范围：按用户“少而精”的反馈保留 4 项核心契约测试；统计锁定 19 个消息、73 个字段、21 个 optional、6 个 repeated 和 9 个 RPC，并覆盖关键字段号、代表性 presence、申请处理响应类型、成功空搜索、列表顺序与重复、嵌套会话、业务非法组合和截断解析失败
- 关键边界：测试证明 `FriendAddProcessRsp` 被错误解析成 `FriendAddRsp` 时可能在线格式层成功但会把新会话 ID 误读成事件 ID；普通 `agree=false` 与未设置在线上不可区分；显式 optional 只产生 synthetic oneof，不代表协议声明了真实 oneof
- 精简说明：删除 73 条字段逐项硬编码和同类响应的重复往返，只保留协议骨架、关键语义及成功/失败/边界路径，降低后续阅读和维护成本
- 精简复审：补齐身份 optional presence，并为关键字段查找增加判空后，Protobuf 3.12.4/GTest API 与断言稳定性复审无必须修正项
- Windows 静态验证：canonical schema、19/73/21/6/9 统计、CMake 标记、4 个 TEST 与 4 条简体中文函数尾注释、括号花括号及尾随空白检查通过；补齐身份 presence 与字段判空后，测试文件由 803 行降至 289 行
- 本地限制：Windows 当前缺少 CMake、Ninja、protoc 和生成头文件，尚未配置、编译或运行 CTest；77 项只是 73 项 Linux 基线上新增 4 项后的待验证预期
- 业务边界：未实现好友服务，未接入 MySQL/ODB、Elasticsearch、Etcd、Redis、网关、WebSocket 或 Qt 工程，也未安装新依赖
- 下一步：用户按建议顺序阅读协议、生成接线和测试并完成代码理解验收，再由 Codex 提交推送功能分支并给出 Ubuntu 22.04 正式验收命令

### 2026-08-06 - 用户 - `friend` 协议代码阅读验收与节奏调整

- 构建理解：能够说明 `target_link_libraries` 用于链接所需库；已补充说明 `add_dependencies` 负责生成先后，链接目标还传播头文件路径与依赖符号
- 分层理解：能够区分自加好友由业务层拒绝，截断载荷由 Protobuf 解析器拒绝
- 验收结论：精简版代码阅读门槛通过，由 Codex 提交推送功能分支并提供预计 77 项 Linux 验收命令
- 节奏调整：后续默认只讲关键链路、提 1～2 个理解题，并保留 3～4 项高价值测试；除高风险兼容协议外，不再逐字段堆叠 GTest

### 2026-08-06 - 用户 - `friend` 协议 Ubuntu Linux 验收

- 分支与代码提交：`feature/friend-proto@c6c52ac`；最终状态显示与 `origin/feature/friend-proto` 同步且无跟踪文件改动
- 验证方式：执行项目正式验证脚本并回传最终输出与退出码
- 验证结果：CTest 77/77 通过，0 个失败，总测试时间 0.67 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试
- 回归结论：新增 4 项好友协议契约测试全部通过，此前 73 项基础、RPC 与已完成公共协议测试未回退

### 2026-08-06 - Codex - `friend` 协议 fast-forward 合并

- 来源分支：`feature/friend-proto`，好友协议代码节点为 `c6c52ac`，并包含本次 Linux 验收记录
- 合并前基线：`master/origin/master@7d04118`
- 合并方式：核对祖先关系后执行 `git merge --ff-only feature/friend-proto`，再推送 `master`
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：好友 RPC 协议闭环完成；下一项唯一任务切换为精简学习 `notify` 实时通知协议

### 2026-08-07 - Codex - `notify` 原始协议与实时推送链学习说明

- 启动基线：`master/origin/master@8933cc5`；跟踪文件干净，仅有受保护的用户私人未跟踪文件 `myrealize.md`
- 权威来源：只读核对老师固定提交 `0238559` 的服务端/Qt `notify.proto`、网关通知发送点以及 Qt `QWebSocket`、`NetClient` 和 `DataCenter` 接收链
- 协议统计：两端 schema 去除注释和空白后完全一致，均为 6 个 message、13 个字段、1 个 optional、1 个含 5 分支的 oneof、1 个含 5 个值的 enum，且没有 service/RPC
- 通知方向：网关在好友申请、申请处理、新会话、新消息和删除好友业务成功后，仅向相关在线用户尽力发送二进制 `NotifyMessage`
- 关键边界：HTTP 业务成功不保证通知送达；普通 enum 默认值与空 oneof、类型/oneof 不匹配仍可能成功解析；课程 Qt 未检查反序列化结果与 oneof 分支，且没有确认、离线补发或重连恢复闭环
- Qt 初学者说明：将接收链压缩为 `binaryMessageReceived → deserialize → handleWsResponse → DataCenter 缓存/信号 → Widget 槽函数`
- 修改范围：新增 `docs/notify-protocol.md`，同步 `TASKS.md`、`README.md`、`docs/course-roadmap.md` 和 `docs/account-handoff.md`；未修改协议、CMake、测试或业务代码，未安装依赖，未创建实现分支
- 下一步：用户回答学习说明中的 2 个理解题；简短纠正后即可进入 3 项核心契约测试的实现，不重复逐字段考试

### 2026-08-07 - 用户 - `notify` 协议学习验收

- 契约边界：能够说明 Protobuf 只验证线格式，不检查 `notify_type` 与 oneof 的业务一致性，矛盾组合应由接收端契约/业务层拒绝
- 恢复边界：能够说明 HTTP 业务成功不等于对方界面同步；接收者离线或 Qt 缓存未加载时，应重新拉取好友、会话或消息列表恢复权威状态
- 验收结论：学习门槛通过，直接进入 canonical 协议、CMake 接线和 3 项核心契约测试，不再追加问答

### 2026-08-07 - Codex - `notify` 实时通知协议初版

- 分支与基线：`feature/notify-proto`，基于本地学习/交接文档节点 `fd54aff`；该基线因外发安全审批尚未推送，`origin/master` 仍为 `8933cc5`
- 协议文件：新增 `proto/rpc/notify.proto`；去掉注释和空白后与老师服务端固定提交 `0238559` 完全一致
- 生成接线：新增 `im_rpc_notify_proto` / `im::rpc_notify_proto`，使用 `rpc/` 与顶层 `proto/` 两个查找根、Protobuf 3.12.4 optional 实验开关，并显式依赖和链接 `im::base_proto`
- 测试范围：严格保留 3 项，覆盖 6 个消息/13 个字段/5 个枚举值、optional 和 oneof 标签，五种通知与嵌套公共结构往返、oneof 覆盖，以及空分支/类型错配/截断载荷边界
- 关键结论：普通枚举默认值为好友申请，而 oneof 可以未设置；类型与分支错配仍能解析，后续接收端必须组合校验；截断的非空嵌套载荷由 Protobuf 解析器拒绝
- 静态验证：canonical 归一化比较通过；`git diff --check`、CMake 目标/依赖标记、3 个 TEST、3 条简体中文函数尾注释和括号花括号检查通过
- 本地限制：Windows 缺少 CMake、Ninja 和 protoc，未配置、编译或运行 CTest；新增后的 80 项仅为待 Ubuntu 验证的预期值
- 业务边界：未实现 WebSocket、网关、通知校验器、确认重试、离线补发或 Qt 工程，也未安装依赖
- 下一步：用户按建议顺序阅读协议、CMake 和 3 项测试；理解后由 Codex 精确提交，在获得明确外发授权后推送功能分支并给出 Ubuntu 22.04 验收命令

### 2026-08-07 - 用户 - `notify` 协议代码阅读验收与外发授权

- 默认值理解：能够说明空 `NotifyMessage` 虽可解析且枚举默认值为好友申请，但 oneof 为 `NOT_SET` 说明没有实际载荷，必须由接收端拒绝
- 验收结论：精简代码阅读通过，不再追加理解题；由 Codex 精确提交并提供 Ubuntu 22.04 正式验收命令
- 外发授权：用户明确允许把本地文档节点 `fd54aff` 及基于它的 `feature/notify-proto` 推送到 `origin` 私有 Gitee，并知悉交接文档包含本机路径和协作信息

### 2026-08-07 - 用户 - `notify` 协议 Ubuntu Linux 验收

- 分支与代码提交：`feature/notify-proto@4b3f884`；最终状态显示与 `origin/feature/notify-proto` 同步且无跟踪文件改动
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 80/80 通过，0 个失败，总测试时间 0.69 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 与 `config` 标签各包含 8 项测试
- 回归结论：新增 3 项通知协议契约测试全部通过，此前 77 项基础、RPC 与已完成公共协议测试未回退

### 2026-08-07 - Codex - `notify` 协议 fast-forward 合并

- 来源分支：`feature/notify-proto`，通知协议代码节点为 `4b3f884`，并包含本次 Linux 验收记录
- 合并前基线：`master/origin/master@fd54aff`
- 合并方式：核对祖先关系后执行 `git merge --ff-only feature/notify-proto`，再推送 `master`
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：WebSocket 通知协议闭环完成；阶段 1 仅剩网关 HTTP 路径/Qt 公共协议生成入口整理，下一项唯一任务建议为网关协议整理

### 2026-08-07 - Codex - 网关协议整理学习说明

- 启动基线：`master/origin/master@d897e2e`，其中通知协议代码节点为 `4b3f884`（Linux 80/80 验收通过）
- 权威来源：只读核对老师固定提交 `0238559` 的服务端网关源码、`gateway.proto`、配置与 Qt `NetClient`
- 网关契约：HTTP 9000 + WebSocket 9001；实际注册 28 条路由，注释声明 30 条（缺随机验证码与好友信息两条）
- 统一模板：反序列化 → Redis 鉴权并覆盖 `user_id` → Etcd 选节点 → brpc 转发 → 序列化响应
- WebSocket：`ClientAuthenticationReq` 鉴权 → uid↔连接映射 → 60s ping → 断开清理会话/状态/连接三项
- 通知推送：五类通知全部在网关处理器内查询目标 uid 的在线连接，无连接即跳过（尽力而为）
- Qt 对应：`sendAuth`、`sendHttpRequest`、`handleHttpResponse` 四层检查、`handleWsResponse` 五类分支
- 修改范围：新增 `docs/gateway-protocol.md`，同步 `TASKS.md`、`README.md`、`docs/course-roadmap.md` 和 `docs/account-handoff.md`；未修改协议、CMake、测试或业务代码，未创建实现分支，未安装依赖
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未修改、未暂存
- 下一步：用户阅读整理说明并回答 2 个理解题；通过后提交并推送整理记录，阶段 1 收尾

### 2026-08-07 - 用户 - 网关协议整理学习验收

- 身份覆盖：能够说明客户端提交的 `user_id` 不可信，网关必须用 Redis `session_id→uid` 覆盖，否则客户端可伪装他人身份
- 通知边界：能够说明网关对不在线的目标用户直接跳过推送；HTTP `success=true` 只代表业务受理成功，通知送达还需目标在线、WebSocket 可用且 Qt 本地缓存正确加载
- 验收结论：学习门槛通过；由 Codex 提交并推送网关协议整理记录，阶段 1 收尾

### 2026-08-07 - Codex - 网关协议整理提交

- 提交节点：`master@4248456`，推送后 `origin/master` 同步
- 提交内容：新增 `docs/gateway-protocol.md`，同步 `TASKS.md`、`README.md`、`docs/course-roadmap.md`、`docs/account-handoff.md`（5 个文件，+169/-50）
- 阶段结论：阶段 1 公共协议（`base`/`user`/`file`/`speech`/`transmite`/`message`/`friend`/`notify` + 网关整理）全部闭环；下一项唯一任务为 Qt 公共协议生成入口
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未修改、未暂存

### 2026-08-07 - Codex - Qt 生成入口学习核对

- 启动基线：`master/origin/master@3c0ab70`（网关协议整理收尾）
- 权威来源：老师固定提交 `0238559` 的 Qt 工程 `ChatClient/CMakeLists.txt` 与 9 个 proto，对比服务端 `code/server/proto/`
- 老师写法：`file(GLOB "./proto/*.proto")` + `qt_add_protobuf`，Qt 端有独立协议副本目录
- 边界差异：Qt 端协议是服务端外部子集；`GetMultiUserInfo` 仅服务端有；命名（`speech_recognition`/`speech` 等）、optional 存在性（`speech`/`file`/`friend`）、容器（批量文件 Qt=repeated、服务端=map）存在真实差异；`notify.proto` 可共用
- 修改范围：新增 `docs/qt-proto-entry.md`，同步任务/路线文档；未修改协议、CMake、测试或业务代码，未创建 Qt 工程代码，未安装依赖
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未修改、未暂存
- 下一步：用户阅读学习说明并回答理解题、确认实现方案（协议范围与验收方式）

### 2026-08-07 - Codex - Qt 生成入口骨架落地

- 方案确认：用户选择"全部 9 个"协议副本 + "先静态核对"；确认任务性质为"服务器给客户端的接口在 Qt 侧的协议契约层"
- 落地内容：`client/qt/CMakeLists.txt`（`qt_add_protobuf` 生成入口，`im_qt_proto` 静态协议库）+ `client/qt/proto/` 9 个协议副本（与老师固定提交 `0238559` 逐行一致，LF 规范化验证通过）
- 边界核对：不含服务端内部接口（无 `GetMultiUserInfo`）；批量文件响应为 `repeated`（非 `map`）；`speech` 的 `errmsg`/`recognition_result` 为普通字段；`gateway.proto` 含 `ClientAuthenticationReq/Rsp` 双消息
- 构建解耦：根 CMake 不 `add_subdirectory(client/qt)`，无 Qt6 环境不影响服务器构建；`/build/` 已在 `.gitignore`
- 待办：用户回答 2 个理解题完成学习验收；Qt6 环境就绪后正式构建验证
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-07 - 用户 - Qt 生成入口学习验收

- 内外边界：能够说明 Qt 端协议与服务端在文件命名、optional 存在性、容器类型上的差异，以及 `GetMultiUserInfo` 等内部接口不能给客户端使用
- 复用入口：能够说明 `file(GLOB)` + `qt_add_protobuf` 把生成步骤固化，之后加 `.proto` 文件即可自动生成，无需再改 CMake
- 验收结论：学习门槛通过；阶段 1 公共协议与 Qt 生成入口全部闭环

### 2026-08-07 - Codex - UUID 生成模块学习核对

- 启动基线：`master/origin/master@678a1ad`（阶段 1 收尾）
- 权威来源：老师固定提交 `0238559` 的 `code/server/common/utils.hpp` 与各服务使用点
- 老师实现：`uuid()` 输出 `xxxxxxxx-xxxxxxxx-xxxx`（12 位随机 16 进制 + 4 位原子计数器 16 进制），`vcode()` 4 位随机数字；无第三方依赖，header-only
- 使用点：`user_id`、`session_id`、`chat_session_id`、`file_id`、`event_id`、`request_id` 均由 `uuid()` 生成
- 边界：进程内唯一（原子计数器），跨进程/服务不保证全局唯一，唯一性依赖 48 位随机部分
- 修改范围：新增 `docs/uuid-id.md`，同步任务/路线文档；未修改协议、CMake、测试或业务代码，未创建实现代码，未安装依赖
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：用户阅读学习说明并回答理解题；通过后实现 `common/id/` 与测试

### 2026-08-07 - 用户 - UUID 生成模块 Linux 验收

- 结果：CTest 83/83，0 失败，总耗时 0.93 秒，退出码 0
- 新增：3 项 UUID 测试（`UuidTest` 格式与进程内唯一性、`VerificationCodeTest` 4 位数字）；基线由 80 提升至 83
- 结论：UUID/ID 生成模块验收通过，阶段 2 第一项闭环

### 2026-08-07 - Codex - Etcd 注册发现模块实现与修复

- 分支：`feature/etcd-discovery`；提交链：`1c47736`（实现）→ `d72caf6`（源码编译适配）→ `cbe6642`（链接修复）
- 实现：`common/etcd/` `im::etcd::Registry`（3 秒租约注册、析构撤销）+ `im::etcd::Discovery`（ls 全量 + Watch 增量、PUT/DELETE 回调）
- 测试：`tests/etcd_registry_discovery_test.cpp` 3 项（全量发现、增量上线、租约撤销下线），Etcd 不可达时跳过
- 环境适配：Ubuntu 22.04 无 `libetcd-cpp-api-dev`，改为源码编译 etcd-cpp-apiv3 0.15.4（/usr/local）；`find_package(etcd-cpp-api CONFIG)` 携带 cpprest/grpc/openssl/protobuf 传递依赖，解决 pplx 符号 DSO 缺失
- 脚本：`verify_project_brpc.sh` 增加 `IM_ENABLE_ETCD=ON`、依赖检测与临时 Etcd 自动拉起/清理
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-07 - 用户 - Etcd 注册发现模块 Linux 验收

- 结果：CTest 86/86，0 失败，总耗时 9.45 秒（etcd 3 项 8.49 秒），退出码 0
- 新增：3 项 Etcd 集成测试；基线由 83 提升至 86
- 结论：Etcd 注册发现模块验收通过，阶段 2 第二项闭环

### 2026-08-07 - Codex - Etcd 注册发现模块 fast-forward 合并

- 来源分支：`feature/etcd-discovery@a248049`，其中协议代码节点为 `cbe6642`，包含实现与链接修复
- 合并方式：`git merge --ff-only feature/etcd-discovery`，随后推送 `master`
- 保留文件：`myrealize.md` 未读取、未暂存、未提交
- 阶段结论：Etcd 注册发现模块闭环；当前唯一任务切换为 brpc Channel 管理

### 2026-08-07 - Codex - brpc Channel 管理模块实现与修复

- 分支：`feature/channel-manager`；提交链：`382516f`（实现）→ `a58e8cb`（gtest 头 + 初始化顺序）→ `81f8e18`（return 笔误）
- 实现：`common/channel/include/im/rpc/channel.h` header-only，对齐老师 `channel.hpp`：`im::rpc::ServiceChannel`（append/remove/RR choose，双结构）+ `im::rpc::ServiceManager`（declared 关注过滤、上下线回调、getServiceName 归一 key）
- 测试：`tests/channel_manager_test.cpp` 3 项（起真实 echo server：生命周期与轮转、关注过滤、未知服务取空），自定义 main 初始化日志
- 接线：根 CMake `IM_ENABLE_BRPC` 门控内 `add_subdirectory(common/channel)`；`im_channel` INTERFACE 库依赖 `im::logging` + `brpc::brpc`
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-07 - 用户与 Codex - brpc Channel 管理模块 fast-forward 合并

- 来源分支：`feature/channel-manager`，实现节点 `382516f`，含两次修复与本次验收记录
- 合并方式：`git merge --ff-only feature/channel-manager`，随后推送 `master`
- 保留文件：`myrealize.md` 未读取、未暂存、未提交
- 阶段结论：brpc Channel 管理模块闭环，阶段 2 前三项公共模块完成；当前唯一任务切换为统一服务骨架

### 2026-08-07 - Codex - 统一服务骨架学习说明

- 启动基线：`master/origin/master@5994da4`（Channel 模块闭环，CTest 89/89）
- 权威来源：老师固定提交 `0238559` 的 6 个业务服务与网关启动模板（`user_server.cc`/`speech_server.hpp` 等）
- 学习说明：新增 `docs/service-skeleton.md`：统一启动模板、Builder 三对象、gflags 参数总表、`base_service + instance_name` 注册 key、`RunUntilAskedToQuit` 优雅退出与 Registry 析构撤销租约
- 同步范围：`docs/service-skeleton.md`、`TASKS.md`；未修改协议、CMake、测试或业务代码，未创建实现代码，未安装依赖
- 保留文件：`myrealize.md` 未读取、未修改、未暂存

### 2026-08-07 - 用户 - 统一服务骨架学习验收

- Builder 好处：main 精简、可读性高、错误率低；补全为"构造顺序与校验集中在 Builder，`build()` 保证返回完整可用对象，可复用"
- 优雅退出：`RunUntilAskedToQuit` 收到 SIGINT/SIGTERM 后返回 → main 结束 → 对象逐级析构 → Registry 析构撤销 Etcd 租约 → 其他服务 Watch 到 DELETE 自动下线
- 验收结论：学习门槛通过，进入 `common/service/` 实现

### 2026-08-07 - Codex - 统一服务骨架模块实现

- 分支：`feature/service-skeleton`；提交链：`f4bd837`（学习说明）→ 本次实现
- 实现：`common/service/` `im::service::ServerBuilder`（`make_rpc_server(service, port, timeout, num_threads)`/`make_registry_object`/`build` 完整性校验）+ `Server`（`Start`=RunUntilAskedToQuit、`Stop`、析构先 Stop 再撤销租约）+ 统一 gflags（`options.cpp` DEFINE、各服务 DECLARE）+ `BuildServiceKey`/`InitFromFlags`
- 测试：`tests/service_skeleton_test.cpp` 4 项（构建注册与 RPC 成功、Stop 后 RPC 失败且析构撤销租约、build 缺模块返回空指针、key 拼接边界），自定义 main 初始化日志
- 接线：根 CMake `IM_ENABLE_BRPC AND IM_ENABLE_ETCD` 时 `add_subdirectory(common/service)`；tests 新增 `im_service_tests`（标签 brpc/rpc/etcd/service）；验证脚本提示同步
- 静态验证：`git diff --check` 通过；函数简体中文尾注释与 `_` 前缀命名核对通过
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：Ubuntu 22.04 正式验收（预期 CTest 93/93）并 fast-forward 合并

### 2026-08-07 - 用户 - 统一服务骨架模块 Linux 验收

- 分支与代码提交：`feature/service-skeleton@7c546e5`；最终状态与 `origin/feature/service-skeleton` 同步
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 93/93 通过，0 个失败，总测试时间 17.25 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 15 项、`config` 8 项、`etcd` 3 项
- 回归结论：新增 4 项服务骨架测试全部通过，此前 89 项基础、RPC、协议、UUID、Etcd 与 Channel 测试未回退
- 阶段结论：统一服务骨架模块验收通过，阶段 2 公共模块（UUID/ID、Etcd、Channel、服务骨架）全部闭环；剩余工作是提交本验收记录并 fast-forward 合并

### 2026-08-07 - 用户 - 可替换语音识别模拟服务学习验收

- 问题 1（ASRClient 抽象注入的作用）：通过构造抽象基类、继承基类注入可替换实现，RPC 层只依赖 `AsrClient`，换真实 SDK 时只改注入的实现类
- 问题 2（handler 注入的意义）：可测试的情况更多、更贴近真实平台行为；成功、外部失败、超时、非法音频四个边界靠测试里填写不同的处理函数控制
- 明确确认：本次任务不需要获取语音 SDK，真实 SDK 留待阶段 3 末尾核心链路稳定后接入
- 验收结论：学习门槛通过，进入 `common/speech/` 与 `services/speech/` 实现

### 2026-08-07 - 用户 - 文件存储服务学习验收

- 问题 1（封装 LocalFileStorage 并注入的好处）：将来更改方便、解耦度高，与语音服务 `AsrClient` 同一思路，可替换为对象存储
- 问题 2（区分零字节文件与缺失）：`Get` 通过返回 `bool` 说明文件对象是否存在，配合内容与 err 让 RPC 层区分"零字节文件"（true + 空内容）与"文件缺失"（false + err）
- 验收结论：学习门槛通过，进入 `common/storage/` 与 `services/file/` 实现

### 2026-08-07 - Codex - 文件存储服务模块实现

- 分支：`feature/file-storage-service`；提交链：`6af748b`（学习说明）→ 本次实现
- 实现：`common/storage/`（`im::storage::LocalFileStorage`：构造 mkdir + 规范化末尾斜杠、`Put` 用 `im::id::Uuid()` 生成文件 ID、`Get` 返回 bool + 内容 + err 区分缺失与零字节文件、`IsValidFileId` 校验 UUID 格式拒绝路径穿越）；`services/file/`（`FileServiceImpl` 对齐老师 Get/Put Single/Multi 四个 RPC + `main` 复用 `im::service` 统一骨架 + 服务特有 gflags `storage_path` + `conf/file_server.conf` 对齐老师端口 10002 与 key）
- 测试：`tests/file_service_test.cpp` 5 项（成功往返 + 目录规范化、缺失文件、非法文件 ID 安全边界、零字节空文件、RPC 单/批量上传下载往返 + 256KB 大小边界 + 缺失下载失败），自定义 main 初始化日志
- 接线：根 CMake `IM_ENABLE_BRPC AND IM_ENABLE_ETCD` 块加 `common/storage`、`services/file`；tests 新增 `im_file_tests`（标签 brpc/rpc/etcd/file）
- 静态验证：`git diff --check` 通过；修复空内容写入 `write(nullptr, 0)` 未定义行为隐患；函数简体中文尾注释与 `_` 前缀命名核对通过
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：Ubuntu 22.04 正式验收（预期 CTest 103/103）并 fast-forward 合并

### 2026-08-07 - 用户 - 文件存储服务模块 Linux 验收

- 分支与代码提交：`feature/file-storage-service`，提交链 `6af748b` + `08b6e3d` + `04177d6`（补实现 `StoragePath`）；最终状态与 `origin/feature/file-storage-service` 同步
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 103/103 通过，0 个失败，总测试时间 22.22 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 25 项、`config` 8 项、`etcd` 3 项
- 回归结论：新增 5 项文件服务测试全部通过，此前 98 项基础、RPC、协议、UUID、Etcd、Channel、服务骨架与语音服务测试未回退
- 阶段结论：文件存储服务验收通过，阶段 3 低依赖服务（语音模拟、文件存储）闭环；剩余工作是提交本验收记录并 fast-forward 合并

### 2026-08-07 - Codex - 可替换语音识别模拟服务模块实现

- 分支：`feature/speech-mock-service`；提交链：`859344f`（学习说明）→ 本次实现
- 实现：`common/speech/`（`im::speech::AsrClient` 纯虚接口 + `MockAsrClient` 注入 `RecognizeHandler` 模拟成功/外部失败/超时/非法音频四边界，默认空音频非法、非空音频返回固定文本）；`services/speech/`（`SpeechServiceImpl` 对齐老师 RPC 逻辑 + `main` 复用 `im::service` 统一骨架 + `conf/speech_server.conf` 对齐老师端口 10001 与 key）
- 测试：`tests/speech_service_test.cpp` 5 项（Mock 成功/外部失败/超时/默认非法音频 + RPC 集成成功与失败两路径），自定义 main 初始化日志
- 接线：根 CMake `IM_ENABLE_BRPC AND IM_ENABLE_ETCD` 块加 `common/speech`、`services/speech`；tests 新增 `im_speech_tests`（标签 brpc/rpc/etcd/speech）
- 静态验证：`git diff --check` 通过；函数简体中文尾注释与 `_` 前缀命名核对通过
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：Ubuntu 22.04 正式验收（预期 CTest 98/98）并 fast-forward 合并

### 2026-08-07 - 用户 - 可替换语音识别模拟服务模块 Linux 验收

- 分支与代码提交：`feature/speech-mock-service`，提交链 `859344f` + `43e7041`；最终状态与 `origin/feature/speech-mock-service` 同步
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 98/98 通过，0 个失败，总测试时间 17.31 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 20 项、`config` 8 项、`etcd` 3 项
- 回归结论：新增 5 项语音服务测试全部通过，此前 93 项基础、RPC、协议、UUID、Etcd、Channel 与服务骨架测试未回退
- 阶段结论：可替换语音识别模拟服务验收通过，阶段 3 第一项闭环；剩余工作是提交本验收记录并 fast-forward 合并

### 2026-08-07 - 用户 - ODB/MySQL 用户数据层 Linux 验收

- 分支与代码提交：`feature/user-odb-mysql`，提交链 `39157c1`（学习说明）+ `b6cfdb3`（实现）+ `e9cc96e`（移除 `db->schema()` 弱断言）+ `001dc2e`（`user.hxx` 限定名改 `::odb`）+ `024a214`（嵌入式 schema 建表补事务）；最终状态与 `origin/feature/user-odb-mysql` 同步
- 环境：Ubuntu 22.04、ODB 2.4.0（apt 安装）、GCC 11.4.0，构建并发为 2
- 验证命令：`bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=2 bash scripts/linux/verify_project_brpc.sh`、`echo $?`
- 验证结果：CTest 107/107 通过，0 个失败，总测试时间 18.14 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 25 项、`config` 8 项、`etcd` 3 项、`odb` 4 项
- 回归结论：新增 4 项 ODB 数据层测试全部通过（2 项真实 MySQL 集成因未设 `IM_MYSQL_*` 环境变量显示 Skipped，属正常），此前 103 项基础、RPC、协议、公共模块与低依赖服务测试未回退
- 修复记录：`odb::database` 2.4 无 `schema()` 成员，删除弱断言；`im::odb` 命名空间遮蔽 `im::user` 内的全局 `odb`，`user.hxx` 的 `friend class odb::access` 与 5 个 `odb::nullable` 改为 `::odb::` 全局限定；嵌入式 schema 建表补事务
- 阶段结论：阶段 4 第一项（ODB 编译链路、MySQL 连接池、用户实体）验收通过

### 2026-08-07 - Codex - ODB/MySQL 用户数据层 fast-forward 合并

- 来源分支：`feature/user-odb-mysql`，合并前基线 `master/origin/master@13e2120`
- 合并方式：核对祖先关系后执行 `git merge --ff-only feature/user-odb-mysql`，随后推送 `master`
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未暂存、未提交
- 阶段结论：ODB/MySQL 用户数据层闭环；当前唯一任务切换为阶段 4 第二项：独立验证 Elasticsearch 客户端与用户索引

### 2026-08-08 - Codex - Elasticsearch 客户端与用户索引实现

- 分支：`feature/user-es`；课程依据：老师仓库固定提交 `0238559` 的 `data_es.hpp`、`icsearch.hpp` 与用户服务 `es_host` 接线
- 实现：`ESClientFactory`（节点校验、末尾斜杠、2 秒连接/6 秒请求超时）与 `UserIndex`（真正的 `PUT /{index}` 建索引、uid 文档 ID 写入/覆盖、手机号/uid 精确搜索、中文昵称分词搜索、排除列表、响应转 `User`）；同一 `UserIndex` 对固定版本 elasticlient 的请求加锁，避免并发共享客户端的数据竞争
- 兼容性修正：去掉 keyword 的非法 analyzer、用 `index:false` 代替标量字段非法 enabled、查询直接使用 keyword 字段而非不存在的 `.keyword` 子字段；不改变老师五字段结构与 `AppendData(uid, phone, nickname, description, avatar_id)` 顺序
- 测试：2 项纯 JSON/输入边界 + 2 项真实 ES 集成；真实测试使用 PID+纳秒唯一索引、精确删除、显式 refresh，并覆盖同客户端并发写入、中文搜索、排除、同 uid 覆盖、缺失索引、空结果与空关键字
- 接线：`IM_ENABLE_ES` 默认关闭；显式开启时要求同一固定前缀的 elasticlient 2.1.0 + CPR 1.5.1 共享库、JsonCpp、ODB 用户实体，并新增 `im_es_tests` 标签 `es;elasticsearch`
- 静态验证：新增生产源和测试均通过 C++17 + 固定 elasticlient 真实头文件的 `-fsyntax-only`；`bash -n`、`git diff --check` 与 ES=ON（含测试目标）的全新 CMake 配置通过；正式依赖编译和真实 ES 请求留待 Ubuntu
- 保留文件：`myrealize.md` 未读取、未修改、未暂存
- 下一步：Ubuntu 22.04 安装固定依赖与 Elasticsearch 7.17.21 + 同版本 IK，执行正式脚本，预期 CTest 111/111 且两项 ES 集成不得 Skip

### 2026-08-09 - 用户 - Elasticsearch 客户端与用户索引 Linux 验收

- 分支与代码提交：`feature/user-es@f128c87`；课程固定 Elasticsearch 7.17.21、IK 7.17.21、elasticlient 2.1.0（提交 `d68e30e`）与 CPR 1.5.1
- 环境：Ubuntu 22.04、GCC 11.4.0、2 核约 1.9 GiB 内存；Elasticsearch 堆限制为 512 MiB，构建并发为 1
- 验证命令：设置 `IM_ES_HOST` 与 `IM_MYSQL_*` 后执行 `bash -n scripts/linux/verify_project_brpc.sh`、`IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh` 并核对退出码
- 验证结果：CTest 111/111 通过，0 个失败，总测试时间 23.44 秒；验证脚本退出码为 `0`
- 标签结果：`brpc` 25 项、`config` 8 项、`etcd` 3 项、`odb` 4 项、`es` 4 项；脚本已强制实测 Elasticsearch 7.17.21 与 `ik_max_word`，两项真实 ES 集成测试未 Skip
- 回归结论：新增 4 项 ES 用户索引测试全部通过，此前 107 项基础、RPC、协议、公共模块、低依赖服务与 ODB/MySQL 数据层测试未回退
- 安装修复：旧 elasticlient CMake 将 JsonCpp imported target 名泄漏为 `-ljsoncpp_lib`；清理构建缓存、禁用 lowercase JsonCpp config 并显式传入 `/usr/include/jsoncpp` 与 `/usr/lib/x86_64-linux-gnu/libjsoncpp.so` 后成功构建，动态链接无 `not found`
- 阶段结论：Elasticsearch 客户端与用户索引的代码及 Linux 技术验收门槛关闭；剩余工作是提交本记录并 fast-forward 合并

### 2026-08-09 - Codex - Elasticsearch 客户端与用户索引 fast-forward 合并

- 来源分支：`feature/user-es@8bef145`；合并前 `master/origin/master@42d4139`，功能分支仅领先 3 个提交且远端 master 无独有提交
- 合并方式：刷新远端引用并核对祖先关系后执行 `git merge --ff-only feature/user-es`，随后推送 `master`
- 合并节点：`8bef145`，包含学习说明、实现、111/111 验收记录和已在 Ubuntu 实测的 JsonCpp 链接修正命令
- 保留文件：未跟踪的用户文件 `myrealize.md` 未读取、未修改、未暂存、未提交
- 阶段结论：Elasticsearch 客户端与用户索引技术闭环；理解题仍保留为未回答事实但不伪造答案，当前唯一任务切换为 Redis 会话与在线状态的课程只读核对
