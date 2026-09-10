# Qt-8 好友列表、用户搜索与发送申请学习说明

> 阶段状态：用户已确认并验收 `1A + 2A`。Qt-8 实现、Windows CTest 15/15、双账号好友搜索、用户详情、成功/重复申请、成功空搜索和跨账号状态隔离均已通过；服务器与协议未修改，Ubuntu 稳定基线仍为 CTest 241/241。本文不复制课程完整实现，也不记录账号、手机号、验证码或 Session。

## 1. 本阶段在系统中的位置

Qt-8 是客户端第一次接入好友域。它复用已经完成的认证、WebSocket Ready、HTTP/Protobuf 公共层和个人资料状态，只调用三条受保护的 HTTP 路由：

```text
登录成功 -> WebSocket 鉴权 Ready
  -> 获取好友列表 -> 展示好友模型 -> 打开好友详情
  -> 输入搜索词 -> 搜索候选用户 -> 打开候选详情 -> 发送好友申请
```

本阶段明确不做：好友申请列表与同意/拒绝、删除好友、好友通知驱动更新、单聊/群聊会话和消息。它们分别留给 Qt-9 至 Qt-11。

## 2. 老师固定提交中的课程事实

老师客户端的相关调用链是：

- `MainWidget` 在初始化时调用 `loadFriendList()`，通过 `DataCenter` 缓存或网络加载好友；切到好友标签时，把每位好友手工创建成 `FriendItem`。
- 主窗口的加号或搜索框打开 `AddFriendDialog`；用户点击搜索按钮后，`DataCenter::searchUserAsync()` 调用 `NetClient::searchUser()`。
- `NetClient` 分别访问 `/service/friend/get_friend_list`、`/service/friend/search_friend` 和 `/service/friend/add_friend_apply`，成功后把列表写回 `DataCenter` 并发信号通知页面。
- 搜索结果显示头像、昵称、签名和“添加好友”按钮；`UserInfoWidget` 展示头像、用户 ID、昵称、手机号，并依据好友列表决定申请、发消息和删除按钮是否可用。
- 课程实现收到点击后会立即把按钮禁用并显示“已申请”，而不是等待服务器成功响应；搜索列表也没有请求代际，较早的响应可能覆盖较新的关键词。

课程页面提供了需要实现的功能形状，但 `QList + 手工增删 QWidget`、全局 `DataCenter` 和“点击即成功”不是本项目必须照搬的结构。

## 3. 当前协议与服务器真实语义

| 操作 | 请求关键字段 | 成功结果 | 当前服务器边界 |
|---|---|---|---|
| `GetFriendList` | 客户端只填 `session_id`；公共层补 `request_id` | `repeated UserInfo friend_list` | 网关覆盖可信 `user_id`；好友 ID 去重并按 ID 稳定排序；资料补全失败会使整批失败，不伪装为空列表 |
| `FriendSearch` | `session_id + search_key` | `repeated UserInfo user_info` | 搜索用户 ID、手机号和昵称；排除自己与现有好友；成功空列表代表“没有结果”，关系库或 ES 故障是失败 |
| `FriendAdd` | `session_id + respondent_id` | `notify_event_id` | 已是好友、同方向申请重复和存储故障会失败；成功只代表申请事件已创建，不代表双方已成为好友 |

三条路由均经过 Redis Session 鉴权，客户端不能信任或填写公网身份 `user_id`。申请成功后，网关会尽力向在线被申请人推送通知，但推送是否送达不改变 HTTP 成功结果。

`UserInfo` 已经包含 `user_id`、昵称、签名、手机号和头像原始字节。好友列表和搜索响应本身已经提供详情所需字段，因此 Qt-8 不需要为“用户详情”新增 RPC，也不修改任何 Protobuf。

## 4. 当前 Qt 已有能力与缺口

已经具备：

- `ProtobufHttpClient` 统一生成请求 ID，并检查超时、HTTP、Protobuf、响应关联和业务错误；
- `AuthController` 持有内存 Session，`RealtimeController` 提供 Ready 与鉴权丢失状态；
- `ProfileController` 已示范可替换服务、请求代际、失败保留 Session 和页面重试；
- `AppWindow` 已能在登录后组装概览页，但当前页面仍是纵向链路验收界面，不是最终聊天主界面。

Qt-8 还缺少：

