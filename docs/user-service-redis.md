# 阶段 4 第三项：独立验证 Redis 临时状态数据层

## 1. 本任务位置

正式用户管理链路的数据组件按课程顺序逐项验证：

1. MySQL/ODB：保存权威用户数据，已闭环（CTest 107/107）；
2. Elasticsearch：保存用户搜索侧写，已闭环（CTest 111/111）；
3. **Redis：保存登录会话、在线标记和短期验证码，当前任务。**

这一小阶段只实现独立的 `common/redis/` 数据层，不接登录 RPC、网关鉴权、短信 DMS 或 Qt。目的先把 Redis 的连接、读写、删除、过期和异常边界验证清楚，再由后续业务服务复用。

## 2. 老师代码中的 Redis 三类数据

权威来源是老师仓库固定提交 `0238559` 的 `code/server/common/data_redis.hpp`，以及用户服务、网关、配置和 Redis 手工测试。

### 2.1 RedisClientFactory

老师的 `RedisClientFactory::create(host, port, db, keep_alive)` 使用 redis-plus-plus 创建共享的 `sw::redis::Redis`，只设置：

- 主机；
- 端口；
- Redis 数据库编号；
- TCP keep-alive。

课程代码没有配置密码、TLS、连接池、显式重试或请求超时。本项目会保留课程连接参数，同时增加有限连接/读写超时和输入校验，避免测试在不可达地址上长期卡住。

### 2.2 Session：登录凭证映射

| 操作 | Redis 命令 | 含义 |
|---|---|---|
| `append(ssid, uid)` | `SET ssid uid` | 保存会话 ID 到用户 ID 的映射 |
| `uid(ssid)` | `GET ssid` | 网关按会话 ID 取得可信用户 ID |
| `remove(ssid)` | `DEL ssid` | 退出或连接关闭时删除会话 |

Session 解决的是“这个随机会话 ID 属于谁”，不是单纯记录用户是否在线。

### 2.3 Status：在线标记

| 操作 | Redis 命令 | 含义 |
|---|---|---|
| `append(uid)` | `SET uid ""` | 标记用户已经登录 |
| `exists(uid)` | `GET uid` | 判断该用户是否已有在线标记 |
| `remove(uid)` | `DEL uid` | 标记用户离线 |

这里的 Status 是“用户在线状态”，与 Etcd 中“服务实例上线/下线”是两件事。Etcd 帮客户端发现服务节点，Redis Status 帮登录业务判断某个用户是否已登录。

### 2.4 Codes：短期验证码

| 操作 | Redis 命令 | 含义 |
|---|---|---|
| `append(code_id, code, ttl)` | 带过期时间的 `SET` | 保存验证码 |
| `code(code_id)` | `GET code_id` | 校验验证码 |
| `remove(code_id)` | `DEL code_id` | 成功消费后删除验证码 |

老师默认 TTL 是 `300000 ms`，即 5 分钟。验证码是课程三类数据中唯一默认设置过期时间的数据。

## 3. Key、Value 与 TTL 契约

老师的三类数据都使用 Redis String，并默认共用 DB 0：

| 用途 | Key | Value | TTL |
|---|---|---|---|
| 登录会话 | 随机 `session_id` | `user_id` | 无，显式删除 |
| 在线状态 | `user_id` | 空字符串 | 无，显式删除 |
| 验证码 | 随机 `code_id` | 4 位数字验证码 | 默认 5 分钟 |

课程代码没有 `session:`、`status:`、`code:` 前缀，因此三类数据处于同一键空间，理论上可能碰撞。本阶段先保持老师语义，不擅自改变生产 Key；集成测试会用“进程 ID + 纳秒随机量”生成唯一 Key，并只删除自己的精确 Key，绝不执行 `FLUSHDB`。

## 4. 它们怎样接入登录与网关

### 4.1 用户名密码登录

```text
MySQL 校验用户和密码
  → Status::exists(uid)，阻止重复登录
  → 生成 session_id
  → Session::append(session_id, uid)
  → Status::append(uid)
  → 返回 login_session_id
```

### 4.2 手机验证码登录

```text
生成 code_id 和 4 位验证码
  → 短信服务发送
  → Codes::append(code_id, code, 5 分钟)
  → 登录时读取并比对
  → 成功后删除验证码
  → 再创建 Session 和 Status
```

