# 用户名注册 RPC 第一闭环

## 本阶段目标

本阶段只实现课程用户服务中的第一个业务接口：用户名注册。接口沿用课程的核心命名和字段：`UserRegisterReq`、`UserRegisterRsp` 与 `UserService.UserRegister`。原型最初使用 `im.rpc.user` 包；在完整用户协议对齐阶段已经迁移为课程 `bite_im` 包，注册业务规则保持不变。

当前调用链如下：

```text
UserService_Stub
    -> brpc Server
    -> UserServiceImpl::UserRegister
    -> UserRepository::InsertNickname
    -> InMemoryUserRepository
```

## 业务规则

- `request_id` 原样写回响应，方便后续网关串联日志和请求。
- 昵称长度为 3 到 15，只能包含 ASCII 字母、数字、下划线和连字符。
- 密码长度为 6 到 15，只能包含 ASCII 字母和数字。
- 同一服务进程内昵称必须唯一。
- 成功响应设置 `success=true`；格式错误或重复昵称设置 `success=false` 并提供 `errmsg`。

## 当前依赖边界

`InMemoryUserRepository` 是可替换的阶段性实现，只维护昵称集合，用于验证业务与 RPC 闭环。它不保存密码，服务重启后注册数据也会清空。因此当前版本不是完整账号系统，不能用于正式部署。

后续实现登录前，应先确定课程阶段对应的密码摘要方案，再用 MySQL/ODB 仓储替换内存仓储。Redis 用于登录会话和状态，Elasticsearch 用于用户搜索，cpp-httplib 用于网关 HTTP 接入；这些依赖不属于本次注册 RPC 的最小验收范围。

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

测试覆盖合法注册、重复昵称、昵称长度和字符边界，以及密码长度和字符边界，并且都通过真实 brpc Channel 与生成的 Stub 调用服务。
