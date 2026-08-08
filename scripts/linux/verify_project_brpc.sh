#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_BRPC_VERSION="1.16.0"
readonly IM_BRPC_COMMIT="37efd2e2b26aa6408fd308490acf14d86713c3fc"
readonly IM_EXPECTED_PROTOBUF_VERSION="3.12.4"
readonly IM_EXPECTED_ES_VERSION="7.17.21"
readonly IM_ETCD_ENDPOINT="${IM_ETCD_ENDPOINT:-http://127.0.0.1:2379}"
readonly IM_ETCD_PORT="${IM_ETCD_PORT:-2379}"
readonly IM_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_SCRIPT_DIR}/../.." && pwd)"
readonly IM_BRPC_ROOT="${IM_PROJECT_BRPC_ROOT:-${IM_REPOSITORY_ROOT}/../im-brpc-work/brpc-1.16.0/build-im/output}"
readonly IM_BRPC_SOURCE_DIR="${IM_BRPC_ROOT}/../.."
readonly IM_ES_DEPENDENCY_ROOT="${IM_PROJECT_ES_ROOT:-/opt/im-deps/es}"
readonly IM_BUILD_DIR="${IM_REPOSITORY_ROOT}/build/brpc-linux"
readonly IM_BUILD_JOBS="${IM_BUILD_JOBS:-1}"

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出项目 brpc 验证失败原因并终止脚本

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 ||
        fail "缺少命令 ${command_name}，请先安装项目构建依赖。"
} # require_command：确认项目 brpc 验证所需命令已经安装

for required_command in git cmake ctest ninja protoc pkg-config awk curl grep; do
    require_command "${required_command}"
done

require_command etcd || fail "缺少命令 etcd，请先 sudo apt-get install -y etcd-server"
etcd_header_found=""
for candidate in /usr/include/etcd/Client.hpp /usr/local/include/etcd/Client.hpp; do
    [[ -f "${candidate}" ]] && etcd_header_found="${candidate}"
done
[[ -n "${etcd_header_found}" ]] ||
    fail "未找到 etcd-cpp-apiv3 头文件，请先源码编译安装 etcd-cpp-apiv3（依赖 boost/ssl/grpc/protobuf/cpprest，见 docs/etcd-discovery.md）。"

[[ "${IM_BUILD_JOBS}" =~ ^[12]$ ]] ||
    fail "IM_BUILD_JOBS 只能设置为 1 或 2，当前值为 ${IM_BUILD_JOBS}。"
[[ -n "${IM_ES_HOST:-}" ]] ||
    fail "未设置 IM_ES_HOST；请先启动 Elasticsearch 7.17.21 并导出例如 http://127.0.0.1:9200/。"

es_info="$(curl --connect-timeout 3 --max-time 10 -fsS "${IM_ES_HOST%/}/")" ||
    fail "无法访问 Elasticsearch：${IM_ES_HOST%/}/"
grep -Eq '"number"[[:space:]]*:[[:space:]]*"7\.17\.21"' <<<"${es_info}" ||
    fail "Elasticsearch 版本不是课程固定的 ${IM_EXPECTED_ES_VERSION}。"
curl --connect-timeout 3 --max-time 10 -fsS -X POST "${IM_ES_HOST%/}/_analyze" \
    -H 'Content-Type: application/json' \
    -d '{"analyzer":"ik_max_word","text":"即时通讯系统"}' >/dev/null ||
    fail "Elasticsearch 未正确安装 ik_max_word 分词器，请核对 ES/IK 均为 7.17.21。"

[[ -f "${IM_BRPC_ROOT}/include/brpc/server.h" ]] ||
    fail "未找到 brpc 头文件，请先运行 scripts/linux/verify_brpc_echo.sh。"
[[ -f "${IM_BRPC_ROOT}/lib/libbrpc.a" ]] ||
    fail "未找到 libbrpc.a，请先运行 scripts/linux/verify_brpc_echo.sh。"

