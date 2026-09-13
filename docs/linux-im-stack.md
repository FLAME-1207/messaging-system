# Linux 一键联调栈

## 目标

本脚本把 Qt 真实联调需要的业务服务放到 Linux 后台统一管理，避免为每个服务分别打开 SSH 终端。默认启动文件、用户、消息存储、好友、消息转发和网关六个进程，并检查 MySQL、Redis、Etcd、Elasticsearch 与 RabbitMQ 五个 systemd 基础组件。

语音服务不属于当前文字消息阶段的必需链路，默认不启动；需要语音联调时设置 `IM_INCLUDE_SPEECH=1`。

## 第一次使用

在服务器拉取代码并确认 `build/brpc-linux` 已完成正式构建，然后执行：

```bash
cd ~/git/<项目实际目录>
mkdir -p config
cp scripts/linux/im_stack.env.example config/local.im-stack.env
nano config/local.im-stack.env
```

仓库目录名与服务器实际目录不同时，以真实路径为准。取消 `IM_MYSQL_PASSWORD` 前的注释并填写服务器本地密码。`config/local.*` 已被 Git 忽略，不能将真实密码提交到仓库。

如果不创建本地配置文件，启动脚本会在终端中安全询问一次 MySQL 密码。RabbitMQ 默认使用仅允许本机连接的 `guest:guest`；服务器使用其他账户时，应在本地配置中替换 `IM_RABBITMQ_URI`。

## 日常命令

```bash
scripts/linux/start_im_stack.sh
scripts/linux/status_im_stack.sh
scripts/linux/logs_im_stack.sh
scripts/linux/stop_im_stack.sh
```

`start_im_stack.sh` 会按依赖顺序启动服务，已由脚本管理的进程不会重复启动。基础组件未运行时，会通过一次 `sudo systemctl start` 启动。

第一次切换到脚本管理前，应先在原来的各业务终端按 `Ctrl+C` 停止手工启动的进程。脚本发现 8000、9000、9001、10002、10004、10005 或 10006 被外部进程占用时会安全退出，不会结束未知进程；状态页会将这种情况标记为 `external`。

`logs_im_stack.sh` 在一个终端内跟随所有业务日志，按 `Ctrl+C` 只会退出日志查看，不会停止服务。也可以只看一个服务：

```bash
scripts/linux/logs_im_stack.sh gateway
scripts/linux/logs_im_stack.sh message
```

`stop_im_stack.sh` 默认只停止脚本启动的业务进程，保留五个 systemd 基础组件。若确实希望一起停止：

```bash
IM_STOP_INFRA=1 scripts/linux/stop_im_stack.sh
```

## 运行目录与安全边界

PID、日志和临时 gflags 参数统一放在被 Git 忽略的 `build/im-stack-runtime/`。文件服务默认继续使用现有 `/im/data/`，避免数据库中的既有文件 ID 因切换目录而失效；可通过 `IM_FILE_STORAGE_PATH` 调整。MySQL 密码不会出现在业务进程命令行中；临时参数文件权限为 `600`，业务服务停止时会删除对应参数文件。

脚本只会停止 PID 文件仍指向预期业务可执行文件的进程。如果目标端口被其他进程占用，启动会直接失败并保留现场，不会结束未知进程。

Windows 侧仍需保留一个 PowerShell 窗口运行 9000/9001 SSH 隧道；Qt 客户端继续作为独立 GUI 进程运行。Linux 侧由多个服务终端缩减为一个日志终端。
