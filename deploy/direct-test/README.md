# 双人短期直连测试入口

这是独立于正式 12 容器栈的临时 Caddy 代理。正式网关继续只在服务器回环地址监听 9000/9001；代理公开 19000/19001，并通过 `im_edge` 网络访问网关。不会改动数据库、镜像或网关容器。

仅在你和朋友短期测试时使用。这里是明文 HTTP/WS：用户名、密码、会话令牌及消息可被网络路径上的第三方看到或篡改。只用全新测试账号和不复用的密码，不传真实信息。短信验证码开发接口在代理层返回 403；手机号注册、手机号登录和换绑也不可用。

## 开始测试

先取得朋友当前的公网 IPv4。在腾讯云实例的安全组入站规则中，**只给这个 IPv4/32** 放行 TCP 19000 和 TCP 19001；需要自己从外网直连时，再给自己的公网 IPv4/32 添加同样两条规则。不要开放 9000/9001，也不要用 `0.0.0.0/0`。还要确认安全组中不存在覆盖这两个端口的既有“全部端口对所有来源开放”规则，否则新增窄规则没有保护效果。云安全组规则尚未生效前，别把链接发给朋友。

在服务器的仓库目录执行：

```bash
docker pull caddy:2.11.4-alpine
bash scripts/linux/test_im_direct_test.sh
bash scripts/linux/im_direct_test.sh up
bash scripts/linux/im_direct_test.sh verify
```

`up` 会先确认正式网关健康、原端口仍是唯一回环绑定，再校验代理配置。`verify` 只验证服务器本机代理；请让朋友从自己的网络实际连接，以确认腾讯云安全组规则和公网路径。

朋友解压 Windows 客户端的便携 ZIP 后，在含有 `im_qt_client.exe` 的目录用 PowerShell 启动：

```powershell
.\im_qt_client.exe --http-url http://49.234.20.229:19000 --websocket-url ws://49.234.20.229:19001/ws
```

这个公网 IP 来自本次测试服务器，若实例公网 IP 变化，需相应替换。朋友应使用自己的新测试账号。若客户端仍走默认 `127.0.0.1`，说明没有通过以上命令启动。

## 结束测试

先在腾讯云删除 TCP 19000/19001 的入站规则，再在服务器执行：

```bash
bash scripts/linux/im_direct_test.sh down
bash scripts/linux/im_direct_test.sh status
```

`down` 只删除独立代理容器；正式 12 容器和数据不受影响。`status` 应显示代理已停止。若出错，可用 `bash scripts/linux/im_direct_test.sh logs` 查看最近 80 行代理日志，不要把登录密码或会话令牌贴到公开聊天中。
