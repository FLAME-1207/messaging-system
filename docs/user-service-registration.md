# 阶段 4：真实用户名注册学习说明

## 1. 本阶段的位置与边界

ODB/MySQL、Elasticsearch 和 Redis 三项独立数据层已经分别通过 Linux 验收。当前用户名注册 RPC 仍使用 `InMemoryUserRepository`，只在进程内保存昵称，服务重启后数据消失，也没有保存用户 ID 和密码。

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

当前 `UserRepository` 只有：

```cpp
InsertNicknameResult InsertNickname(const std::string& nickname);
```

它只能表达“昵称是否加入内存集合”，无法传入和持久化：

- 新生成的用户 ID；
- 密码或密码摘要；
- MySQL 故障；
- 完整用户实体。

计划将仓储契约调整为类似：

```cpp
enum class CreateUserResult {
    created,
    already_exists,
    storage_error,
};

virtual CreateUserResult CreateUser(
    const std::string& user_id,
    const std::string& nickname,
    const std::string& password_value) = 0;
```

`UserServiceImpl` 负责校验输入和生成 uid；`OdbUserRepository` 负责把 `User` 交给 `UserTable`。内存仓储继续作为快速测试替身，但正式 Linux 用户服务必须显式使用 ODB 仓储，不能静默退回内存实现。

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

更安全的方案需要：

- 使用专门的慢密码哈希，例如 Argon2id、bcrypt 或 PBKDF2；
- 每个用户使用独立随机盐；
- 数据库字段扩展到能够保存算法、参数、盐和摘要；
- 登录时使用同一密码验证器，而不是直接比较字符串；
- 增加相应依赖、迁移和测试。

这会扩大当前小阶段范围，所以不能未经确认擅自替换课程行为。

## 7. 计划测试

实现阶段保留现有格式边界测试，并增加少量高价值验证：

1. 成功注册后，真实 MySQL 可按昵称查询到 uid、昵称和密码表示；
2. 新建另一个仓储/服务实例后，同一昵称仍然被拒绝，证明不是进程内状态；
3. 仓储返回 `storage_error` 时 RPC 明确失败，不把数据库故障当作昵称可用或注册成功；
4. 并发/重复昵称最终由数据库唯一约束保护，不依赖单次预查询。

测试只操作带进程号和时间后缀的唯一用户，并精确清理自己的数据；不清空 `user` 表，不接触其他测试或已有用户。

## 8. 两个确认问题

1. 两个并发注册请求都在预查询阶段看到“昵称不存在”时，为什么数据库的 `nickname` 唯一索引仍然必须保留？
2. 密码方案请选择其一：
   - A：先严格完成课程最小闭环，暂存明文，并把密码哈希列为紧随登录前的安全增强；
   - B：本阶段直接引入带盐慢哈希和字段迁移，扩大实现与 Linux 依赖范围。

推荐选择 **B**，因为这是简历项目，真实持久化明文密码的风险过高；但选择 B 后本阶段会多出密码编码器、数据库字段迁移和登录兼容设计。