1. 好友域的数据结构与 `FriendService` 抽象；
2. 映射三条路由的 `FriendApi`；
3. 负责好友加载、搜索代际和申请状态的 `FriendController`；
4. 基于 `QAbstractListModel` 的好友/搜索结果模型；
5. 好友页、搜索对话框和只读用户详情对话框；
6. 登录切换或鉴权丢失时清空好友、搜索和本地申请状态的接线。

## 5. 推荐的 1A 最小结构

```text
FriendPage / FriendSearchDialog / UserDetailDialog
                    |
                    v
             FriendController
              /           \
     UserListModel       FriendService
                              |
                          FriendApi
                              |
                    ProtobufHttpClient
```

- `FriendUser`：保存详情所需的五个 `UserInfo` 字段；页面不直接依赖生成的 Protobuf 类型。
- `FriendService`：定义加载好友、搜索用户和发送申请三个异步接口，便于纯本地控制器测试。
- `FriendApi`：只负责字段映射和三条路由，不保存 UI 状态。
- `UserListModel`：用 reset model 一次性替换列表，避免页面手工管理大量子控件；用户 ID 作为稳定身份。
- `FriendController`：好友列表使用 Idle/Loading/Ready/Failed；搜索保存关键词与递增代际；申请按目标用户 ID 保存 Submitting/Succeeded/Failed。
- `FriendPage`：基础好友标签页负责列表状态、空态、失败重试和搜索入口；详情与搜索保持独立对话框。

好友列表在 WebSocket Ready 后首次加载；失败不清 Session，页面保留人工重试。退出登录或鉴权丢失时统一递增代际并清空全部好友域状态，避免跨账号串数据。

## 6. 搜索和申请的一致性规则

### 6.1 搜索

- 输入去除首尾空白后为空时不发请求，并显示初始提示；
- 文本变化后约 300 ms 发起防抖搜索，Enter 或搜索按钮可立即触发；
- 每次请求记录关键词和代际，只有最新代际可以替换模型；
- 成功空列表显示“未找到符合条件的用户”，不能显示成服务故障；
- 失败保留当前关键词并允许重试，不把旧结果冒充本次结果。

### 6.2 发送申请

- 只能从服务器返回的候选用户详情发起申请，因此正常 UI 不会构造自己或不存在的目标 ID；
- 请求在途时仅禁用当前目标的按钮，其他搜索结果仍可操作；
- 只有服务器明确成功后才显示“申请已发送”；失败时恢复按钮并展示服务器错误；
- 成功不会修改好友列表，因为好友关系要等对方在 Qt-9 处理申请后才成立；
- 当前登录期间可记住已成功申请的目标，避免重复点击；重新登录后清空，服务器仍是重复申请的最终裁决者。

## 7. 课程风险与本项目处理

| 风险 | 课程表现 | Qt-8 处理 |
|---|---|---|
| 点击被误当成成功 | 请求发出后立即显示“已申请” | 等待成功响应；失败恢复可操作状态 |
| 搜索响应乱序 | 全局结果可被旧响应覆盖 | 控制器代际只接纳最新关键词响应 |
| 空结果与故障混淆 | 页面没有明确空态/错误态 | 分开 Ready-empty 与 Failed，并提供重试 |
| 大列表控件膨胀 | 每条数据手工创建 QWidget | 使用 `QAbstractListModel + QListView` |
| 跨账号状态泄漏 | 全局缓存生命周期较长 | Session 变化或鉴权丢失时统一清空 |
| 手机号可见性 | 课程详情直接展示协议中的手机号 | Qt-8 保持课程功能等价；真正的隐私收敛需服务器协议另立阶段，不能靠只隐藏标签解决 |

## 8. 验收计划

Windows 自动测试控制为四组高价值场景：

1. `FriendApi`：三条路由和字段映射、空列表、业务失败与畸形响应；
2. `FriendController`：空/大好友列表、加载失败重试、旧 Session 回调失效；
3. 搜索状态：空关键词、无结果、失败重试、防抖与旧响应不能覆盖新响应；
4. 申请状态：成功后不加入好友、重复点击只发一次、失败恢复、切换账号清空状态。

UI 测试验证好友内容页、空态/错误态、搜索结果、详情对话框和申请按钮状态。Windows 全量门槛已由 12 个测试程序增加到 15 个；服务器和协议不变，因此 Linux 稳定基线仍是 241/241，不因 Qt-only 代码重复执行服务器编译。

