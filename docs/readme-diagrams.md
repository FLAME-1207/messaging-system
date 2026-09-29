# README 架构配图

这组图按当前 `master` 的源码与默认 Compose 配置绘制，描述已有实现，不将尚未合入的入口方案或未来的可靠性增强画成已交付能力。

## 图册

README 嵌入二倍分辨率 PNG，SVG 保留文字和连线，适合放大查看。两种格式均无外部图片依赖。

| 图 | 展示重点 | PNG | SVG |
|---|---|---|---|
| 微服务架构 | 网关、六个 RPC 服务与五个基础组件的职责 | [预览](assets/architecture/microservices.png) | [矢量图](assets/architecture/microservices.svg) |
| Qt 客户端分层 | 组合根、展示模型、控制器、业务接口、HTTP 与通知两条通道 | [预览](assets/architecture/qt-client-layers.png) | [矢量图](assets/architecture/qt-client-layers.svg) |
| 消息流转 | 在线通知、异步消费与持久化顺序 | [预览](assets/architecture/message-flow.png) | [矢量图](assets/architecture/message-flow.svg) |
| Docker 部署 | 回环入口、容器网络、数据挂载与密钥分离 | [预览](assets/architecture/docker-deployment.png) | [矢量图](assets/architecture/docker-deployment.svg) |

## 与实现的对应关系

- 微服务：各服务的 `services/*/src/main.cpp` 负责装配数据库、客户端、RPC 和注册发现依赖。[网关入口](../services/gateway/src/main.cpp)、[用户入口](../services/user/src/main.cpp)、[好友入口](../services/friend/src/main.cpp) 是阅读起点。概览没有画出所有服务间 RPC，例如好友服务读取用户资料和最近消息；它不是完整依赖拓扑。
- 客户端：[组合根](../client/qt/src/main.cpp) → [窗口装配与信号连接](../client/qt/src/app_window.cpp) → [HTTP 协议封装](../client/qt/src/protobuf_http_client.cpp) / [实时连接控制器](../client/qt/src/realtime_controller.cpp)。图中控制器名称省略 `Controller` 后缀；HTTP 箭头表示请求方向，返回响应沿原通道处理，WebSocket 箭头强调已鉴权后的通知方向。
- 消息：[网关 ProcessNewMessage](../services/gateway/src/http_processor.cpp) → [GetTransmitTarget](../services/transmit/src/message_transmit_service_impl.cpp) → [消息持久化 Handle](../services/message/src/message_persistence_handler.cpp)。网关跳过发送者自身，在线通知与存储消费并行推进，不能把 HTTP 成功解释为落库确认。
- 部署：[Compose 网络、端口、数据与 Secrets](../deploy/compose.yaml) → [部署脚本](../scripts/linux/im_compose.sh)。图中使用默认端口 `9000/9001`，不包含独立分支中的公网入口；SSH 隧道是默认回环部署的远程测试方式，不是 Qt 内置的隧道功能。

补充边界：文件服务保存字节，数据库保存消息记录与附件引用；Redis 在线状态不等于 WebSocket 连接对象。当前 RabbitMQ 发布与消费不提供端到端可靠投递承诺；文字索引 / 附件处理失败会中断本次落库流程。短信发送和语音识别默认采用可替换模拟接口。

## 重绘与验证

[绘图脚本](../scripts/docs/render_architecture.cjs) 是四张图的单一编辑源；修改后重新生成并提交 SVG 与 PNG，不要仅修改生成后的 SVG。

仅生成矢量图或检查源图一致性，只需要 Node.js（支持 `node:test` 的版本）：

```bash
node scripts/docs/render_architecture.cjs
node scripts/docs/render_architecture.cjs --check
```

PNG 导出额外需要 Node.js 的 `sharp` 模块，以及 Microsoft YaHei 或 Noto Sans CJK SC 中文字体。确保 `sharp` 位于 Node 的模块搜索路径中，或通过 `NODE_PATH` 指向已安装的工具依赖目录。字体影响 PNG 字形，跨系统重绘时应重新目视检查。

```bash
node scripts/docs/render_architecture.cjs --png
node scripts/docs/render_architecture.cjs --check --png
node --test scripts/docs/render_architecture.test.cjs
```

`--check --png` 不写文件，检查 SVG 与绘图源一致以及 PNG 的二倍尺寸；回归测试另外检查 XML 文本转义、非法参数失败路径、图片头与本地文档链接。它们不代替目视校对或源码事实核对。

发布前逐张检查中文字体、文字裁切、箭头方向和缩小到 README 宽度后的可读性。此目录不包含真实账号、服务器公网地址、聊天记录或密钥。
