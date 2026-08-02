# 开发与运行环境

## 已确认

| 项目 | 当前信息 |
|---|---|
| 本地系统 | Windows，使用 VS Code、Git 和终端协作 |
| 本地编译器 | MinGW GCC 15.2.0 |
| 本地 CMake | 当前终端尚未检测到 |
| 正式语言标准 | 暂定 C++17 |
| Qt 客户端 | Qt 6，目标系统为 Windows，Widgets/QML 待结合课程资料确认 |
| Git 分支 | `master`，已建立首次提交并跟踪 `origin/master` |
| Git 远程仓库 | `https://gitee.com/FLAME-1207/messaging-system.git`（私有） |

## Linux 服务器

| 项目 | 当前信息 |
|---|---|
| 系统 | Ubuntu 22.04.5 LTS |
| CPU | 2 核 |
| 内存 | 1.9 GiB，另有 2 GiB Swap |
| 磁盘 | 50 GiB，当前约剩余 19 GiB |
| 编译器 | GCC 11.4.0 |
| CMake | 3.22.1 |
| Docker | 尚未安装 |
| 权限 | 具有 `sudo` 权限 |

服务器资源有限，测试默认控制并发和内存占用；MySQL、Redis、RabbitMQ、Elasticsearch、Etcd 等组件应按课程阶段逐步启用，避免同时运行无关服务。

## 学习者基础

- 熟悉 C++ 与 Linux。
- 使用过 CMake、MySQL 和 Redis。
- 尚未系统学习 Docker，相关操作需要同时说明概念、命令作用和验证方式。
- 课程主线严格复现老师方案，个人优化放在后续阶段或独立分支。

## 等待用户确认

- 老师后续是否提供环境安装、公共模块和各子服务的独立文档。
- Qt 6 的安装位置，以及课程最终使用 Qt Widgets 还是 QML。

## 计划使用的依赖

| 类别 | 组件 | 引入阶段 |
|---|---|---|
| 构建与测试 | CMake、gtest | 阶段 1 |
| 配置与日志 | gflags、spdlog | 阶段 1 |
| 序列化与 RPC | Protobuf、brpc | 阶段 1-2 |
| 关系数据 | MySQL、ODB | 阶段 2 |
| 会话缓存 | Redis | 阶段 2 |
| 服务发现 | Etcd | 阶段 2-3 |
| 网关通信 | cpp-httplib、websocketpp | 阶段 2-4 |
| 消息与搜索 | RabbitMQ、Elasticsearch | 阶段 4 |
| 外部平台 | 阿里云短信、百度语音识别 | 阶段 6 |
| 桌面客户端 | Qt、HTTP、WebSocket、Protobuf | 随服务器业务闭环逐步接入 |

不要在仓库中保存密码、Token、Access Key、短信签名密钥或服务器私钥。本地敏感配置统一使用被 Git 忽略的 `.env` 或 `config/local.*`。
