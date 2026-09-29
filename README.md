# 基于微服务的即时通讯系统

一个使用 C++17 实现的即时通讯项目，由七个后端业务服务、五个基础组件和 Qt 6 桌面客户端组成。系统覆盖账号认证、好友管理、会话与群聊、文字与附件消息、语音消息、历史检索以及 WebSocket 实时通知，并提供可复现的 Docker Compose 部署方案。

## 功能概览

- 用户系统：用户名与手机号注册/登录、个人资料、头像与手机号修改。
- 好友系统：用户搜索、好友申请、申请处理、好友列表与删除好友。
- 会话系统：单聊、群聊、成员查询、会话列表与未读状态。
- 消息系统：文字、图片、文件和语音消息，最近消息、历史记录与关键词搜索。
- 实时通知：通过 WebSocket 推送好友、会话和消息事件。
- 桌面客户端：Qt 6 Widgets 深色三栏界面，支持完整聊天工作流和 Windows 便携打包。
- 容器化部署：Docker Compose 编排 12 个容器，保留数据卷、健康检查和最小端口暴露。

## 系统架构

![微服务架构：Qt 客户端经网关访问六个 RPC 服务，Etcd 负责注册发现，数据组件按业务职责使用](docs/assets/architecture/microservices.png)

客户端只访问网关；网关统一鉴权并调用内部 RPC，业务服务按职责使用数据库、搜索索引、缓存和消息队列。图中省略部分服务间 RPC，以突出整体边界。

后端按职责拆分为以下七个业务服务：

| 服务 | 主要职责 |
|---|---|
| Gateway | HTTP 接入、Session 鉴权、RPC 转发和 WebSocket 通知 |
| User | 注册登录、用户资料、头像和手机号管理 |
| Friend | 好友关系、好友申请、单聊与群聊会话 |
| File | 头像及消息附件的上传与下载 |
| Speech | 语音消息转文字的可替换服务接口 |
| Message Transmit | 组织消息、计算接收者并发布异步消息 |
| Message Storage | 消息持久化、最近消息、历史与关键词检索 |

## 客户端分层

![Qt 客户端分层：展示模型、控制器、业务 API、协议与传输层，以及独立的 WebSocket 通知通道](docs/assets/architecture/qt-client-layers.png)

`main.cpp` 负责构造与依赖注入。页面展示业务状态，控制器组织操作，API 和传输接口隔离网络细节；WebSocket 通知通过路由分发给对应控制器。测试可以注入业务接口与传输层的替身，无需让界面直接依赖后端实现。

## 消息流转

![消息发送链路：网关实时通知在线接收者，RabbitMQ 驱动存储服务异步写入索引、附件和消息记录](docs/assets/architecture/message-flow.png)

消息转发服务生成消息并计算接收者，将消息发布到 RabbitMQ；网关收到结果后向在线接收者尽力推送。存储服务消费消息，先完成文字索引或附件存储，再写入 MySQL 消息记录。**HTTP 提交成功不等于持久化完成**，发送方通过后续查询确认同步结果。

配图的 [SVG 源文件、实现依据与重绘说明](docs/readme-diagrams.md) 一并保存在仓库中。

## 技术栈

- **语言与构建**：C++17、CMake、GTest
- **通信与服务治理**：Protobuf、brpc、Etcd、cpp-httplib、websocketpp
- **数据与消息中间件**：MySQL、ODB、Redis、Elasticsearch、RabbitMQ
- **基础设施**：gflags、spdlog、Docker Compose
- **桌面客户端**：Qt 6 Widgets、Qt Network、Qt WebSockets、Qt Multimedia
- **主要运行环境**：Ubuntu 22.04 服务端、Windows x64 客户端

## 项目状态

- Linux 后端完整回归：CTest `241/241`。
- Windows Qt 客户端回归：CTest `34/34`。
- Docker 完整栈：12 个容器健康，6 个 RPC 服务完成注册，网关回环端口验证通过。
- Qt 客户端已形成带运行库和完整性清单的 Windows 便携包。

真实短信和第三方语音识别采用可替换接口，仓库默认使用开发态模拟实现，不包含任何生产密钥。

## 目录结构

```text
apps/           可执行程序入口
client/         Qt 桌面客户端
common/         日志、配置、数据访问和公共组件
proto/          客户端协议与内部 RPC 协议
services/       七个业务服务实现
tests/          单元测试与集成测试
deploy/         Docker、Compose 和服务入口配置
scripts/        Linux/Windows 构建、验证与部署脚本
docs/           架构、环境、协议和功能设计文档
```

## 构建与测试

基础 CMake 构建：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

完整 Linux 后端依赖、架构与协议说明保存在 `docs/` 目录。正式依赖准备完成后，可执行统一回归脚本：

```bash
bash scripts/linux/verify_project_brpc.sh
```

Windows Qt 客户端使用项目脚本完成干净配置、构建和测试：

```powershell
.\scripts\windows\verify_qt_client.ps1
```

## Docker 部署

![Docker 完整栈：SSH 隧道访问回环网关，内部网络容纳 RPC 服务与基础组件，宿主机目录持久化数据](docs/assets/architecture/docker-deployment.png)

图示为默认部署：仅网关发布宿主机回环端口，内部 RPC 与数据库不发布宿主机端口；数据通过 Bind Mount 保存在宿主机目录，业务密钥单独只读注入。

部署前需要准备本地环境文件、密钥文件、数据目录与备份确认。脚本会检查目录所有权、密钥权限、组件版本、端口和镜像状态，避免误挂载或覆盖现有数据。

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh preflight

IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh up

IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh verify
```

默认情况下，网关 HTTP/WebSocket 仅绑定服务器回环地址。若需要公网访问，应额外配置 HTTPS/WSS 入口和来源访问控制，不应直接暴露数据库、中间件或内部 RPC 端口。

更完整的容器配置、迁移保护和日常操作见 [Docker 完整栈操作说明](deploy/README.md)。

## 安全说明

- 不提交真实短信、语音平台或数据库密钥。
- 客户端 Session 仅保存在内存中，日志对敏感信息进行脱敏。
- 生产环境应使用 HTTPS/WSS、最小权限账号、网络访问控制和可靠备份。
- 当前项目仍保留部分可进一步增强的可靠消费、授权与生命周期治理事项。
