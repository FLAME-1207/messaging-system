# 文件服务 RPC 协议学习说明

## 1. 本阶段解决什么问题

`base.proto` 已经定义了文件上传、下载和聊天消息中的文件元信息结构，`file.proto` 再定义其他模块如何调用文件服务。协议只规定请求与响应的形状；文件保存位置、ID 生成、大小限制、权限校验和 Etcd 注册都属于后续业务实现。

核对基线是老师公开仓库 `master` 提交 `0238559`。本项目继续采用服务端版本作为 canonical 协议，避免服务端和 Qt 各自维护不兼容的数据结构。

## 2. 四个 RPC

| RPC | 输入 | 输出 | 用途 |
|---|---|---|---|
| `GetSingleFile` | 一个 `file_id` | 可选的 `FileDownloadData` | 下载单个文件 |
| `GetMultiFile` | repeated 文件 ID | 文件 ID 到下载数据的 map | 批量下载并按 ID 查找结果 |
| `PutSingleFile` | 一个 `FileUploadData` | 一个 `FileMessageInfo` | 上传单个文件并获得文件元信息 |
| `PutMultiFile` | repeated 上传数据 | repeated 文件元信息 | 批量上传并返回对应结果 |

生成这 4 个 RPC 不代表文件系统业务已经完成。本阶段不会创建文件服务进程，也不会把二进制写入磁盘。

## 3. 三种公共文件结构

- `FileUploadData`：客户端提供的文件名、声明大小和原始字节；
- `FileDownloadData`：服务端返回的文件 ID 和原始字节；
- `FileMessageInfo`：聊天消息引用文件所需的 ID、大小和名称，可按协议需要携带内容。

上传成功后返回 `FileMessageInfo`，是为了让消息系统保存和转发文件引用；没有必要把刚上传的整份内容再次回传。

## 4. 地址、身份与权限边界

请求中的 optional `user_id`、`session_id` 与用户协议含义相同：客户端通常把会话交给网关，网关鉴权后填入可信用户 ID；内部服务也可能直接使用用户 ID。optional 只提供 presence，不会自动验证身份、二选一或文件访问权限。

文件 ID 也不能等同于访问授权。即使调用方知道某个 `file_id`，服务端仍应在业务阶段决定它是否有权读取该文件。

## 5. 文件不存在与空文件不同

单文件下载响应中的 `file_data` 可以不存在。接收端需要区分：

- 没有 `file_data`：没有返回文件对象，通常应结合 `success` 和 `errmsg` 判断；
- 存在 `file_data`，但 `file_content` 为空：可能是合法的零字节文件；
- 存在内容：正常的非空文件。

Protobuf 只表示这些状态，不会自动保证 `success == true` 时一定存在 `file_data`，业务实现仍要校验响应组合。

## 6. repeated 与 map 不是同一种语义

批量下载请求使用 repeated 文件 ID，因此输入允许保留顺序，也可能出现重复 ID。服务端响应使用 map：每个文件 ID 最多对应一个结果，可以直接按 ID 查找，但不保证遍历顺序，重复键会被覆盖。

老师 Qt 版本把批量下载响应写成 repeated `FileDownloadData`，而服务端写成 map。两者的字段号虽然都是 4，但 map 在线上会编码为一组包含 key/value 的合成条目；旧客户端按普通 `FileDownloadData` 解析时可能把 key/value 错当成文件字段，而不一定干净地报错。因此本项目统一采用服务端 map 版本。

批量上传的响应仍使用 repeated `FileMessageInfo`。这通常暗示结果与输入顺序对应，但协议本身没有定义部分失败、漏项或重排规则，后续业务实现必须明确。

## 7. 声明大小与真实字节数

`FileUploadData.file_size` 只是调用方声明的数字，Protobuf 不会检查它是否等于 `file_content.size()`。文件服务必须验证：

- 声明大小不能为负；
- 声明大小与真实字节数一致；
- 文件名不能包含危险路径；
- 单文件和批量总大小不超过限制；
- 空文件是否允许由明确业务规则决定。

当前协议测试只证明数值和字节可以序列化，不把这些业务规则误写进 Protobuf。

## 8. 本任务测试边界

当前 7 项契约测试已经覆盖：

- `bite_im.FileService` 的 4 个方法及输入输出描述符；
- 关键字段编号与 `base.proto` 类型引用；
- optional 身份和单文件数据的 presence；
- repeated 输入顺序、map 按 ID 查找和重复键语义；
- 包含 `\0` 的二进制文件往返；
- 声明大小与真实内容不一致仍可编码的协议边界；
- 截断嵌套文件数据解析失败。

## 9. 学习验收问题

1. 为什么上传响应返回 `FileMessageInfo`，而不是再次返回完整 `FileUploadData`？
2. `file_size` 与 `file_content.size()` 不一致时，为什么 Protobuf 仍能序列化？应该由谁拒绝？
3. 批量下载响应使用 map 相比 repeated 有什么语义变化？为什么两端写法不一致可能很危险？
4. “没有返回 `file_data`”与“返回了内容为空的文件”有什么区别？只看 `file_content.empty()` 是否足够？
