# Docker 完整栈操作说明

需要让外部 Qt 客户端通过公网安全连接时，参见 [独立 443 HTTPS/WSS 入口](public/README.md)。该入口与本页的 12 容器部署相互独立，不会把网关 9000/9001 直接发布到公网。

本目录实现已确认的 `1B + 2A + 3B + 4A`：一次交付五个基础组件与七个业务容器，七个业务容器复用一个运行镜像，经过强制保护后直接挂载现有数据，并且只把网关 `9000/9001` 发布到宿主机回环地址。

## 重要警告

`3B` 会让容器直接读写当前 MySQL、Redis、Etcd、Elasticsearch、RabbitMQ 和文件服务数据。不要跳过 `preflight`，不要让 systemd 服务与容器同时写同一目录，也不要用低版本镜像打开高版本数据。

脚本不会：

- 自动停止宿主机服务；
- 自动备份数据；
- 自动修改数据目录属主或权限；
- 自动迁移、删除或清空数据；
- 执行 `docker compose down -v`；
- 把真实密码写入 Git、镜像层或日志。

## 1. 准备本地配置

```bash
cd ~/git/messaging-system
mkdir -p config/local.docker-secrets
cp deploy/im-stack.env.example config/local.docker.env
chmod 700 config/local.docker-secrets
chmod 600 config/local.docker.env
```

