# 语音识别 RPC 协议学习说明

## 1. 本阶段的位置与边界

语音识别链路在最终架构中的位置是：Qt 客户端把语音请求交给网关，网关通过 brpc 调用语音识别服务，语音服务再把音频交给可替换的 ASR 实现并返回文字。

本阶段已经完成内部语音识别 RPC 契约学习、协议实现、生成规则和契约测试。当前明确不做：

- 不创建语音服务进程；
- 不调用真实或模拟 ASR；
- 不接入 Etcd、外部 SDK 或真实密钥；
- 不设计网关 HTTP 路径或 Qt 工程生成入口；
- 不并行整理其他服务协议。

## 2. 课程原始协议与 canonical 版本

本次读取老师仓库固定提交 `0238559de87edc8abf2206df2144abecde98c8b3`：

- 服务端：`code/server/proto/speech.proto`；
- Qt 客户端：`code/client/ChatClient/proto/speech_recognition.proto`。

两份协议都使用 `proto3`、`package bite_im` 和 `cc_generic_services = true`，都定义一个 `SpeechService`，其中只有一个 `SpeechRecognition` RPC。项目中的 `proto/rpc/speech.proto` 将以服务端版本为 canonical，因为它定义的是内部 brpc 服务契约。

## 3. 请求字段

`SpeechRecognitionReq` 的两份课程版本完全一致：

| 编号 | 字段 | 类型 | presence | 含义 |
|---:|---|---|---|---|
| 1 | `request_id` | `string` | 无 | 请求关联标识 |
| 2 | `speech_content` | `bytes` | 无 | 不透明的音频二进制内容 |
| 3 | `user_id` | `optional string` | 有 | 用户身份字段 |
| 4 | `session_id` | `optional string` | 有 | 登录会话字段，后续由网关用于鉴权 |

普通 proto3 `string` 和 `bytes` 没有显式 presence：接收端不能仅靠生成接口区分“没有设置”和“显式设置为空”。`optional string` 会生成 `has_*()`，可以区分未设置、显式空字符串和非空字符串。

但是 `optional` 只提供字段存在性，不会自动保证：

- `user_id` 和 `session_id` 至少存在一个；
- 两者只能存在一个；
- 两者同时存在时指向同一身份；
- `request_id` 非空或全局唯一。

这些都是后续网关或服务的业务校验规则。

## 4. 响应字段与服务端/Qt 差异

服务端 canonical `SpeechRecognitionRsp` 为：

| 编号 | 字段 | 类型 | presence | 含义 |
|---:|---|---|---|---|
| 1 | `request_id` | `string` | 无 | 与请求关联的标识 |
| 2 | `success` | `bool` | 无 | 业务处理结果 |
| 3 | `errmsg` | `optional string` | 有 | 失败原因 |
| 4 | `recognition_result` | `optional string` | 有 | 识别出的文字 |

Qt 版本把字段 3、4 定义为普通 `string`。它们的字段编号和 wire type 没变，因此非空字符串在线上通常仍能互相解析；差异在 presence 语义：

- 服务端能区分 `recognition_result` 未设置和显式设置为空；
- Qt 普通字符串解析后，两种情况都只表现为默认空字符串；
- Protobuf 不会自动要求 `success == true` 时必须存在非空识别结果，也不会要求 `success == false` 时必须存在错误信息。

因此后续契约测试要锁定服务端的 optional 版本，业务一致性则留给语音服务阶段处理。

## 5. `bytes` 能保证什么

`speech_content` 可以保存任意字节，包括 `\0` 和高位字节。在 C++ 中不能把第一个 `\0` 当成数据结束位置；设置和比较时必须保留实际长度。

但 `bytes` 只说明“这是一段二进制数据”，不会说明或校验：

- 音频是 WAV、PCM、MP3 还是其他格式；
- 采样率、位深、声道数和编码方式；
- 内容是否为空、是否损坏；
- 大小、时长是否超过限制；
- 外部 ASR 是否支持或能够识别。

因此“二进制往返成功”只证明 Protobuf 没有破坏字节，不等于音频合法或识别能够成功。

## 6. 三层成功必须分开

| 层次 | 成功代表什么 | 典型失败 |
|---|---|---|
| Protobuf 编解码 | 字节流符合消息的线格式 | 非空 length-delimited 字段被截断 |
| brpc 调用 | 请求完成传输和 RPC 调度 | 连接失败、超时、服务不存在 |
| 语音业务 | `SpeechRecognitionRsp.success == true` | 空音频、格式不支持、ASR 失败 |

例如 brpc 调用可以成功返回一份 `success == false` 的响应；这表示传输成功而业务失败。反过来，若 brpc 已超时，就不能把尚未可信返回的 `success` 当成业务结果。

## 7. 契约测试范围

当前 7 项契约测试已经覆盖：

1. package、服务全名、唯一 RPC 及输入输出类型；
2. 字段编号、类型和 optional presence；
3. 含 `\0` 和高位字节的音频二进制往返；
4. 身份字段未设置、显式空值和非空值；
5. 成功与失败响应的字段往返；
6. 空音频或响应字段矛盾仍可编码，用来证明业务校验不属于 Protobuf；
7. 截断非空 length-delimited 数据后解析失败。

正式验收要求在 Ubuntu 22.04 使用 Protobuf 3.12.4 完成干净构建和完整 CTest，并确保已有 52 项测试不回退。`8e60edf` 已于 2026-08-06 完成该验收：CTest 59/59、0 失败、总耗时 0.66 秒、验证脚本退出码为 0。

## 8. 理解题

1. `speech_content` 中包含 `\0` 和 `0xFF` 仍能完成序列化往返，为什么这不能证明它是一段合法音频？
2. `user_id` 和 `session_id` 的 `has_*()` 能告诉服务端什么，又不能保证什么？请同时考虑“两者都没传”和“两者都传了”。
3. 请分别说明 brpc 超时、Protobuf 数据截断、brpc 正常返回但 `success == false` 属于哪一层失败。
4. 服务端未设置 `recognition_result` 与显式设置为空字符串时，服务端 optional 接口和 Qt 普通 string 接口分别能看到什么差异？

## 9. 学习验收记录

2026-08-05 学习验收通过：

- 能够说明 Protobuf 只保证二进制字段按线格式往返，不验证音频格式、内容和大小等业务合法性；
- 能够说明 optional presence 可以区分未设置和显式空值，但身份字段缺失、同时存在或相互冲突仍需业务层校验；
- 能够区分 brpc 传输/RPC 失败、Protobuf 编解码失败和响应 `success == false` 的业务失败；
- 能够说明服务端 optional 字段保留 presence，而 Qt 普通字符串会把未设置和显式空值都表现为空字符串。

学习门槛关闭后已经完成课程语音协议、Protobuf 生成规则和契约测试；Linux 59 项完整回归也已通过，并随验收记录合并到 `master@f99112a`。该阶段仍未实现语音服务业务。

## 10. Linux 验收记录

2026-08-06，`feature/speech-proto@8e60edf` 在 Ubuntu 22.04 使用 brpc 1.16.0 与 Protobuf/protoc 3.12.4 完成正式验证：

- CTest 59/59 通过，0 个失败；
- 新增 7 项语音协议契约测试，此前 52 项测试未回退；
- 总测试时间 0.66 秒；
- `brpc` 与 `config` 标签各保持 8 项；
- 验证脚本退出码为 0；
- 清理两个旧的独立构建目录后，Linux 功能分支工作树干净。

该结果只关闭语音 RPC 协议门槛，不表示语音服务、模拟 ASR、真实 SDK 或 Etcd 已经实现。
