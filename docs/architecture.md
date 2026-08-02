# 系统架构基线

## 服务关系

```mermaid
flowchart LR
    Client["Qt 桌面客户端<br/>界面 + 网络 + 本地状态"]
    Gateway["网关服务<br/>HTTP + WebSocket"]
    User["用户管理服务"]
    Friend["好友管理服务"]
    File["文件管理服务"]
    Storage["消息存储服务"]
    Transmit["消息转发服务"]
    Speech["语音识别服务"]
    Redis[("Redis")]
    MySQL[("MySQL")]
    ES[("Elasticsearch")]
    MQ[("RabbitMQ")]
    Etcd[("Etcd")]
    Files[("文件存储")]

    Client -->|"HTTP POST + Protobuf"| Gateway
    Gateway -->|"WebSocket + Protobuf 通知"| Client
    Gateway -->|"brpc + Protobuf"| User
    Gateway -->|"brpc + Protobuf"| Friend
    Gateway -->|"brpc + Protobuf"| File
    Gateway -->|"brpc + Protobuf"| Storage
    Gateway -->|"brpc + Protobuf"| Transmit
    Gateway -->|"brpc + Protobuf"| Speech
    Gateway --> Redis
    User --> MySQL
    Friend --> MySQL
    Storage --> ES
    File --> Files
    Transmit --> MQ
    MQ --> Storage
    MQ --> File
    User -.-> Etcd
    Friend -.-> Etcd
    File -.-> Etcd
    Storage -.-> Etcd
    Transmit -.-> Etcd
    Speech -.-> Etcd
    Gateway -.-> Etcd
```

## 协议边界

1. 客户端大部分业务采用 HTTP POST，请求和响应正文使用 Protobuf。
2. 登录成功后由后台生成 `session_id`；除注册、登录和验证码外，请求必须携带该会话标识。
3. WebSocket 建立后，客户端使用 `session_id` 完成连接鉴权，服务端通过长连接主动推送通知。
4. 微服务注册到 Etcd，网关和其他调用方通过服务发现获取 brpc 节点。
5. 消息转发服务计算会话成员并生成完整消息，同时通过 RabbitMQ 交给存储服务异步持久化。

## 实现原则

- 第一条纵向闭环是：用户名注册 → 登录 → 获取个人信息 → 会话鉴权。
- 第二条纵向闭环是：添加好友 → 创建会话 → 发送文字消息 → 实时推送 → 历史查询。
- Qt 客户端按业务闭环同步推进：先完成登录，再完成好友与会话，最后完成文件和语音能力。
- 公共 Protobuf 协议要同时支持 Qt 客户端和服务器；服务器内部 RPC 字段不得无意暴露给界面层。
- 短信、语音识别和复杂文件消息安排在核心聊天链路稳定之后。
- 课程指定架构与个人增强分开记录，避免学习过程中发生无意的技术替换。
