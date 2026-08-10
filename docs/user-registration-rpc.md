# 用户名注册 RPC 第一闭环

## 本阶段目标

本阶段只实现课程用户服务中的第一个业务接口：用户名注册。接口沿用课程的核心命名和字段：`UserRegisterReq`、`UserRegisterRsp` 与 `UserService.UserRegister`。原型最初使用 `im.rpc.user` 包；在完整用户协议对齐阶段已经迁移为课程 `bite_im` 包，注册业务规则保持不变。

该文档最初记录内存注册原型。真实注册阶段已经把调用链升级为：

```text
UserService_Stub
    -> brpc Server
    -> UserServiceImpl::UserRegister
    -> UserRepository::CheckNickname
    -> PasswordHasher::Hash
    -> UserRepository::CreateUser
    -> OdbUserRepository -> UserTable -> MySQL
```

## 业务规则

- `request_id` 原样写回响应，方便后续网关串联日志和请求。
- 昵称长度为 3 到 15，只能包含 ASCII 字母、数字、下划线和连字符。
- 密码长度为 6 到 15，只能包含 ASCII 字母和数字。
- 昵称在 MySQL 中全局唯一，预查询负责友好提示，数据库唯一索引处理并发竞态。
- 密码只保存 PBKDF2-HMAC-SHA256 的算法参数、随机盐和摘要，不保存明文。
- 成功响应设置 `success=true`；格式错误或重复昵称设置 `success=false` 并提供 `errmsg`。

## 当前依赖边界

`InMemoryUserRepository` 现在只作为快速 RPC 测试替身。正式可执行程序固定组装 `DatabaseFactory -> UserTable -> OdbUserRepository`，ODB/MySQL 缺失时 CMake 直接失败，不会退回进程内数据。

后续登录直接复用 `PasswordHasher::Verify()`；Redis 用于登录会话和状态，Elasticsearch 用于用户搜索，cpp-httplib 用于网关 HTTP 接入，这些仍不属于本次真实注册最小闭环。

## Linux 验证

```bash
git pull --ff-only origin master
bash -n scripts/linux/verify_project_brpc.sh
bash scripts/linux/verify_project_brpc.sh
```

脚本会清理 `build/brpc-linux`、重新配置和全量编译，再执行所有测试。机器只有 2 核 2GB 时保持默认并发 2；若内存紧张可使用：

```bash
IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh
```

测试覆盖合法注册、重复昵称、格式边界、密码哈希、存储故障、插入竞态，以及跨服务实例的真实 MySQL 持久化。Ubuntu 22.04 已通过 CTest 124/124；完整命令、迁移步骤和验收结果见 `docs/user-service-registration.md`。
