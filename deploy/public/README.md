# 公网 443 HTTPS/WSS 入口

这是一个独立的 Caddy Compose 项目，只加入现有 `im_edge` 网络，不重建已有 12 个容器。公网只发布 TCP 443；原网关的宿主机 9000/9001 必须继续只绑定 `127.0.0.1`。Caddy 使用 HTTPS 转发 `/service/*` 的 POST 请求，并将 `/ws` 升级为 WSS。默认拦截使用开发短信验证码的四条手机号路由、公开用户名注册；其他路径返回 404。

此配置只解决传输加密和最小公网入口，不等于生产安全验收：用户名登录尚需限流与监控，开发短信码和模拟语音识别不能作为真实公网能力，消息存储失败后的 ACK 与 Redis 在线标记无 TTL 也仍是已知问题。给朋友试用时请在云防火墙尽可能限制 443 来源，绝不放开 9000/9001、数据库或其他内部端口。

## 前提

1. 持有可管理 DNS 的真实域名，例如 `chat.yourdomain.cn`；创建 A 记录指向云服务器公网 IPv4。若存在 AAAA 记录，也必须指向这台服务器的可达 IPv6，否则先删除错误的 AAAA。首次签证书时使用直连的 DNS 记录，不要让 CDN 代理截获 443 上的 ACME TLS-ALPN 验证。
2. 云安全组和服务器防火墙允许入站 TCP 443；只需 443，不需要为此入口开放 80。没有可用域名时不要执行 `up`，先继续使用 SSH 隧道。不要使用 IP 地址或自签名证书绕过验证。
3. 原 `im-full-stack` 已通过 `scripts/linux/im_compose.sh verify`，网关 9000/9001 仍只在宿主机回环地址。确认公网 443 未被其他服务占用。
4. 先通过私有 SSH 隧道为朋友创建独立账号。公网入口暂不允许注册、手机号认证或换绑；不要共享自己的账号，更不要将开发验证码发给朋友。

## 准备和启动

在服务器的仓库目录执行：

```bash
cp deploy/public.env.example config/local.public.env
chmod 600 config/local.public.env
# 编辑 config/local.public.env，将 IM_PUBLIC_DOMAIN 改为真实域名。
scripts/linux/test_im_public_https.sh
scripts/linux/im_public_https.sh check
scripts/linux/im_public_https.sh up
```

`up` 会先核对核心网关健康、原端口仅回环绑定、域名 A 记录可解析，再拉取固定 Caddy 镜像、验证 Caddyfile、启动独立入口，并在本机验证公开 CA 证书和 403 拦截。首次签发证书可能需要短暂等待。若最后的证书验证失败，入口容器可能已启动；先用 `scripts/linux/im_public_https.sh status` 和 `scripts/linux/im_public_https.sh logs` 检查 DNS、云防火墙、443 占用与 ACME 错误，不要关闭 TLS 校验。

证书和私钥位于独立 Compose 命名卷 `im-public-edge_caddy_data`。后续使用 `scripts/linux/im_public_https.sh down` 只停这个入口并保留证书卷；不要执行 `docker compose down -v`。备份服务器时也要保护这份卷及其私钥。

## 验收与客户端

```bash
scripts/linux/im_public_https.sh verify
scripts/linux/im_public_https.sh status
```

`verify` 只能证明本机以真实域名校验证书，并检查开发验证码与公开注册确实返回 403。还必须从外部网络用 Qt 客户端测试用户名登录、WSS 握手、双端消息收发和断线重登；不能把 `verify` 当成公网或第三方 Windows 设备验收。客户端启动时传入：

```text
--http-url https://chat.yourdomain.cn --websocket-url wss://chat.yourdomain.cn/ws
```

域名应换成 `config/local.public.env` 中的真实值。Windows 应使用正常受信任的系统 CA，不应关闭证书验证。建议先确认浏览器访问 `https://你的域名/` 得到可信证书与 404，再测试客户端。

## 回退

```bash
scripts/linux/im_public_https.sh down
```

然后在云安全组关闭 443。此操作不触及原 12 个容器、数据目录或本机 SSH 隧道。需要排查时可以执行 `status`、查看 Caddy 日志，但不要在日志或仓库中粘贴账号密码、会话令牌、验证码或私钥。
