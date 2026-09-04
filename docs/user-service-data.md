# 阶段 4 第一项：独立验证 ODB 编译链路、MySQL 连接池和用户实体

## 1. 任务边界

- **做**：独立验证 ODB 代码生成与编译链路、MySQL 连接池（ODBFactory）和用户实体（`User`）的增删查改闭环。
- **不做**：不实现完整注册/登录业务，不接入 Redis/Elasticsearch/短信，不改 `services/user` 的 RPC 层，不替换 `InMemoryUserRepository`（那是阶段 4 第四项）。
- **依赖**：首次接入持久化数据层，需要在 Ubuntu 22.04 安装 ODB 编译器、libodb 库与 MySQL。

## 2. 老师用户服务数据层全景

老师把数据层拆成三个文件，职责非常清晰：

| 文件 | 内容 | 职责 |
|---|---|---|
| `code/server/odb/user.hxx` | `User` 实体 | 用 `#pragma db` 注解描述"怎么存到表" |
| `code/server/common/mysql.hpp` | `ODBFactory` | 创建带连接池的 MySQL 数据库对象 |
| `code/server/common/mysql_user.hpp` | `UserTable` | 用户表的增删查改仓储 |

### 2.1 User 实体（`user.hxx`）

```cpp
#pragma db object table("user")
class User {
    ...
private:
    friend class odb::access;
    #pragma db id auto
    unsigned long _id;                                   // 自增主键（ODB 生成）
    #pragma db type("varchar(64)") index unique
    std::string _user_id;                                // 用户ID（我们的 UUID）
    #pragma db type("varchar(64)") index unique
    odb::nullable<std::string> _nickname;                // 昵称 - 不一定存在
    odb::nullable<std::string> _description;             // 签名 - 不一定存在
    #pragma db type("varchar(64)")
    odb::nullable<std::string> _password;                // 密码 - 不一定存在
    #pragma db type("varchar(64)") index unique
    odb::nullable<std::string> _phone;                   // 手机号 - 不一定存在
    odb::nullable<std::string> _avatar_id;               // 头像文件ID - 不一定存在
};
```

关键点：

1. **`#pragma db` 注解不是语法，是给 ODB 编译器的元数据**。`object table("user")` 表示映射为表 `user`；`id auto` 表示自增主键；`type("varchar(64)")` 指定列类型；`index unique` 建唯一索引。普通 C++ 编译器会忽略这些注解。
2. **`odb::nullable<std::string>` 表达"该字段可能不存在"**。用户名注册的用户没有手机号，手机号注册的用户没有密码，所以这些字段可空。getter 取值前必须判空（`if (_nickname) return *_nickname;`），否则解引用空 optional 是未定义行为。
3. **`friend class odb::access`**：ODB 生成的代码需要直接读写私有成员，`odb::access` 被声明为友元。

### 2.2 表结构（ODB 生成）

用 `odb -d mysql --generate-schema` 生成的建表语句大致为：

```sql
CREATE TABLE `user` (
  `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  `version` BIGINT UNSIGNED NOT NULL,
  `user_id` varchar(64) NOT NULL,
  `nickname` varchar(64) NULL,
  `description` varchar(64) NULL,
  `password` varchar(255) NULL,
  `phone` varchar(64) NULL,
  `avatar_id` varchar(64) NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `user_id_i` (`user_id`),
  UNIQUE KEY `nickname_i` (`nickname`),
  UNIQUE KEY `phone_i` (`phone`)
) ENGINE=InnoDB;
```

`version` 是 `#pragma db object optimistic` 生成的乐观锁版本列；全新环境应执行 `scripts/sql/create_user_table.sql`，不能直接执行 ODB 生成且带有 `DROP TABLE` 的原始 SQL。已有课程旧表只按迁移说明升级，不用初始化脚本覆盖。2026-09-04 云端全新 `im` 库已应用该安全脚本，并通过 `SHOW CREATE TABLE` 核对上述列、长度和三个唯一索引；随后真实用户名注册与登录成功。

### 2.3 ODBFactory（`mysql.hpp`）——连接池

```cpp
std::unique_ptr<odb::mysql::connection_pool_factory> cpf(
    new odb::mysql::connection_pool_factory(conn_pool_count, 0));
auto res = std::make_shared<odb::mysql::database>(
    user, pswd, db, host, port, "", cset, 0, std::move(cpf));
```

- `connection_pool_factory(pool_count, 0)`：连接池上限与初始连接数。第二个参数 0 表示不预建连接（懒创建）。
- `odb::mysql::database` 构造参数依次是：用户名、密码、库名、主机、端口、socket、字符集、标志位、连接池工厂。
- 对应 conf：`-mysql_user/-mysql_pswd/-mysql_db/-mysql_host/-mysql_port/-mysql_cset/-mysql_pool_count`。
- **构造 `database` 对象本身不连接 MySQL**，连接在首次执行事务时才建立——所以单测可以安全构造，连不上库的代码路径不会挂。