etcd_port_open() {
    (exec 3<>"/dev/tcp/127.0.0.1/${IM_ETCD_PORT}") 2>/dev/null
} # etcd_port_open：探测本地 Etcd 端口是否可连接

started_etcd=""
if ! etcd_port_open; then
    echo "[信息] 未检测到 ${IM_ETCD_PORT} 端口的 Etcd 服务，启动临时实例…"
    rm -rf -- /tmp/im-etcd-verify
    mkdir -p /tmp/im-etcd-verify
    etcd --data-dir /tmp/im-etcd-verify \
        --listen-client-urls "${IM_ETCD_ENDPOINT}" \
        --advertise-client-urls "${IM_ETCD_ENDPOINT}" \
        >/tmp/im-etcd-verify/etcd.log 2>&1 &
    started_etcd=$!
    for _ in $(seq 1 50); do
        etcd_port_open && break
        sleep 0.2
    done
    etcd_port_open || fail "临时 Etcd 启动失败，请检查 /tmp/im-etcd-verify/etcd.log"
fi

cleanup_etcd() {
    if [ -n "${started_etcd}" ]; then
        kill "${started_etcd}" 2>/dev/null || true
        wait "${started_etcd}" 2>/dev/null || true
    fi
} # cleanup_etcd：结束时停止本次脚本启动的临时 Etcd
trap cleanup_etcd EXIT

checked_out_commit="$(git -C "${IM_BRPC_SOURCE_DIR}" rev-parse HEAD 2>/dev/null || true)"
[[ "${checked_out_commit}" == "${IM_BRPC_COMMIT}" ]] ||
    fail "brpc ${IM_BRPC_VERSION} 提交不匹配，实际为 ${checked_out_commit:-未知}。"

protoc_version="$(protoc --version | awk '{print $2}')"
protobuf_library_version="$(pkg-config --modversion protobuf)"
[[ "${protoc_version}" == "${protobuf_library_version}" ]] ||
    fail "protoc=${protoc_version}，libprotobuf=${protobuf_library_version}，两者版本不一致。"
[[ "${protoc_version}" == "${IM_EXPECTED_PROTOBUF_VERSION}" ]] ||
    fail "当前 Protobuf=${protoc_version}，项目固定版本应为 ${IM_EXPECTED_PROTOBUF_VERSION}。"

[[ "${IM_BUILD_DIR}" == "${IM_REPOSITORY_ROOT}/build/"* ]] ||
    fail "构建目录不在项目 build/ 下，拒绝清理。"

rm -rf -- "${IM_BUILD_DIR}"

cmake -S "${IM_REPOSITORY_ROOT}" -B "${IM_BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DIM_ENABLE_TESTS=ON \
    -DIM_ENABLE_PROTOBUF=ON \
    -DIM_ENABLE_BRPC=ON \
    -DIM_ENABLE_ETCD=ON \
    -DIM_ENABLE_ES=ON \
    -DIM_ES_ROOT="${IM_ES_DEPENDENCY_ROOT}" \
    -DIM_BRPC_ROOT="${IM_BRPC_ROOT}"

cmake --build "${IM_BUILD_DIR}" --parallel "${IM_BUILD_JOBS}"
ctest --test-dir "${IM_BUILD_DIR}" --output-on-failure

if [ -z "${IM_MYSQL_HOST:-}" ] ||
   [ -z "${IM_MYSQL_USER:-}" ] ||
   [ -z "${IM_MYSQL_PSWD:-}" ]; then
    echo "[提示] 未设置 IM_MYSQL_HOST/IM_MYSQL_USER/IM_MYSQL_PSWD，ODB MySQL 集成测试将跳过；设置后重跑可完成用户实体增删查改实测。"
fi

echo "[通过] 项目 CMake 已接入 brpc ${IM_BRPC_VERSION}、Etcd、ODB/MySQL 与 Elasticsearch 用户索引；Elasticsearch/IK 集成已强制实测，其他跳过项以 CTest 输出为准。"
