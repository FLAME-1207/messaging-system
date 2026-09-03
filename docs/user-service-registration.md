# 阶段 4：真实用户名注册学习说明

## 1. 本阶段的位置与边界

ODB/MySQL、Elasticsearch 和 Redis 三项独立数据层已经分别通过 Linux 验收。真实用户名注册已用 `OdbUserRepository` 替换正式可执行程序中的内存仓储，能够持久化用户 ID、昵称和 PBKDF2 密码表示；`InMemoryUserRepository` 只保留为快速 RPC 测试替身。

这一小阶段只完成：

1. 保留现有昵称与密码格式校验；
2. 生成用户 ID；
3. 使用 ODB/MySQL 持久化用户名、用户 ID 和密码表示；
4. 区分注册成功、昵称已存在和存储故障；
5. 使用真实 MySQL 验证数据跨服务实例仍然存在。

暂不接入 Elasticsearch、登录、Redis Session/Status、短信 DMS、网关或 Qt。Elasticsearch 用户索引同步是队列中的下一独立任务，避免在一次修改中混合两个外部系统的一致性问题。

## 2. 老师固定提交中的注册流程

权威来源是老师仓库固定提交 `0238559`：

- `code/server/user/source/user_server.hpp` 的 `UserServiceImpl::UserRegister`；
- `code/server/common/mysql_user.hpp` 的 `UserTable`；
- `code/server/odb/user.hxx` 的 `User`；
- `code/server/common/utils.hpp` 的 `uuid()`；
- `code/server/sql/user.sql` 的唯一索引。

老师实现按以下顺序处理用户名注册：

1. 校验昵称和密码；
2. `select_by_nickname()` 检查昵称是否存在；
3. `uuid()` 生成用户 ID；
4. 构造 `User(uid, nickname, password)`；
5. `UserTable::insert()` 写入 MySQL；
6. `ESUser::appendData()` 写入 Elasticsearch；
7. 返回成功。

本项目已经具备对应基础能力：

- `im::id::Uuid()`：生成用户 ID；
- `im::user::User`：ODB 用户实体；
- `im::user::UserTable`：事务内查询和插入；
- `UserServiceImpl`：已有格式校验与 brpc 响应处理。

## 3. 当前接口为什么不够

实现前的 `UserRepository` 只有：

```cpp
InsertNicknameResult InsertNickname(const std::string& nickname);
```

它只能表达“昵称是否加入内存集合”，无法传入和持久化：

- 新生成的用户 ID；
- 密码或密码摘要；
- MySQL 故障；
- 完整用户实体。

仓储契约已经调整为两步：

```cpp
enum class NicknameLookupResult {
    available,
    already_exists,
    storage_error,
};

enum class CreateUserResult {
    created,
    already_exists,
    storage_error,
};

virtual NicknameLookupResult CheckNickname(const std::string& nickname) = 0;

virtual CreateUserResult CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) = 0;
```

`UserServiceImpl` 负责校验输入、预查询、生成 uid 和哈希密码；`OdbUserRepository` 负责把 `User` 交给 `UserTable`。内存仓储继续作为快速测试替身，但正式 Linux 用户服务显式使用 ODB 仓储，ODB 目标缺失时配置直接失败，不会静默退回内存实现。

## 4. 昵称唯一性的并发边界

“先查询昵称不存在，再插入”不能保证唯一：两个并发请求可能同时查询到不存在，然后一起尝试插入。

真正的最终防线是数据库中的唯一索引：

```sql
CREATE UNIQUE INDEX `nickname_i` ON `user` (`nickname`);
```

因此实现仍可以预查询，用于尽早返回“用户名已存在”；但插入阶段仍必须处理唯一约束冲突。若底层只返回 `false`，仓储至少要安全地返回 `storage_error`，不能把数据库异常误报为注册成功。后续若要把并发唯一冲突也精确映射为 `already_exists`，需要让 `UserTable` 暴露可区分的错误类别，而不是依赖异常文本。

## 5. 为什么本阶段不同时写 Elasticsearch

老师代码先写 MySQL，再写 Elasticsearch。若 MySQL 成功而 ES 失败，接口返回失败，但用户已经存在；客户端重试时又会得到“用户名已占用”。这不是事务：MySQL 事务不能自动回滚另一个 Elasticsearch 服务中的操作。

