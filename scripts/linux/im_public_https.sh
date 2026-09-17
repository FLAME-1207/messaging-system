#!/usr/bin/env bash
set -Eeuo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
compose_file="$repo_root/deploy/compose.public.yaml"
env_file="${IM_PUBLIC_ENV_FILE:-$repo_root/config/local.public.env}"

validate_domain() {
    local domain="$1" label
    local -a labels
    [[ ${#domain} -le 253 && "$domain" == *.* ]] || return 1
    [[ "$domain" != .* && "$domain" != *. && "$domain" != *..* ]] || return 1
    [[ "$domain" != example.com && "$domain" != *.example.com ]] || return 1
    [[ "$domain" != example.net && "$domain" != *.example.net ]] || return 1
    [[ "$domain" != example.org && "$domain" != *.example.org ]] || return 1
    IFS='.' read -r -a labels <<< "$domain"
    (( ${#labels[@]} >= 2 )) || return 1
    for label in "${labels[@]}"; do
        [[ "$label" =~ ^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$ ]] || return 1
    done
    [[ "${labels[${#labels[@]}-1]}" =~ ^[a-z]{2,63}$ ]]
}

read_public_env() {
    local line key value
    domain=''
    core_project='im-full-stack'
    [[ -f "$env_file" ]] || { echo "[失败] 缺少 $env_file；先复制 deploy/public.env.example 并填写真实域名。" >&2; return 1; }
    while IFS= read -r line || [[ -n "$line" ]]; do
        line="${line%$'\r'}"
        [[ -z "$line" || "$line" == \#* ]] && continue
        [[ "$line" == *=* ]] || { echo "[失败] 公网配置存在无效行。" >&2; return 1; }
        key="${line%%=*}"
        value="${line#*=}"
        case "$key" in
            IM_PUBLIC_DOMAIN) domain="$value" ;;
            IM_CORE_PROJECT_NAME) core_project="$value" ;;
            *) echo "[失败] 公网配置只允许 IM_PUBLIC_DOMAIN 和 IM_CORE_PROJECT_NAME。" >&2; return 1 ;;
        esac
    done < "$env_file"
    validate_domain "$domain" || { echo "[失败] IM_PUBLIC_DOMAIN 必须是真实的小写 DNS 域名，不能使用示例域名、IP 或 URL。" >&2; return 1; }
    [[ "$core_project" =~ ^[a-z][a-z0-9_-]{0,62}$ ]] || { echo "[失败] IM_CORE_PROJECT_NAME 无效。" >&2; return 1; }
}

compose() {
    IM_PUBLIC_DOMAIN="$domain" IM_CORE_PROJECT_NAME="$core_project" \
        docker compose -f "$compose_file" "$@"
}

check_core() {
    local gateway_id binding port
    command -v docker >/dev/null || { echo '[失败] 未安装 Docker。' >&2; return 1; }
    docker compose version >/dev/null
    compose config --quiet
    docker network inspect "${core_project}_im_edge" >/dev/null
    gateway_id="$(docker ps --filter "label=com.docker.compose.project=$core_project" \
        --filter 'label=com.docker.compose.service=gateway' --format '{{.ID}}')"
    [[ -n "$gateway_id" && "$gateway_id" != *$'\n'* ]] || { echo '[失败] 找不到唯一的运行中网关容器。' >&2; return 1; }
    [[ "$(docker inspect --format '{{.State.Health.Status}}' "$gateway_id")" == healthy ]] || {
        echo '[失败] 网关容器尚未健康。' >&2; return 1;
    }
    [[ "$(docker inspect --format "{{if index .NetworkSettings.Networks \"${core_project}_im_edge\"}}yes{{end}}" "$gateway_id")" == yes ]] || {
        echo '[失败] 网关未接入预期的 im_edge 网络。' >&2; return 1;
    }
    for port in 9000 9001; do
        binding="$(docker port "$gateway_id" "$port/tcp")"
        [[ "$binding" =~ ^127\.0\.0\.1:[0-9]+$ ]] || {
            echo "[失败] 网关 $port 端口并非唯一的 127.0.0.1 绑定。" >&2; return 1;
        }
    done
    echo '[通过] 核心栈健康，网关 9000/9001 仅绑定宿主机回环地址。'
}

validate_caddyfile() {
    docker run --rm --network none --env "IM_PUBLIC_DOMAIN=$domain" \
        --mount "type=bind,source=$repo_root/deploy/public,target=/etc/caddy,readonly" \
        caddy:2.11.4-alpine caddy validate --config /etc/caddy/Caddyfile
}

verify_edge() {
    local code attempt
    check_core
    command -v curl >/dev/null || { echo '[失败] 未安装 curl。' >&2; return 1; }
    [[ "$(compose ps --status running --services caddy)" == caddy ]] || {
        echo '[失败] Caddy 容器未运行。' >&2; return 1;
    }
    for attempt in {1..12}; do
        code="$(curl --silent --show-error --max-time 10 --output /dev/null \
            --request POST --data-binary '' --write-out '%{http_code}' \
            --noproxy '*' --resolve "$domain:443:127.0.0.1" \
            "https://$domain/service/user/get_phone_verify_code" 2>/dev/null)" || code=''
        [[ "$code" == 403 ]] && break
        sleep 5
    done
    [[ "$code" == 403 ]] || {
        echo '[失败] 443 的可信 HTTPS 或开发验证码拦截未通过；检查 DNS、证书和 Caddy 日志。' >&2; return 1;
    }
    code="$(curl --silent --show-error --max-time 10 --output /dev/null \
        --request POST --data-binary '' --write-out '%{http_code}' \
        --noproxy '*' --resolve "$domain:443:127.0.0.1" \
        "https://$domain/service/user/username_register")"
    [[ "$code" == 403 ]] || { echo '[失败] 公开注册未被拦截。' >&2; return 1; }
    echo "[通过] https://$domain:443 证书可信，开发验证码和公开注册均被拦截。"
    echo '[待人工验证] 用 Qt 客户端分别测试 HTTPS 登录、WSS 建连和双端消息。'
}

action="${1:-}"
if [[ "$action" == validate-domain ]]; then
    [[ $# == 2 ]] && validate_domain "$2"
    exit $?
fi
[[ $# == 1 ]] || { echo '用法：im_public_https.sh {check|up|verify|status|logs|down}' >&2; exit 2; }
case "$action" in
    check|up|verify|status|logs|down) read_public_env ;;
    *) echo '用法：im_public_https.sh {check|up|verify|status|logs|down}' >&2; exit 2 ;;
esac
case "$action" in
    check) check_core ;;
    up)
        check_core
        command -v getent >/dev/null && getent ahostsv4 "$domain" >/dev/null || {
            echo '[失败] 域名没有可解析的 IPv4 A 记录；请先设置 DNS。' >&2; exit 1;
        }
        compose pull caddy
        validate_caddyfile
        compose up -d caddy
        verify_edge
        ;;
    verify) verify_edge ;;
    status) compose ps ;;
    logs) compose logs --tail=80 caddy ;;
    down) compose down ;; # 保留证书卷；不影响现有 12 容器
esac
