# base.proto 学习与实现说明

## 1. 它解决什么问题

`base.proto` 定义的是多个服务共同交换的业务数据，不定义某个具体服务的 RPC。用户服务、好友服务、消息转发、消息存储、文件服务、通知和网关都需要理解“用户、会话、消息和文件”这些相同概念，因此它们必须共享一份稳定的数据契约。

如果每个服务分别定义一套 `UserInfo` 或 `MessageInfo`，字段很容易发生漂移：一个服务把字段 3 当昵称，另一个服务把字段 3 当手机号。公共协议的价值就是让字段名称、类型和编号只有一个权威来源。

本项目保留课程 `bite_im` 包名和老师服务端的字段编号，生成的 C++ 类型位于 `bite_im::` 命名空间。注册 RPC 最初使用阶段性 `im.rpc.user` 包，后续用户协议任务已经统一迁移为 `bite_im`。

老师文件中的 `cc_generic_services` 只影响 `service` 代码生成；`base.proto` 没有定义 RPC service，因此本项目不加入这个无效选项。

## 2. 公共结构之间的关系

| 结构 | 表示什么 | 主要使用者 |
|---|---|---|
| `UserInfo` | 可公开传输的用户资料，不含密码和会话令牌 | 用户、好友、转发、存储、通知、网关 |
| `ChatSessionInfo` | 聊天列表中的一个会话摘要，可带上一条消息 | 好友、消息、通知、网关、Qt |
| `MessageType` | 文字、图片、文件、语音四种正文类型 | 转发、存储、网关、Qt |
| `MessageContent` | 类型判别值和 oneof 正文 | 转发、存储、通知、网关、Qt |
| `MessageInfo` | 消息 ID、会话、Unix 秒级时间戳、发送者和正文 | 转发、存储、好友、通知、网关、Qt |
| `FileUploadData` | 上传时的文件名、大小和二进制内容 | 文件服务 |
| `FileDownloadData` | 下载时的文件 ID 和二进制内容 | 文件服务 |

具体正文由四个小结构表示：`StringMessageInfo`、`ImageMessageInfo`、`FileMessageInfo` 和 `SpeechMessageInfo`。

## 3. 为什么使用 oneof

`MessageContent` 中的 `oneof msg_content` 保证一条消息最多保存一种正文：

```cpp
bite_im::MessageContent content;
content.set_message_type(bite_im::STRING);
content.mutable_string_message()->set_content("hello");
```

如果随后调用 `mutable_image_message()`，Protobuf 会自动清除原来的 `string_message`。C++ 中可以使用 `msg_content_case()` 判断当前正文分支。

需要特别注意：`message_type` 和 `oneof` 是两个独立状态。下面这种不一致数据在 Protobuf 层仍然合法：

```cpp
content.set_message_type(bite_im::IMAGE);
content.mutable_string_message()->set_content("mismatched");
```

因此后续消息转发和存储服务必须增加业务校验，确保枚举与 oneof 分支一致。`base.proto` 只负责数据结构，不能替代业务规则。

## 4. optional 与字段存在性

普通 proto3 标量字段只有默认值，不能区分“没有设置”和“显式设置为空字符串或 0”。`optional` 会生成 `has_*()` 和 `clear_*()`，让服务端能够区分：

- 客户端没有上传 `file_size`；
- 客户端明确上传了大小为 0 的空文件。

项目固定 protoc 3.12.4。该版本的 proto3 optional 仍需显式传入 `--experimental_allow_proto3_optional`；从 3.15 起才默认启用。项目因此为使用 optional 的 `base.proto` 和 `user.proto` 使用显式 `protoc` 生成命令，而不是假定 CMake 3.22 的 `protobuf_generate_cpp()` 能传递该选项。

参考：[Protobuf 字段存在性说明](https://protobuf.dev/programming-guides/field_presence/)、[Protobuf 3.12.0 发布说明](https://github.com/protocolbuffers/protobuf/releases/tag/v3.12.0)、[CMake 3.22 FindProtobuf](https://cmake.org/cmake/help/v3.22/module/FindProtobuf.html)。

## 5. bytes、string 和时间戳

- `string` 用于 UTF-8 文本和标识符；
- `bytes` 用于头像、图片、语音和文件原始数据，可以包含 `\0`；
- `int64 file_size` 避免大文件大小超过 32 位整数；
- `MessageInfo.timestamp` 在本项目中固定为 Unix 秒级时间戳，与老师服务端的 `time(nullptr)` 和 `from_time_t()` 用法保持一致。

Protobuf 只保存字节，不限制文件大小。上传大小限制、文件名合法性和正文大小必须由后续文件服务校验。

## 6. 字段兼容规则

字段编号属于线上协议的一部分，比字段在文件中的排列位置更重要：

1. 已发布字段不得修改编号；
2. 删除字段后不得复用旧编号，后续应使用 `reserved`；
3. 不随意修改字段类型；
4. 新字段优先使用新的编号，旧客户端会把未知字段安全跳过；
5. 枚举的 0 值是默认值。课程为了线格式兼容保留 `STRING = 0`，所以业务层仍需结合 oneof 判断消息是否完整；
6. 服务端和 Qt 必须从同一份 canonical `base.proto` 生成代码，不能各维护一份逐渐分叉的副本。

老师 Qt 目录中的 `base.proto` 还存在一个未发现真实用途的通用 `Message` 包装，并把 `FileMessageInfo.file_size/file_name` 写成非 optional。本任务采用老师服务端版本作为权威结构，不加入该包装；optional 与非 optional 的字段号和线类型相同，但本项目统一保留更明确的字段存在性。

## 7. 本任务测试覆盖

`tests/base_proto_test.cpp` 覆盖：

- 关键字段编号和枚举值；
- 用户头像和文件中包含零字节的二进制往返；
- optional 的未设置、空字符串和零值边界；
- oneof 分支切换自动清理；
- `message_type` 与 oneof 可能不一致的协议边界；
- 会话、上一条消息、发送者和正文的嵌套往返；
- 截断数据解析失败。

测试只验证协议契约，不实现用户、消息或文件业务。

## 8. 学习验收问题

完成阅读后，应当能够回答：

1. 为什么 `UserInfo` 不能包含密码？
2. 为什么图片和文件正文使用 `bytes`，而不是 `string`？
3. `optional int64 file_size` 的“未设置”和“设置为 0”有什么区别？
4. `oneof` 如何保证只保留一种正文？
5. 为什么仍然需要业务层检查 `message_type` 与 `oneof`？
6. 为什么已经发布的字段编号不能重复使用？