本项目按现有任务队列拆开处理：

- 本阶段：MySQL 是注册事实来源，成功持久化后返回成功；
- 下一阶段：接入用户索引同步与查询，并明确失败补偿策略；
- 不使用“删除刚插入的 MySQL 用户”作为默认补偿，因为删除本身也可能失败并引入更复杂的状态。

完整工程可进一步采用 Outbox/可靠事件实现最终一致性，但这属于课程最小闭环后的增强项。

## 6. 密码存储的关键选择

老师固定提交把请求中的密码原样保存到 `varchar(64)`，登录时直接字符串比较。这能最小复现课程流程，但数据库泄露时会直接暴露全部用户密码，不适合作为简历项目的最终安全方案。

用户选择了 **B1**。本阶段使用项目已有 OpenSSL 实现：

- 算法：PBKDF2-HMAC-SHA256；
- 生产迭代次数：600000；
- 每个密码使用 OpenSSL `RAND_bytes` 生成 16 字节独立随机盐；
- 摘要长度：32 字节；
- 保存格式：`pbkdf2-sha256$迭代次数$盐十六进制$摘要十六进制`；
- 验证时使用 `CRYPTO_memcmp` 常量时间比较；
- 损坏格式、过大迭代次数和 OpenSSL 故障均安全失败；
- 密码字段由 `varchar(64)` 扩展为 `varchar(255)`。

测试使用较低迭代次数保持回归速度，正式服务的默认构造始终使用 600000 次。将来实现登录时直接复用 `PasswordHasher::Verify()`，不得回退到字符串明文比较。

## 7. 计划测试

本阶段共注册 13 项真实注册与密码安全测试：

1. 原有 4 项 RPC：成功、重复昵称、昵称边界、密码边界；
2. 新增 3 项 RPC：传给仓储的是密码摘要与 uid、预查询故障安全失败、插入竞态与普通存储故障区分；
3. 新增 4 项密码测试：随机盐、错误密码、损坏记录、非法迭代配置；
4. 新增 2 项真实 MySQL：跨服务实例持久化与唯一索引并发竞态。

测试只操作带进程号和时间后缀的唯一用户，并精确清理自己的数据；不清空 `user` 表，不接触其他测试或已有用户。

## 8. 用户确认结果

1. 唯一索引用于防止重复插入；预查询只负责更早返回友好错误，不能消除两个并发请求同时通过检查的竞态。
2. 密码方案选择 B1：使用现有 OpenSSL 实现 PBKDF2-HMAC-SHA256，不新增 Argon2 系统依赖。

## 9. 已有数据库迁移与 Linux 验收

全新环境先显式创建课程默认数据库，再执行与当前 ODB 实体一致、不会删除已有数据的初始化脚本：

```bash
mysql -h 127.0.0.1 -P 3306 -u im_test -p -e \
  "CREATE DATABASE IF NOT EXISTS im CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;"

mysql -h 127.0.0.1 -P 3306 -u im_test -p im \
  < scripts/sql/create_user_table.sql
```

初始化后应通过 `SHOW CREATE TABLE im.user` 核对 `version` 乐观锁列、`password VARCHAR(255)` 和三个唯一索引。ODB 单独生成的 `user.sql` 含有 `DROP TABLE IF EXISTS`，只用于测试或受控重建，不得直接作为生产初始化脚本执行。

若 `im` 数据库已经有课程的 `user` 表，先确认备份与目标库，再执行：

```bash
mysql -h 127.0.0.1 -P 3306 -u im_test -p im \
  < scripts/sql/upgrade_user_password_hash.sql
```

正式回归要求 MySQL、Elasticsearch 和既有固定依赖均已就绪：

```bash
cd ~/git/messaging-system
git pull

export IM_ES_HOST=http://127.0.0.1:9200
export IM_MYSQL_HOST=127.0.0.1
export IM_MYSQL_PORT=3306
export IM_MYSQL_USER=im_test
export IM_MYSQL_PSWD=im_test_pwd

bash -n scripts/linux/verify_project_brpc.sh
IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh
echo $?
```

2026-08-10 Ubuntu 22.04 正式结果为 CTest 124/124、0 失败、总耗时 28.83 秒；三个相关测试套件共 13 项，两项真实注册 MySQL 测试由脚本强制执行。本阶段已经满足 fast-forward 合并门槛。
