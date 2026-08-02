# 项目任务看板

## 协作状态

| 参与者 | 当前职责 | 可修改范围 | 状态 |
|---|---|---|---|
| 用户 | 确认课程要求、提供 Linux 测试结果 | 全项目 | 进行中 |
| Codex | GTest 与 Spdlog 基础接入 | `CMakeLists.txt`、`apps/bootstrap/`、`common/logging/`、`tests/`、相关文档 | 待 Linux 复验 |
| 另一个 AI | 暂未分配 | 暂不修改 | 待分配 |

## 阶段 0：项目初始化

- [x] 初始化 Git 仓库（用户已完成）
- [x] 建立项目专用 `AGENTS.md`
- [x] 建立 CMake 最小工程
- [x] 建立架构、环境和协作文档
- [x] 完成 Windows 最小程序验证（MinGW GCC 15.2.0）
- [x] 确认 Linux 发行版、版本和硬件资源
- [x] 配置用户自己的远程 Git 仓库
- [x] 创建首次基线提交
- [x] 将 `master` 首次推送到 Gitee
- [ ] 在 Linux 克隆仓库并通过标准 CMake 构建验证

验收条件：最小程序可编译运行；Linux 环境和远程仓库信息明确；工作区无意外生成文件。

当前验证结果：`im_bootstrap.exe` 已在 Windows 本地成功编译并输出 `IM microservices project bootstrap is ready.`；构建产物已被 `.gitignore` 正确忽略。

## 阶段 1：公共协议与基础组件

- [ ] 从老师文档整理 `base.proto`
- [ ] 定义用户、会话、消息和通知公共结构
- [ ] 添加 Protobuf 生成规则
- [x] 建立日志封装（Windows 已验证，待 Linux 正式环境复验）
- [ ] 建立配置解析骨架
- [ ] 建立 ID 生成接口
- [x] 建立 gtest 测试入口（Windows 已验证，待 Linux 正式环境复验）

验收条件：公共协议可生成 C++ 代码；公共库可独立编译；基础测试通过。

## 后续里程碑

1. 用户名注册、登录与会话鉴权，同时接入 Qt 登录界面。
2. 用户资料与好友关系，同时接入 Qt 用户资料和好友界面。
3. 会话、文字消息和 WebSocket 推送，同时完成 Qt 聊天主界面。
4. RabbitMQ 异步消息存储与历史查询，同时完成 Qt 历史消息展示。
5. 文件、图片和语音消息，同时完成 Qt 文件选择、上传和展示。
6. 短信、语音云服务、Docker 联调和 Qt 客户端打包。

## Qt 客户端待确认项

- [x] 确认使用 Qt 6
- [ ] 确认 Qt Widgets 或 QML
- [x] 确认客户端目标系统为 Windows
- [x] 确认老师提供完整的后续课程资料
- [ ] 在公共协议稳定后创建 `client/qt/` 工程骨架

## 任务交接记录

每次交接追加：日期、负责人、分支、修改文件、验证命令、结果和剩余问题。禁止只写“已完成”。

### 2026-08-02 - Codex - GTest 与 Spdlog 基础接入

- 分支：`feature/gtest-spdlog-foundation`
- 基线提交：`f245c6e docs(project): 记录首次仓库同步状态`
- 修改文件：顶层与子目录 CMake、`apps/bootstrap/`、`common/logging/`、`tests/`、`README.md`、`TASKS.md`
- Windows 验证：使用 MinGW GCC 15.2.0、Spdlog 1.9.2、GoogleTest 1.11.0；通过 Ninja 规避 MinGW Makefiles 的中文路径编码问题
- 验证命令：干净执行 `cmake -S . -B build/cmake-verify-x`、`cmake --build build/cmake-verify-x --parallel 2`、`ctest --test-dir build/cmake-verify-x --output-on-failure`
- 验证结果：CTest 共 10 项、10/10 通过；日志包含时间、进程/线程、名称、级别、源码文件和行号，文件日志成功落盘
- 交付方式：按用户要求提交功能分支、合并到 `master` 并推送 Gitee
- 剩余问题：在 Ubuntu 22.04 安装 `libspdlog-dev`、`libgtest-dev` 后拉取 `master`，执行标准 CMake 全量构建与测试
