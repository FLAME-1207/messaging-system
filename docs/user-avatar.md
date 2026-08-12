# 用户头像查询与修改课程核对

## 1. 本阶段范围

本阶段只核对并实现课程 `SetUserAvatar`、单个/批量资料查询时的头像补全，以及用户服务到文件服务的发现与 RPC 调用。

继续保持以下边界：

- 网关负责根据 Session 得到可信 `user_id`，用户服务不信任客户端自行声明的身份；
- MySQL 保存权威用户资料和 `avatar_id`，Elasticsearch 只保存用于搜索与回填的副本；
- 文件服务保存头像二进制，用户表和 Elasticsearch 不直接保存头像内容；
- 本阶段不实现手机号、短信、网关或 Qt；可靠 Outbox、文件垃圾回收和头像格式转换留到项目后期。

老师固定提交为 `0238559`，主要参考文件是：

- `code/server/user/source/user_server.hpp`；
- `code/server/file/source/file_server.hpp`；
- `code/server/proto/user.proto`、`file.proto` 和 `base.proto`；
- 服务端板书 `17.文件存储子服务.png` 与 `18.用户子服务.png`。

## 2. 老师实现的调用链

### 2.1 修改头像

老师的 `SetUserAvatar` 顺序是：

1. 按可信用户 ID 查询 MySQL，确认用户存在；
2. 从 Etcd 发现结果中选择文件服务 Channel；
3. 调用 `PutSingleFile` 上传 `bytes avatar`，取得新 `file_id`；
4. 把新 `file_id` 写入 MySQL 用户行；
5. 用完整用户文档覆盖 Elasticsearch；
6. 返回修改成功。

头像二进制不会进入用户表。用户表只保存长度较小的 `avatar_id`，因此用户资料记录不会随图片大小膨胀。

### 2.2 单个资料查询

`GetUserInfo` 先读取 MySQL 元数据。如果 `avatar_id` 为空，直接返回没有头像字节的 `UserInfo`；如果非空，则调用文件服务 `GetSingleFile`，把返回的 `file_content` 写入 `UserInfo.avatar`。

### 2.3 批量资料查询

`GetMultiUserInfo` 先严格批量查询用户，再收集非空 `avatar_id`，通过一次 `GetMultiFile` 获取头像，最后按 `file_id` 把二进制内容填回各个 `UserInfo`。

这样避免为每个用户单独进行一次 RPC，解决典型的 N+1 跨服务调用问题。

## 3. 当前工程已有能力

当前工程已经具备本阶段所需的大部分基础：

- `proto/rpc/user.proto` 已定义 `SetUserAvatar`，`UserInfo.avatar` 使用 `bytes`，可以安全携带 `\0`；
- `proto/rpc/file.proto` 已定义单个/批量上传下载；
- `services/file` 已实现真实 `PutSingleFile`、`GetSingleFile` 和 `GetMultiFile`；
- `common/storage` 使用 UUID 文件 ID，并拒绝非法 ID 与路径穿越；
- `common/etcd`、`common/channel` 已实现服务发现和轮转 Channel 管理；
- ODB 用户实体和 `UserProfileRecord` 已包含 `avatar_id`；
- Elasticsearch 覆盖写入接口已经接收 `avatar_id`；
- 当前 `GetUserInfo`、`GetMultiUserInfo` 会明确清空头像，适合在本阶段接入头像补全。

仍需最小新增：

1. 为用户服务定义可替换的头像文件访问接口，生产适配器内部使用文件服务 Stub，测试使用内存替身；
2. 为 `UserRepository`、ODB 表封装增加字段级 `UpdateAvatarId`，继续使用乐观并发重试，避免覆盖昵称或签名的并发修改；
3. 在用户服务启动入口中持有 `ServiceManager` 与 `Discovery`，关注 `/service/file_service`；
4. `SetUserAvatar` 完成上传、MySQL 字段更新和 ES 尽力同步；
5. 单查按需下载，批查先去重非空头像 ID，再进行一次批量下载。

## 4. 课程代码需要修正的地方

### 4.1 没有头像时不应依赖文件服务

老师的批量查询即使所有用户都没有头像，仍会选择文件服务并发送空的 `GetMultiFile`。这会导致纯元数据查询在文件服务离线时无意义地失败。

本项目应先收集非空 `avatar_id`：集合为空就跳过文件 RPC；集合非空才要求文件服务可用。

### 4.2 必须验证批量文件响应完整

老师通过 `file_map[user.avatar_id()]` 读取结果。`operator[]` 在键缺失时会插入默认对象，可能把“头像文件丢失”静默伪装成“空头像”。

