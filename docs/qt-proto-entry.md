# Qt 公共协议生成入口学习说明

> 权威基线：老师仓库固定提交 `0238559` 的 Qt 端 `code/client/ChatClient/CMakeLists.txt`、`code/client/ChatClient/proto/*.proto`（9 个），以及服务端 `code/server/proto/*.proto`。本阶段建立 `client/qt/` 可复用的公共协议生成入口，保持客户端与内部 RPC 边界；不实现任何 Qt 界面、网络或业务代码。

## 1. 它在系统中的位置

Qt 是唯一面向用户的客户端：HTTP 向网关发请求、WebSocket 收实时通知。Qt 必须自己能生成这些协议的 C++ 类（`MessageInfo`、`UserLoginReq`、`NotifyMessage` 等）用于序列化/反序列化。"生成入口"就是**把 Qt 边界协议编译成 Qt 可链接的 C++ 协议库的 CMake 规则**，后续 Qt 工程和逐业务接入都复用它。

```text
client/qt/proto/*.proto ──CMake(qt_add_protobuf)──▶ 生成的 .pb.h/.pb.cc ──▶ Qt 网络/界面代码使用
```

## 2. 老师 Qt 端怎么做

老师 Qt 工程 `ChatClient/CMakeLists.txt` 的关键三行：

```cmake
file(GLOB PB_FILES "./proto/*.proto")          # 收集 proto 副本
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network WebSockets Protobuf Multimedia)
qt_add_protobuf(ChatClient PROTO_FILES ${PB_FILES})   # Qt6 官方生成命令
```

要点：
- Qt 端有**自己的协议副本目录** `proto/`，共 9 个 `.proto`，平铺存放；
- 用 Qt6 的 `qt_add_protobuf` 一次性生成并编入目标，`find_package` 需要 `Protobuf` 组件；
- 还需要 `Network`（HTTP）、`WebSockets`（通知）两个网络模块；本阶段只用 `Protobuf`。

## 3. 边界：Qt 协议 ≠ 服务端协议（本次核对结论）

| 差异类型 | 实例 |
|---|---|
| 服务端独有内部接口 | `user.proto` 的 `GetMultiUserInfo`（批量查用户资料，仅供可信服务间使用，Qt 不含） |
| 文件名不同 | Qt `speech_recognition/message_transmit/message_storage` ↔ 服务端 `speech/transmite/message` |
| 容器/存在性不同 | 批量文件响应：Qt `repeated FileDownloadData` ↔ 服务端 `map<string, FileDownloadData>`；单文件响应 Qt 普通字段 ↔ 服务端 `optional`；`speech` 的 `errmsg`/`recognition_result` 服务端 `optional`、Qt 普通字段 |
| Qt 独有内容 | 每个文件头部的服务注册注释（`/service/xxx/instance_id`）；`gateway.proto` 的 `ClientAuthenticationRsp` 与 HTTP/WebSocket 通信约定注释 |
| 可以共用 | `base.proto`、`notify.proto`（归一化后与服务端一致），`message_storage` 仅差服务注册注释 |

结论：**Qt 端协议是服务端协议的外部子集 + 本地注释**。两者字段号与类型基本对齐，但存在文件命名、optional 存在性和容器类型的真实差异，不能直接复用 `proto/rpc/` 的生成物，需要 Qt 自己的副本。

## 4. 本仓库的实现方案

创建 `client/qt/` 骨架：

```text
client/qt/
├── CMakeLists.txt      # find_package(Qt6 COMPONENTS Protobuf) + qt_add_protobuf 生成入口
└── proto/              # Qt 边界协议副本
```

生成入口复刻老师写法（`file(GLOB ...)` + `qt_add_protobuf`），保持"往 `proto/` 里加文件即可生成"的可复用性。业务协议（`user`/`friend`/`file`/…）按"Qt 外部子集"逐业务整理后加入，阶段 8 接入哪个业务就补哪个协议。

## 5. 环境约束与验收方式

- Windows 工作区尚未安装 Qt 6（`C:\Qt` 不存在、`qmake` 不在 PATH）；Ubuntu 22.04 服务器也未确认 Qt 6。
- `qt_add_protobuf` 依赖 Qt6 CMake 支持，正式生成必须在有 Qt6 的环境执行。
- 本阶段先落地骨架、协议副本和生成规则，完成静态核对与 CMake 语法检查；正式构建验收等 Qt6 环境就绪（Windows 本机安装 Qt 6 或 Ubuntu 安装后统一执行）。

## 6. Qt 初学者最小铺垫（本阶段只涉及生成，不涉及界面）

- `qt_add_protobuf` 是 Qt 对 protoc 的封装：读 `.proto` → 调 protoc → 生成同名 `.pb.h/.pb.cc` → 编进目标，等价于我们服务端 CMake 里手写的 `protobuf_generate`，只是由 Qt 官方提供；
- 本阶段不引入信号槽、事件循环或异步网络；这些在阶段 8 接入 Qt 网络层时再从对象、信号槽、事件循环和异步网络讲起。

## 7. 本次任务范围

只输出学习说明、同步任务/路线文档，并落地 `client/qt/` 骨架（CMake 生成入口 + 核心边界协议副本）。不实现 Qt 界面、网络层、业务逻辑，不修改已验收协议，不安装新依赖。