老师在手机号登录成功后删除验证码，但在手机号注册和修改手机号路径中没有统一删除；这会产生 TTL 到期前重复使用的窗口。它属于后续业务一致性问题，本数据层阶段只提供明确的 Put/Get/Remove 能力。

### 4.3 网关鉴权与断线清理

```text
客户端携带 session_id
  → 网关 Session::uid(session_id)
  → 得到可信 user_id 后再转发 RPC

WebSocket 关闭
  → 删除 Session
  → 删除 Status
  → 清理网关本地连接映射
```

WebSocket ping 只保持网络连接，不会续期 Redis Key；课程的 Session 和 Status 本来也没有 TTL。

## 5. 本项目的最小实现边界

计划新增：

```text
common/redis/
  include/im/redis/redis_client_factory.h
  include/im/redis/session_store.h
  include/im/redis/online_status_store.h
  include/im/redis/verification_code_store.h
  src/redis_client_factory.cpp
  src/session_store.cpp
  src/online_status_store.cpp
  src/verification_code_store.cpp
  CMakeLists.txt
tests/redis_user_state_test.cpp
```

接口原则：

- 工厂接收 `host / port / db / keep_alive`，拒绝空 host、非法端口和非法 DB；
- Session 提供保存、查询和删除；
- OnlineStatus 提供上线、下线和查询；
- VerificationCode 提供保存、查询和删除，默认 TTL 保持 5 分钟，并允许测试注入短 TTL；
- 写入/删除返回 `bool`，Session/验证码查询返回 `std::optional<std::string>`；在线查询返回 `std::optional<bool>`，从而区分在线、确定离线与 Redis 故障，避免依赖故障被误判成离线后放行重复登录；
- 捕获 `sw::redis::Error`，记录日志并转换为稳定失败结果；
- 删除不存在的 Key 视为幂等成功。

明确不做：

- 不修改 `services/user/`、协议、Etcd、ODB、ES 或网关；
- 不生成 session ID、code ID 或验证码，只保存调用方传入的值；
- 不把 Session/Status 改成 TTL；
- 不处理 Session 与 Status 两次写入的事务原子性；
- 不接真实短信密钥，不复制老师仓库中的敏感配置；
- 不加入 Key 前缀、ACL、TLS、Sentinel 或 Cluster 等课程外扩展。

## 6. 保留的 4 项测试

1. **FactoryRejectsInvalidInputAndIsolatesConnectionFailure**：非法参数被拒绝；不可达 Redis 的异常被隔离，不崩溃也不长时间挂起。
2. **SessionRoundTripOverwriteRemoveAndMissing**：保存、读取、同 session 覆盖、删除、缺失读取和幂等清理。
3. **OnlineStatusRoundTripAndIdempotence**：上线、重复上线、下线、未知用户和重复下线。
4. **VerificationCodeExpiresAndCanBeRemoved**：立即读取、覆盖、显式删除，并用短 TTL 有界轮询验证自动过期。

正式 Linux 验收已达到 115/115；Redis 4 项全部真实执行，不允许 Skip。

## 7. 依赖与 Linux 验证原则

课程固定的 Redis 服务端版本是 `6.0.16`；C++ 使用 redis-plus-plus，并链接 redis-plus-plus、hiredis 和线程库。老师仓库没有固定两个客户端库的版本，因此本项目单独记录可复现选择：Ubuntu 22.04 系统 `libhiredis-dev` 0.14.1，加官方 redis-plus-plus `1.3.15`（提交 `a63ac43`）。redis-plus-plus 官方最低要求 hiredis 0.12.1，这组同步 RESP2 用法兼容；禁止再安装第二份 hiredis。

Ubuntu 22.04 安装命令：