本项目应使用 `find`，并验证每个请求的非空 `avatar_id` 都存在；任意缺失按严格语义让整次资料查询失败。

### 4.3 Elasticsearch 继续采用 2A 尽力同步

老师在 MySQL 已成功后，如果 ES 更新失败，仍把 `SetUserAvatar` 返回为失败。客户端重试会再次上传相同头像，制造更多孤儿文件，而且无法撤销已经完成的 MySQL 修改。

本项目继续沿用资料元数据阶段的 2A：MySQL 更新成功即 RPC 成功；ES 失败记录待补偿日志，不反向宣告头像修改失败。

### 4.4 上传和数据库更新不是同一事务

文件服务与 MySQL 无法共享本地事务。流程必须先上传得到 `file_id`，然后才能写用户表；若上传成功但 MySQL 更新失败，新文件会成为孤儿。

当前文件协议没有删除 RPC，因此本阶段无法安全补偿删除。应记录孤儿文件，项目后期通过删除接口、引用检查或定期垃圾回收处理，不能用通配符清理文件目录。

### 4.5 读取失败采用严格语义

当 MySQL 中 `avatar_id` 非空时，文件缺失、文件服务不可用或 RPC 失败都说明资料不完整。本阶段建议让单查或批查整体失败，不把故障伪装成“用户没有头像”。

如果 `avatar_id` 为空，则头像确实不存在，应跳过文件服务并正常返回元数据。

## 5. 推荐正式语义

推荐实现顺序如下：

```text
SetUserAvatar
  -> 校验可信 user_id 与头像大小
  -> 查询 MySQL 用户
  -> PutSingleFile
  -> UpdateAvatarId（MySQL 权威、字段级乐观并发更新）
  -> Elasticsearch 尽力覆盖
  -> 返回成功

GetUserInfo / GetMultiUserInfo
  -> 查询 MySQL 权威资料
  -> 收集非空 avatar_id
  -> 没有头像：直接返回
  -> 有头像：单次或批量调用文件服务
  -> 严格验证所有文件命中
  -> 填充 UserInfo.avatar
```

`bytes` 只表示二进制安全，不代表服务端已经验证图片格式。课程没有引入图片解码库，因此本阶段不伪造 MIME、宽高或图片真实性检查，只做非空和请求大小保护。

## 6. 实现与测试范围

用户已确认 `1A + 2A`。实现分支冻结为在 140 项稳定基线上新增 8 项，正式目标 CTest 148/148：5 项头像 RPC、1 项真实 MySQL 字段并发、1 项无可用文件节点时安全失败、1 项真实 Etcd/Channel/文件服务二进制往返。

Ubuntu 22.04 已完成正式验收：CTest 148/148、0 失败、总耗时 31.26 秒、脚本退出码 0；`brpc` 标签 57 项，MySQL、Elasticsearch/IK、临时 Redis 与头像文件服务发现均强制实测。

实现覆盖：

- 含零字节头像上传成功，MySQL 只保存 `file_id`，ES 收到同一 ID；
- 空头像和超过上限的头像在调用文件服务前被拒绝；
- 用户不存在时不上传文件；
- 文件服务不可用或上传失败时 MySQL、ES 均不修改；
- 上传成功但 MySQL 更新失败时 RPC 失败，并明确记录孤儿文件边界；
- 单查无头像时不调用文件服务，有头像时正确补全二进制；
- 单查文件缺失时严格失败；
- 批查对头像 ID 去重，只调用一次批量下载；
- 批查全部无头像时跳过文件服务；
- 批量响应缺少任一头像时整体失败；
- 昵称、签名和头像并发修改不会互相覆盖；
- 真实 Etcd、Channel 与文件服务适配器完成一条二进制头像往返链路。

## 7. 已确认语义与后续优化

### 7.1 当前采用 1A

空头像非法；合法范围为 1 字节到 2 MiB。新注册用户的 `avatar_id` 可以为空，此时资料查询正常返回空头像，由客户端展示默认头像；登录本身不要求上传头像。以后如需清除头像，单独设计明确接口，不让空字节同时表示“零字节文件”和“删除头像”。

### 7.2 当前采用 2A

本阶段不扩展文件协议，不立即删除旧头像。头像上传成功但 MySQL 更新失败时记录孤儿文件边界；头像成功切换后，旧文件也暂时保留。项目主要业务闭环后统一增加精确删除、引用检查或定期垃圾回收，禁止通配符清空文件目录。

后续 2B 优化需要扩展公共 `file.proto`、文件存储删除实现、用户服务切换后补偿、并发引用检查和失败恢复测试，因此不混入当前课程最小闭环。
