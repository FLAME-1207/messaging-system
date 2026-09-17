#!/usr/bin/env bash

set -Eeuo pipefail

readonly script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly repo_root="$(cd "${script_dir}/../.." && pwd)"
readonly script="${script_dir}/im_direct_test.sh"
readonly compose="${repo_root}/deploy/compose.direct-test.yaml"
readonly caddy="${repo_root}/deploy/direct-test/Caddyfile"
passed=0

assert_contains() {
    local file="$1" expected="$2" description="$3"
    grep -Fq -- "${expected}" "${file}" || {
        echo "[失败] ${description}" >&2
        exit 1
    }
    passed=$((passed + 1))
    echo "[通过] ${description}"
} # assert_contains：核对临时代理的关键安全边界和路由配置

bash -n "${script}"
passed=$((passed + 1))
echo '[通过] 启停脚本语法'
assert_contains "${compose}" 'name: im-direct-test' '代理与正式栈分属不同 Compose 项目'
assert_contains "${compose}" '0.0.0.0:19000:19000/tcp' '仅新 HTTP 测试端口公开'
assert_contains "${compose}" '0.0.0.0:19001:19001/tcp' '仅新 WebSocket 测试端口公开'
assert_contains "${compose}" 'external: true' '复用而不接管正式栈边缘网络'
assert_contains "${compose}" 'read_only: true' '代理容器文件系统只读'
assert_contains "${caddy}" 'respond "Phone verification is unavailable during direct testing" 403' '开发手机号入口拒绝'
assert_contains "${caddy}" '/service/user/phone_register' '手机号注册被同一拒绝规则覆盖'
assert_contains "${caddy}" '/service/user/phone_login' '手机号登录被同一拒绝规则覆盖'
assert_contains "${caddy}" '/service/user/set_phone' '手机号换绑被同一拒绝规则覆盖'
assert_contains "${caddy}" 'method POST' 'HTTP 业务路由仅接受 POST'
assert_contains "${caddy}" 'reverse_proxy gateway:9000' 'HTTP 请求转发到内部网关'
assert_contains "${caddy}" 'handle /ws {' 'WebSocket 只接受 /ws 路径'
assert_contains "${caddy}" 'reverse_proxy gateway:9001' 'WebSocket 请求转发到内部网关'
assert_contains "${caddy}" 'respond "Not found" 404' '未知路径拒绝'
assert_contains "${script}" 'compose down --remove-orphans' '关闭只移除独立代理项目'

if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1 &&
    docker image inspect caddy:2.11.4-alpine >/dev/null 2>&1; then
    docker run --rm --network none --mount "type=bind,src=${caddy},dst=/etc/caddy/Caddyfile,readonly" \
        caddy:2.11.4-alpine caddy validate --config /etc/caddy/Caddyfile --adapter caddyfile
    passed=$((passed + 1))
    echo '[通过] Caddy 真实解析配置'
else
    echo '[跳过] 本机无可用 Docker/Caddy 镜像；云服务器 up 前会强制执行真实校验。'
fi

echo "[信息] 临时公网测试入口静态检查通过：${passed} 项。"
