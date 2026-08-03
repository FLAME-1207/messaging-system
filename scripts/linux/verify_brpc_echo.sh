#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_BRPC_VERSION="1.16.0"
readonly IM_BRPC_COMMIT="37efd2e2b26aa6408fd308490acf14d86713c3fc"
readonly IM_EXPECTED_PROTOBUF_VERSION="3.12.4"
readonly IM_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_SCRIPT_DIR}/../.." && pwd)"
readonly IM_BRPC_WORK_ROOT="${1:-${IM_REPOSITORY_ROOT}/../im-brpc-work}"
readonly IM_BRPC_SOURCE_DIR="${IM_BRPC_WORK_ROOT}/brpc-${IM_BRPC_VERSION}"
readonly IM_BRPC_BUILD_DIR="${IM_BRPC_SOURCE_DIR}/build-im"
readonly IM_ECHO_SOURCE_DIR="${IM_BRPC_SOURCE_DIR}/example/echo_c++"
readonly IM_ECHO_BUILD_DIR="${IM_ECHO_SOURCE_DIR}/build-im"
readonly IM_LOG_DIR="${IM_BRPC_WORK_ROOT}/logs"
readonly IM_ECHO_PORT="${IM_BRPC_ECHO_PORT:-18080}"
readonly IM_BUILD_JOBS="${IM_BUILD_JOBS:-2}"

im_echo_server_pid=""

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出失败原因并终止验证流程

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 ||
        fail "缺少命令 ${command_name}，请先按文档安装 Linux 依赖。"
} # require_command：确认验证流程所需命令已经安装

stop_echo_server() {
    if [[ -n "${im_echo_server_pid}" ]] && kill -0 "${im_echo_server_pid}" 2>/dev/null; then
        kill -INT "${im_echo_server_pid}" 2>/dev/null || true
        wait "${im_echo_server_pid}" 2>/dev/null || true
    fi
    im_echo_server_pid=""
} # stop_echo_server：安全停止本脚本启动的 Echo 服务端进程

run_bounded_client() {
    local output_file="$1"
    shift

    set +e
    timeout --signal=INT 4s "${IM_ECHO_BUILD_DIR}/echo_client" "$@" >"${output_file}" 2>&1
    local client_status=$?
    set -e

    if [[ ${client_status} -ne 0 && ${client_status} -ne 124 && ${client_status} -ne 130 ]]; then
        cat "${output_file}" >&2
        fail "Echo 客户端异常退出，状态码为 ${client_status}。"
    fi
} # run_bounded_client：在限定时间内运行 Echo 客户端并保存输出

trap stop_echo_server EXIT
trap 'exit 130' INT TERM

for required_command in git cmake c++ make protoc pkg-config timeout awk grep; do
    require_command "${required_command}"
done

[[ "${IM_BUILD_JOBS}" =~ ^[12]$ ]] ||
    fail "IM_BUILD_JOBS 只能设置为 1 或 2，当前值为 ${IM_BUILD_JOBS}。"

protoc_version="$(protoc --version | awk '{print $2}')"
protobuf_library_version="$(pkg-config --modversion protobuf)"

[[ "${protoc_version}" == "${protobuf_library_version}" ]] ||
    fail "protoc=${protoc_version}，libprotobuf=${protobuf_library_version}，两者版本不一致。"
[[ "${protoc_version}" == "${IM_EXPECTED_PROTOBUF_VERSION}" ]] ||
    fail "当前 Protobuf=${protoc_version}，本阶段固定版本应为 ${IM_EXPECTED_PROTOBUF_VERSION}。"

mkdir -p "${IM_BRPC_WORK_ROOT}" "${IM_LOG_DIR}"

if [[ -e "${IM_BRPC_SOURCE_DIR}" ]]; then
    [[ -d "${IM_BRPC_SOURCE_DIR}/.git" ]] ||
        fail "${IM_BRPC_SOURCE_DIR} 已存在但不是 Git 仓库，请换一个工作目录。"

    checked_out_tag="$(git -C "${IM_BRPC_SOURCE_DIR}" describe --tags --exact-match HEAD 2>/dev/null || true)"
    [[ "${checked_out_tag}" == "${IM_BRPC_VERSION}" ]] ||
        fail "已有 brpc 源码不在 ${IM_BRPC_VERSION} 标签，请换一个工作目录。"
else
    git clone --branch "${IM_BRPC_VERSION}" --depth 1 \
        https://github.com/apache/brpc.git "${IM_BRPC_SOURCE_DIR}"
fi

checked_out_commit="$(git -C "${IM_BRPC_SOURCE_DIR}" rev-parse HEAD)"
[[ "${checked_out_commit}" == "${IM_BRPC_COMMIT}" ]] ||
    fail "brpc ${IM_BRPC_VERSION} 提交不匹配，期望 ${IM_BRPC_COMMIT}，实际 ${checked_out_commit}。"

cmake -S "${IM_BRPC_SOURCE_DIR}" -B "${IM_BRPC_BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_BRPC_TOOLS=OFF \
    -DBUILD_UNIT_TESTS=OFF \
    -DDOWNLOAD_GTEST=OFF
cmake --build "${IM_BRPC_BUILD_DIR}" --parallel "${IM_BUILD_JOBS}"

cmake -S "${IM_ECHO_SOURCE_DIR}" -B "${IM_ECHO_BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "${IM_ECHO_BUILD_DIR}" --parallel "${IM_BUILD_JOBS}"

"${IM_ECHO_BUILD_DIR}/echo_server" \
    --port="${IM_ECHO_PORT}" \
    >"${IM_LOG_DIR}/echo-server.log" 2>&1 &
im_echo_server_pid=$!

sleep 1
kill -0 "${im_echo_server_pid}" 2>/dev/null || {
    cat "${IM_LOG_DIR}/echo-server.log" >&2
    fail "Echo 服务端未能保持运行。"
}

run_bounded_client "${IM_LOG_DIR}/echo-client-success.log" \
    --server="127.0.0.1:${IM_ECHO_PORT}" \
    --interval_ms=200 \
    --timeout_ms=500 \
    --max_retry=0

grep -q "Received response" "${IM_LOG_DIR}/echo-client-success.log" || {
    cat "${IM_LOG_DIR}/echo-client-success.log" >&2
    fail "客户端输出中没有找到成功响应。"
}

stop_echo_server

run_bounded_client "${IM_LOG_DIR}/echo-client-failure.log" \
    --server="127.0.0.1:${IM_ECHO_PORT}" \
    --interval_ms=200 \
    --timeout_ms=200 \
    --max_retry=0

if grep -q "Received response" "${IM_LOG_DIR}/echo-client-failure.log"; then
    cat "${IM_LOG_DIR}/echo-client-failure.log" >&2
    fail "服务端停止后客户端仍然收到了成功响应。"
fi

grep -Eiq "fail|connect|refused|reset|timeout" "${IM_LOG_DIR}/echo-client-failure.log" || {
    cat "${IM_LOG_DIR}/echo-client-failure.log" >&2
    fail "服务端停止后没有观察到可识别的连接失败信息。"
}

echo "[通过] brpc ${IM_BRPC_VERSION} + Protobuf ${protoc_version} 官方 Echo 验证完成。"
echo "[通过] 成功路径和服务端关闭后的失败路径均符合预期。"
echo "[日志] ${IM_LOG_DIR}"
