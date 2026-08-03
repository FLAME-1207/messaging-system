#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_BRPC_VERSION="1.16.0"
readonly IM_BRPC_COMMIT="37efd2e2b26aa6408fd308490acf14d86713c3fc"
readonly IM_EXPECTED_PROTOBUF_VERSION="3.12.4"
readonly IM_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_SCRIPT_DIR}/../.." && pwd)"
readonly IM_BRPC_ROOT="${IM_PROJECT_BRPC_ROOT:-${IM_REPOSITORY_ROOT}/../im-brpc-work/brpc-1.16.0/build-im/output}"
readonly IM_BRPC_SOURCE_DIR="${IM_BRPC_ROOT}/../.."
readonly IM_BUILD_DIR="${IM_REPOSITORY_ROOT}/build/brpc-linux"
readonly IM_BUILD_JOBS="${IM_BUILD_JOBS:-2}"

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出项目 brpc 验证失败原因并终止脚本

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 ||
        fail "缺少命令 ${command_name}，请先安装项目构建依赖。"
} # require_command：确认项目 brpc 验证所需命令已经安装

for required_command in git cmake ctest ninja protoc pkg-config awk; do
    require_command "${required_command}"
done

[[ "${IM_BUILD_JOBS}" =~ ^[12]$ ]] ||
    fail "IM_BUILD_JOBS 只能设置为 1 或 2，当前值为 ${IM_BUILD_JOBS}。"
[[ -f "${IM_BRPC_ROOT}/include/brpc/server.h" ]] ||
    fail "未找到 brpc 头文件，请先运行 scripts/linux/verify_brpc_echo.sh。"
[[ -f "${IM_BRPC_ROOT}/lib/libbrpc.a" ]] ||
    fail "未找到 libbrpc.a，请先运行 scripts/linux/verify_brpc_echo.sh。"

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
    -DIM_BRPC_ROOT="${IM_BRPC_ROOT}"

cmake --build "${IM_BUILD_DIR}" --parallel "${IM_BUILD_JOBS}"
ctest --test-dir "${IM_BUILD_DIR}" --output-on-failure

echo "[通过] 项目 CMake 已接入 brpc ${IM_BRPC_VERSION}，并完成 Echo、配置和用户注册 RPC 测试。"