### 2.4 UserTable（`mysql_user.hpp`）——事务包裹的仓储

```cpp
bool insert(const std::shared_ptr<User> &user) {
    try {
        odb::transaction trans(_db->begin());
        _db->persist(*user);
        trans.commit();
    } catch (std::exception &e) {
        LOG_ERROR("新增用户失败 {}:{}！", user->nickname(), e.what());
        return false;
    }
    return true;
}
```

- 每个操作都包在 `odb::transaction` 里：`_db->begin()` 开启 → 执行操作 → `trans.commit()` 提交；作用域结束未提交会自动回滚。
- 异常（连接失败、唯一约束冲突等）被 catch 住，记录日志返回 `false`/空指针，**调用方不接触 ODB 异常**。
- 查询用 `_db->query_one<User>(query::nickname == nickname)`，查不到返回 `nullptr`。

### 2.5 ODB 生成方式（CMake）

老师用 `add_custom_command(PRE_BUILD ...)` 在构建前执行：

```
odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time user.hxx
```

生成 `user-odb.hxx`（生成代码声明）与 `user-odb.cxx`（生成代码实现，编译进库），`user.hxx` 保持手写不改。

## 3. 三个关键理解点

1. **`#pragma db` + ODB 编译器 = 数据库的"编译期反射"**：实体里写注解，ODB 编译器读出注解生成 SQL 查询类和建表语句，编译器还帮你做类型检查（字段名拼错编译不过）。
2. **nullable 对应"注册方式差异"**：三种注册路径（用户名注册有密码无手机号、手机号注册有手机号无密码、手机号注册昵称初始为 user_id）导致字段可能不存在，可空字段 + 判空 getter 就是答案。
3. **事务 + 异常隔离是数据层的统一错误约定**：`UserTable` 只返回业务结果（bool/智能指针），ODB 异常不会漏出仓储，RPC 层无需知道 ODB 的存在。

## 4. 我们仓库方案

```
common/odb/                      # 新增公共数据层模块
├── include/im/odb/database_factory.h   # DatabaseFactory：对齐老师 ODBFactory
├── include/im/user/user.hxx            # User 实体（对齐老师 user.hxx，命名空间 im::user）
├── include/im/user/user_table.h        # UserTable 仓储（对齐老师 mysql_user.hpp）
└── CMakeLists.txt                      # ODB 编译器生成 + libodb 链接
tests/odb_user_test.cpp          # 新增测试（3 项单测 + 1 项 MySQL 集成）
```

- `im_odb` 库：`user.hxx` 头公开；生成代码 `user-odb.cxx` 编译进库；链接 `odb`、`odb-mysql`、`mysqlclient`。
- 根 CMake 在检测到 ODB 编译器与 libodb 时打开 `IM_ENABLE_ODB`。
- MySQL 集成测试读取 `IM_MYSQL_HOST/PORT/USER/PSWD` 环境变量：缺失则 `GTEST_SKIP`（不连库也全绿），设置后自动建临时库 `im_odb_test_<pid>`、建表、增删查改、DROP 清理，不污染正式库。

## 5. 测试清单（4 项）

| 编号 | 测试 | 是否连库 | 覆盖 |
|---|---|---|---|
| 1 | User 实体可空字段边界 | 否 | 两种构造下可空字段为空、getter 判空返回空串、赋值后可取回 |
| 2 | DatabaseFactory 连接池构造 | 否 | 连接池参数传递正确、返回非空、懒连接不抛异常 |
| 3 | UserTable 增删查改闭环 | 是 | insert → select_by_id/nickname → update → 再查询验证 |
| 4 | 唯一约束与缺失查询 | 是 | 重复 user_id insert 失败返回 false；查不存在的用户返回 nullptr |

预期：无 MySQL 环境 CTest 107/107（2 项集成测试 SKIP）；配好 MySQL 后 107/107 全过（新增 4 项，含 2 项真实库集成）。

## 6. Ubuntu 22.04 依赖安装（验收前执行）

```bash
sudo apt update
sudo apt install -y odb libodb-dev libodb-mysql-dev libmysqlclient-dev mysql-server
sudo systemctl enable --now mysql
# 创建仅供测试的账号（数据库对象构造不连库；集成测试用此账号建临时库）
sudo mysql -e "CREATE USER IF NOT EXISTS 'im_test'@'localhost' IDENTIFIED BY 'im_test_pwd'; GRANT ALL PRIVILEGES ON *.* TO 'im_test'@'localhost'; FLUSH PRIVILEGES;"
```

## 7. 本任务范围

- 新增：`common/odb/`（实体 + 连接池工厂 + 仓储）、`tests/odb_user_test.cpp`、根 CMake/tests CMake 接线、`verify_project_brpc.sh` 增加 ODB/MySQL 检测提示。
- 不触碰：`services/user` RPC 层、`InMemoryUserRepository`、已有 103 项测试。
- 验收：干净构建 + CTest（无 MySQL 时集成项 SKIP，设置 `IM_MYSQL_*` 后全过）。
