#!/usr/bin/env bash
set -Eeuo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
script="$repo_root/scripts/linux/im_public_https.sh"
compose_file="$repo_root/deploy/compose.public.yaml"
passed=0

bash -n "$script"
bash -n "$0"

for domain in chat.my-domain.com a.b.cn chat.example-company.org; do
    bash "$script" validate-domain "$domain"
    ((passed+=1))
done

for domain in '' localhost 127.0.0.1 chat.example.com example.org \
    https://chat.my-domain.com CHAT.my-domain.com -chat.my-domain.com \
    chat-.my-domain.com chat..my-domain.com chat.my-domain.com. \
    'chat.my-domain.com:443' 'chat.my-domain.com;true'; do
    if bash "$script" validate-domain "$domain"; then
        echo "[失败] 错误域名被接受：$domain" >&2
        exit 1
    fi
    ((passed+=1))
done

if command -v docker >/dev/null && docker compose version >/dev/null 2>&1; then
    IM_PUBLIC_DOMAIN=chat.my-domain.com IM_CORE_PROJECT_NAME=im-full-stack \
        docker compose -f "$compose_file" config --quiet
    ((passed+=1))
    if docker image inspect caddy:2.11.4-alpine >/dev/null 2>&1; then
        docker run --rm --network none --env IM_PUBLIC_DOMAIN=chat.my-domain.com \
            --mount "type=bind,source=$repo_root/deploy/public,target=/etc/caddy,readonly" \
            caddy:2.11.4-alpine caddy validate --config /etc/caddy/Caddyfile >/dev/null
        ((passed+=1))
    else
        echo '[信息] 本机尚无 Caddy 镜像，跳过 Caddyfile 动态校验；up 会先拉取并校验。'
    fi
else
    echo '[信息] 本机无 Docker Compose，跳过 Compose 与 Caddyfile 动态校验。'
fi

echo "[信息] 公网入口测试通过：$passed 项。"
