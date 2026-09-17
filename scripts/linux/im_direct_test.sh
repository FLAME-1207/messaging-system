#!/usr/bin/env bash

set -Eeuo pipefail

readonly script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly repo_root="$(cd "${script_dir}/../.." && pwd)"
readonly compose_file="${repo_root}/deploy/compose.direct-test.yaml"
readonly caddyfile="${repo_root}/deploy/direct-test/Caddyfile"
readonly env_file="${IM_DOCKER_ENV_FILE:-${repo_root}/config/local.docker.env}"

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：报告临时公网测试入口的失败原因并终止

info() {
    echo "[信息] $*"
} # info：报告临时公网测试入口的操作进度

require_tools() {
    command -v docker >/dev/null 2>&1 || fail "缺少 docker。"
    command -v curl >/dev/null 2>&1 || fail "缺少 curl。"
    docker compose version >/dev/null 2>&1 || fail "缺少 Docker Compose。"
    [[ -f "${env_file}" ]] || fail "缺少配置 ${env_file}。"
} # require_tools：确认 Docker、Compose、curl 和原完整栈配置可用

load_project_name() {
    local configured_name
    configured_name="$(sed -n 's/^IM_COMPOSE_PROJECT_NAME=//p' "${env_file}" | tail -n 1)"
    readonly core_project="${configured_name:-im-full-stack}"
    [[ "${core_project}" =~ ^[a-z0-9][a-z0-9_-]*$ ]] || fail "IM_COMPOSE_PROJECT_NAME 非法。"
    readonly edge_network="${core_project}_im_edge"
    export IM_COMPOSE_PROJECT_NAME="${core_project}"
} # load_project_name：从原完整栈配置取得项目名并定位其边缘网络

compose() {
    docker compose --env-file "${env_file}" -f "${compose_file}" "$@"
} # compose：只操作独立的 im-direct-test 代理项目

gateway_id() {
    local ids
    ids="$(docker ps -q --filter "label=com.docker.compose.project=${core_project}" \
        --filter 'label=com.docker.compose.service=gateway')"
    [[ "$(printf '%s\n' "${ids}" | sed '/^$/d' | wc -l)" -eq 1 ]] ||
        fail "完整栈中未找到唯一运行中的 gateway 容器。"
    printf '%s' "${ids}"
} # gateway_id：从 Compose 标签找出唯一的正式网关容器

check_core() {
    docker network inspect "${edge_network}" >/dev/null 2>&1 ||
        fail "完整栈边缘网络 ${edge_network} 不存在；请先启动完整栈。"
    local id
    id="$(gateway_id)"
    [[ "$(docker inspect --format '{{.State.Health.Status}}' "${id}")" == healthy ]] ||
        fail "正式 gateway 尚未健康。"
    docker inspect --format '{{json .NetworkSettings.Networks}}' "${id}" |
        grep -Fq "\"${edge_network}\"" || fail "正式 gateway 未接入 ${edge_network}。"
    local http_binding websocket_binding
    http_binding="$(docker inspect --format '{{json (index .NetworkSettings.Ports "9000/tcp")}}' "${id}")"
    websocket_binding="$(docker inspect --format '{{json (index .NetworkSettings.Ports "9001/tcp")}}' "${id}")"
    [[ "${http_binding}" == '[{"HostIp":"127.0.0.1","HostPort":"9000"}]' ]] ||
        fail "正式 HTTP 9000 不再唯一绑定 127.0.0.1；停止操作并排查。"
    [[ "${websocket_binding}" == '[{"HostIp":"127.0.0.1","HostPort":"9001"}]' ]] ||
        fail "正式 WebSocket 9001 不再唯一绑定 127.0.0.1；停止操作并排查。"
    info "正式网关健康，原 9000/9001 保持仅回环绑定。"
} # check_core：确保临时代理只连接健康网关且不改变正式网关的回环绑定