编辑 `config/local.docker.env`，把所有 `/absolute/path/...` 替换为服务器真实绝对路径。`IM_RUNTIME_UID` 和 `IM_RUNTIME_GID` 应填写当前 Linux 联调用户的 `id -u` 与 `id -g`，使非 root 容器用户能沿用现有文件和密钥所有关系。先不要停止现有服务，可执行只读盘点：

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh inventory
```

盘点结果需要人工核对：

- 五个基础组件实际版本与镜像标签完全一致；
- Etcd `IM_ETCD_NAME` 与现有 member 数据一致；
- RabbitMQ `rabbit@主机名` 与 `mnesia` 目录一致；
- Elasticsearch 7.17.21 的 IK 插件目录和宿主机 `/etc/elasticsearch/analysis-ik` 词典配置目录均存在；后者由 `IM_ELASTICSEARCH_IK_CONFIG_DIR` 指定，只读挂载到容器内的 `config/analysis-ik`。旧版 `config/local.docker.env` 未设置该变量时，脚本默认使用上述宿主机目录；
- MySQL 应用账号允许从 Compose 网络连接；
- RabbitMQ 使用非 `guest` 应用账号，URI 中主机名为 `rabbitmq`；
- 六个数据目录和 `/im/data/` 都是预期路径。
- 五个基础组件的 `IM_*_DATA_UID/GID` 与相应目录当前所有者完全一致，不使用镜像内的默认 UID 猜测。

## 2. 创建密钥文件

在 `config/local.docker-secrets/` 中分别创建：

```text
mysql_app_password    IM_MYSQL_APP_USER 的当前密码
rabbitmq_app_uri      完整单行 AMQP URI，主机名使用 rabbitmq
dev_sms_code          可选，严格四位数字
backup-confirmed.env  固定单行 I_HAVE_A_RECOVERABLE_BACKUP=YES
```

所有文件执行：

```bash
chmod 600 config/local.docker-secrets/*
```

`mysql_app_password`、`rabbitmq_app_uri` 和可选的 `dev_sms_code` 的所有者 UID 必须等于 `IM_RUNTIME_UID`。本地 Compose 对文件来源的 secret 使用只读绑定挂载，不会替非 root 容器重映射文件 UID。通常由联调用户创建上述文件即已满足；不要为绕过检查放宽到组或其他用户可读。现有 MySQL 数据目录已初始化，容器启动不需要 root 密码，因此不向 Compose 额外授予该敏感值。

不要把实际内容贴进终端历史、截图、提交或聊天记录。备份确认文件只能在真正完成可恢复备份后创建，并且必须位于所有被挂载数据目录之外。

## 3. 运行确定性测试并构建共享镜像

```bash
bash -n deploy/im-service-entrypoint.sh
bash -n scripts/linux/build_im_runtime_image.sh
bash -n scripts/linux/im_compose.sh
bash -n scripts/linux/test_im_compose.sh
scripts/linux/test_im_compose.sh
```

先在宿主机服务仍正常运行时拉取五个固定基础镜像，避免停机后才因网络失败阻塞：

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh pull
```

确认 `build/brpc-linux` 已经包含七个正式 Linux 二进制后执行：

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh build
```

构建脚本在 `/tmp/im-runtime-context.*` 创建临时上下文，汇总七个二进制、`ldd` 动态库真实文件及加载器需要的 SONAME 别名，构建完成后安全删除该临时目录。镜像会记录当前 Git 提交，并在容器内检查七个入口的完整 `ldd` 输出；任一库显示 `not found` 都必须使构建失败。

## 4. 停止宿主机写入者

先停止 `scripts/linux/im_stack.sh` 管理的七个业务进程，再由用户明确停止五个 systemd 基础组件。脚本不会代替用户执行这些有状态操作。

停止后先运行：

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh preflight
```

只有看到路径、备份、版本、端口、资源、镜像、容器账号目录权限和 Compose 全部通过，才允许进入下一步。目录权限检查只执行 `test -r/-w/-x`，不会创建探针文件；任何失败都应先恢复对应条件，不能删除检查代码绕过。

## 5. 启动与验证

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh up
```

虽然完整栈一次交付，脚本仍按五组受限启动：

1. Etcd、MySQL、Redis、Elasticsearch、RabbitMQ；
2. 文件、语音；
3. 用户；
4. 消息存储、好友、消息转发；
5. 网关。

每组必须健康后才启动下一组。失败时已启动容器保持现场，使用：

```bash
scripts/linux/im_compose.sh status
scripts/linux/im_compose.sh logs
scripts/linux/im_compose.sh verify
```

Elasticsearch 使用现有数据目录的 UID/GID 运行，并额外加入镜像内的 GID 0 组以写入 `config` 目录、自动生成 keystore；这不会把进程变成 root 用户。容器内日志目录由同 UID/GID 的临时文件系统提供，GC 日志写到容器标准错误输出。宿主机 IK 词典配置目录只读挂载，启动前检查内置词典标记；健康检查同时请求 `_analyze` 验证 IK 分词，而不只检查 HTTP 存活。这样无需修改宿主机现有数据目录。若 Elasticsearch 因权限报错，先检查 `deploy/compose.yaml` 的组与日志挂载、`scripts/linux/im_compose.sh status`，不要对已有数据目录递归修改属主；修复配置后重新执行 `up` 会重建配置发生变化的容器。日志临时目录不作为持久数据，排障请查看 Docker 日志。

自动验证覆盖 12 个容器健康、六个业务 RPC 的 Etcd 注册和网关仅回环可达。之后仍需保留 Windows SSH 隧道，并用 Qt 双客户端完成端到端人工验收。

网关同时接入仅供服务间通信的 `im_internal` 和用于宿主机端口发布的 `im_edge`；其余 11 个容器只接入 `im_internal`。`im_edge` 是普通桥接网络，因此网关可从容器向外建立连接，但宿主机仅向 `127.0.0.1` 发布 HTTP 9000 和 WebSocket 9001。某些 Docker 版本中，容器若只接入 `internal: true` 网络，`HostConfig.PortBindings` 虽保留请求配置，端口却不会实际发布。验证同时检查请求配置和 `NetworkSettings.Ports` 的实际绑定，再检查宿主机回环 TCP 连通性；不依赖不同 Compose 版本的 `port` 命令输出格式。

## 6. 停止与回滚

```bash
IM_DOCKER_ENV_FILE="$PWD/config/local.docker.env" \
  scripts/linux/im_compose.sh down
```

`down` 只移除容器和 Compose 网络，不删除直接挂载的数据目录、密钥或业务镜像。回滚到宿主机进程栈前，必须确认 12 个容器都已停止，再按原 systemd 与 `scripts/linux/start_im_stack.sh` 流程恢复；禁止两套运行方式同时写数据。