```bash
(
set -Eeuo pipefail

sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build git pkg-config \
  redis-server redis-tools libhiredis-dev

if [ ! -d /tmp/im-redis-plus-plus-1.3.15/.git ]; then
  git clone --branch 1.3.15 --depth 1 \
    https://gitcode.com/gh_mirrors/re/redis-plus-plus.git \
    /tmp/im-redis-plus-plus-1.3.15
fi
git -C /tmp/im-redis-plus-plus-1.3.15 checkout \
  a63ac43bf192772910b52e27cd2b42a6098a0071
test "$(git -C /tmp/im-redis-plus-plus-1.3.15 rev-parse HEAD)" = \
  a63ac43bf192772910b52e27cd2b42a6098a0071
cmake -E remove_directory /tmp/im-redis-plus-plus-1.3.15/build
cmake -S /tmp/im-redis-plus-plus-1.3.15 \
  -B /tmp/im-redis-plus-plus-1.3.15/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/opt/im-deps/redis \
  -DREDIS_PLUS_PLUS_CXX_STANDARD=17 \
  -DREDIS_PLUS_PLUS_BUILD_TEST=OFF \
  -DREDIS_PLUS_PLUS_BUILD_STATIC=OFF \
  -DREDIS_PLUS_PLUS_BUILD_SHARED=ON \
  -DREDIS_PLUS_PLUS_USE_TLS=OFF && \
cmake --build /tmp/im-redis-plus-plus-1.3.15/build --parallel 1 && \
sudo cmake --install /tmp/im-redis-plus-plus-1.3.15/build
echo '/opt/im-deps/redis/lib' | \
  sudo tee /etc/ld.so.conf.d/im-redis-deps.conf
sudo ldconfig

redis-server --version
redis-cli --version
pkg-config --modversion hiredis
test -f /opt/im-deps/redis/lib/libredis++.so.1.3.15
ldd /opt/im-deps/redis/lib/libredis++.so | grep hiredis
)
```

当前 CMake 使用显式的 `IM_ENABLE_REDIS`（默认 `OFF`）和 `/opt/im-deps/redis`；显式开启后若头文件或库缺失，配置阶段直接失败。正式验收脚本会启动一个仅监听 `127.0.0.1`、禁用 RDB/AOF、限制 64 MB 且使用 `noeviction` 的临时 Redis，等待 `PING` 返回 `PONG`，再运行完整回归并在退出时清理临时进程。测试只操作唯一 Key，不清空数据库。

GitCode 仅作为服务器无法访问 GitHub 时的下载镜像；安装命令仍强制核对完整提交 `a63ac43bf192772910b52e27cd2b42a6098a0071`。若 `redis-server --version` 意外显示 5.0.14，应先用 `type -a redis-server redis-cli` 检查 `/usr/local/bin` 是否有旧手工安装版本遮蔽 Ubuntu `/usr/bin` 的 6.0.16，保留备份后再让系统包版本进入 `PATH`。

### 7.1 Ubuntu 正式验收结果

- 环境：Ubuntu 22.04，Redis Server/CLI 6.0.16，hiredis 0.14.1，redis-plus-plus 1.3.15；
- 结果：CTest 115/115，0 失败，总耗时 31.74 秒；Redis 标签 4 项全部执行；
- 临时实例：独占 `127.0.0.1:16379`，关闭 RDB/AOF，64 MB `noeviction`，退出时精确清理；
- 结论：客户端工厂、Session、在线状态和验证码 TTL 独立数据层完成 Linux 闭环，尚未接入正式登录或网关业务。

参考资料：

- [老师课程仓库](https://gitee.com/bitedu-tech/cpp-chatsystem)（固定提交 `0238559`）
- [redis-plus-plus 1.3.15](https://github.com/sewenew/redis-plus-plus/tree/1.3.15)
- [hiredis 官方仓库](https://github.com/redis/hiredis)
- [Ubuntu 22.04 libhiredis-dev 软件包](https://launchpad.net/ubuntu/jammy/+package/libhiredis-dev)
- [Ubuntu 22.04 Redis Server 软件包](https://packages.ubuntu.com/jammy/redis-server)

## 8. 理解题结果

1. **Session 与 Status**：用户已理解 Status 只表示 uid 在线，Session 才将客户端持有的会话凭证映射到可信 uid，避免客户端直接声称其他身份。
2. **无 TTL 风险**：用户已识别旧 Session/Status 会残留；进一步校正为，残留根因是异常退出绕过显式删除，而不是“没有续约”。课程当前根本没有 TTL；若擅自增加 TTL，就必须同时设计心跳续期和两类 Key 的一致性，因此留到后续登录/网关业务阶段。