真实联调至少使用两个账号验证：A 能搜索到非好友 B；A 发出申请后只显示已发送且好友列表不变；重复申请得到明确错误；空搜索有独立空态；关闭重开客户端后重新登录不会继承另一账号的好友或搜索状态。本阶段不要求 B 处理申请。

## 9. 已确认的两项选择

### 选择 1：主页面承载方式

- **1A（已选择）**：本轮把现有概览页改造成基础主界面壳，保留个人资料与连接状态入口，加入好友内容区；聊天区域在后续阶段继续扩展。
- **1B**：保留现有纵向概览页，只在底部追加好友卡片；代码更少，但页面更拥挤，Qt-10/11 还要再次重构。

### 选择 2：搜索结果与详情入口

- **2A（已选择）**：搜索行负责选择用户，点击后打开详情对话框，再由详情页发送申请；流程更清楚，也为以后好友详情复用同一对话框。
- **2B**：搜索行直接放“添加好友”按钮，头像或昵称另开详情；点击更少，但一行承担两种交互，申请反馈也更分散。

实现采用服务器成功后才显示申请成功、最新搜索响应优先、成功申请不加入好友列表、退出登录清空状态这些一致性规则。

## 10. 实现与自动验收结果

- `FriendApi` 接入三条受保护路由，不发送可伪造的用户 ID，并拒绝缺少稳定身份或申请事件 ID 的成功响应；
- `FriendController` 管理好友列表四态、300 毫秒搜索防抖与请求代际，以及按目标用户隔离的申请状态；
- 主窗口按 1A 改为个人侧栏与好友内容区，搜索对话框按 2A 从候选列表进入统一用户详情；
- 本阶段 Git 新增生产实现 1,438 行，其中手写 C++ 1,288 行、QSS 133 行、CMake 17 行；另新增 444 行自动测试；
- 最终 Windows 使用 Qt 6.8.3、MSVC 19.44 执行 `scripts/windows/verify_qt_client.ps1 -BuildDir D:\im-qt-build\qt-friend-discovery-ui-fix -BuildJobs 2`，完成 `--fresh` 配置、完整 Release 构建和 CTest 15/15，0 失败，总测试时间 4.34 秒；15 个测试程序、9 份协议生成与客户端 EXE 门禁通过；
- 编译测试曾暴露 C++17 同一调用中参数读取与移动捕获顺序未指定的问题；实现已改为调用前保存回调关键词副本，确保不同编译器都不会发送空搜索词。
- 最终视觉复核发现 `client.qrc` 未被 RCC 编译，导致此前 QSS 从未生效；启用 `CMAKE_AUTORCC` 后构建明确生成 `qrc_client.cpp`，同时加宽侧栏并为长资料字段和网关地址提供完整内容提示。

## 11. 云端真实验收

- 首次加载明确暴露“好友关系数据库暂不可用”；TCP 检查确认正式 `im` 库缺少好友四表，执行仓库内两个幂等建表脚本后无需重启服务即可恢复；
- 账号 A 能搜索非好友账号 B、打开完整详情并在服务器确认后显示“好友申请已发送”，好友列表保持空；
- 重启客户端后账号 A 再次申请，服务器返回“同方向好友申请已存在”，按钮恢复可重试且不误显示成功；
- 不存在的关键词显示成功空态“未找到符合条件的用户”，不出现故障重试入口；
- 重启并登录账号 B 后，搜索框、结果和账号 A 的申请状态均未泄漏。

首次真实环境在启动好友服务前必须确保执行：

```bash
mysql --protocol=TCP -h 127.0.0.1 -P 3306 -u im_test -p im \
    < scripts/sql/create_friend_tables.sql
mysql --protocol=TCP -h 127.0.0.1 -P 3306 -u im_test -p im \
    < scripts/sql/create_chat_session_member.sql
```

Qt-8 至此关闭；下一阶段只先审计 Qt-9 的申请处理、删除好友和三类好友通知，不提前实现生产代码。

## 12. 课程参考入口

- [老师固定提交](https://gitee.com/bitedu-tech/cpp-chatsystem/commit/0238559de87edc8abf2206df2144abecde98c8b3)
- [老师主窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/mainwidget.cpp)
- [老师搜索好友窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/addfrienddialog.cpp)
- [老师用户详情窗口](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/userinfowidget.cpp)
- [老师客户端数据中心](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/model/datacenter.cpp)
- [老师客户端网络层](https://gitee.com/bitedu-tech/cpp-chatsystem/blob/0238559/code/client/ChatClient/network/NetClient.cpp)