validate_config() {
    compose config --quiet || fail "临时代理 Compose 配置无效。"
    docker image inspect caddy:2.11.4-alpine >/dev/null 2>&1 ||
        fail "请先执行 docker pull caddy:2.11.4-alpine。"
    docker run --rm --network none --mount "type=bind,src=${caddyfile},dst=/etc/caddy/Caddyfile,readonly" \
        caddy:2.11.4-alpine caddy validate --config /etc/caddy/Caddyfile --adapter caddyfile ||
        fail "临时代理 Caddyfile 校验失败。"
} # validate_config：离线校验独立代理的 Compose 与 Caddy 路由

verify_proxy() {
    check_core
    local id
    id="$(compose ps -q proxy)"
    [[ -n "${id}" && "$(docker inspect --format '{{.State.Running}}' "${id}")" == true ]] ||
        fail "临时代理容器未运行。"
    local http_binding websocket_binding
    http_binding="$(docker inspect --format '{{json (index .NetworkSettings.Ports "19000/tcp")}}' "${id}")"
    websocket_binding="$(docker inspect --format '{{json (index .NetworkSettings.Ports "19001/tcp")}}' "${id}")"
    [[ "${http_binding}" == '[{"HostIp":"0.0.0.0","HostPort":"19000"}]' ]] ||
        fail "代理 HTTP 端口没有按预期唯一绑定 19000。"
    [[ "${websocket_binding}" == '[{"HostIp":"0.0.0.0","HostPort":"19001"}]' ]] ||
        fail "代理 WebSocket 端口没有按预期唯一绑定 19001。"
    local phone_status login_status websocket_status handshake_status
    phone_status="$(curl --silent --show-error --max-time 5 --output /dev/null --write-out '%{http_code}' \
        --request POST http://127.0.0.1:19000/service/user/get_phone_verify_code)" ||
        fail "无法连接代理 HTTP 端口。"
    [[ "${phone_status}" == 403 ]] || fail "开发手机号验证码入口未被拒绝：HTTP ${phone_status}。"
    login_status="$(curl --silent --show-error --max-time 5 --output /dev/null --write-out '%{http_code}' \
        --request POST --header 'Content-Type: application/x-protobuf' --data-binary '' \
        http://127.0.0.1:19000/service/user/username_login)" ||
        fail "用户名登录路由未能到达网关。"
    [[ "${login_status}" == 200 ]] || fail "用户名登录路由返回异常：HTTP ${login_status}。"
    websocket_status="$(curl --silent --show-error --max-time 5 --output /dev/null --write-out '%{http_code}' \
        http://127.0.0.1:19001/not-ws)" || fail "无法连接代理 WebSocket 端口。"
    [[ "${websocket_status}" == 404 ]] || fail "非 WebSocket 路由未被拒绝：HTTP ${websocket_status}。"
    handshake_status="$(curl --silent --max-time 3 --output /dev/null --write-out '%{http_code}' \
        --http1.1 --header 'Connection: Upgrade' --header 'Upgrade: websocket' \
        --header 'Sec-WebSocket-Version: 13' \
        --header 'Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==' \
        http://127.0.0.1:19001/ws || true)"
    [[ "${handshake_status}" == 101 ]] || fail "WebSocket 握手未通过代理：HTTP ${handshake_status}。"
    info "临时代理本机验证通过；公网连通性和云安全组来源限制仍需朋友外网实测。"
} # verify_proxy：验证公开端口、开发验证码拦截、用户名路由与 WebSocket 路径边界

main() {
    local action="${1:-}"
    [[ $# -eq 1 ]] || fail "用法：$0 {check|up|verify|status|logs|down}"
    require_tools
    load_project_name
    case "${action}" in
    check)
        check_core
        validate_config
        ;;
    up)
        check_core
        validate_config
        compose up -d --no-build
        verify_proxy
        ;;
    verify)
        verify_proxy
        ;;
    status)
        compose ps
        ;;
    logs)
        compose logs --tail 80 proxy
        ;;
    down)
        compose down --remove-orphans
        info "仅临时代理已关闭；完整栈容器、网络和数据未触碰。"
        ;;
    *)
        fail "未知操作：${action}。用法：$0 {check|up|verify|status|logs|down}"
        ;;
    esac
} # main：按命令检查、启停与验证独立的临时公网代理

main "$@"
