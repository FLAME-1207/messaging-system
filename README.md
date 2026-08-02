# 基于微服务的即时通讯系统

这是一个使用 C++ 实现的课程学习项目，目标是逐步完成具备用户、好友、会话、消息、文件和实时通知能力的微服务即时通讯后台，以及与其配套的 Qt 桌面客户端。

## 当前状态

项目处于阶段 0：工程初始化。当前只包含无第三方依赖的最小可运行程序，业务服务将在公共协议和 Linux 环境确认后逐步加入。

## 课程架构

- 网关服务：HTTP 请求入口、登录鉴权和 WebSocket 通知。
- 用户管理服务：注册、登录和用户资料管理。
- 好友管理服务：好友关系、好友申请和聊天会话管理。
- 文件管理服务：头像及消息附件的上传和下载。
- 消息存储服务：历史消息、最近消息和关键字搜索。
- 消息转发服务：组织完整消息、计算接收者并投递持久化队列。
- 语音识别服务：调用外部平台将语音转换为文字。
- Qt 客户端：通过 HTTP 完成请求-响应业务，通过 WebSocket 接收服务器主动通知。

## 目录

```text
apps/           可执行程序入口
client/         Qt 桌面客户端（后续创建）
common/         公共组件（后续创建）
proto/          Protobuf 接口（下一阶段创建）
services/       微服务实现（后续逐个创建）
tests/          单元测试与集成测试
deploy/         Docker 和部署配置
docs/           架构、环境与协作文档
```

## 构建

标准 CMake 构建方式：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

当前 Windows 环境若尚未安装 CMake，可以临时使用 MinGW 验证最小程序：

```powershell
New-Item -ItemType Directory -Force build\manual
g++ -std=c++17 -Wall -Wextra -Wpedantic apps\bootstrap\main.cpp -o build\manual\im_bootstrap.exe
.\build\manual\im_bootstrap.exe
```

正式微服务及第三方依赖以 Linux 构建结果为准。

## 开发入口

开始编码前请阅读：

- `AGENTS.md`：代码、测试、Git 与多 AI 协作规范。
- `TASKS.md`：当前阶段和任务所有权。
- `docs/architecture.md`：系统边界和通信关系。
- `docs/environment.md`：待确认的服务器环境与依赖。
- `docs/collaboration.md`：日常协作和任务交接格式。

Qt 版本、界面技术（Qt Widgets 或 QML）和目标平台将在创建客户端骨架前确认。
