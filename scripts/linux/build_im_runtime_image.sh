#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_BUILD_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_BUILD_SCRIPT_DIR}/../.." && pwd)"
readonly IM_DOCKER_ENV_FILE="${IM_DOCKER_ENV_FILE:-${IM_REPOSITORY_ROOT}/config/local.docker.env}"
readonly IM_BUILD_DIR="${IM_BUILD_DIR:-${IM_REPOSITORY_ROOT}/build/brpc-linux}"

declare -Ar IM_RUNTIME_BINARIES=(
    [file]="${IM_BUILD_DIR}/services/file/im_file_service_server"
    [user]="${IM_BUILD_DIR}/services/user/im_user_service_server"
    [message]="${IM_BUILD_DIR}/services/message/im_message_storage_service_server"
    [friend]="${IM_BUILD_DIR}/services/friend/im_friend_service_server"
    [transmit]="${IM_BUILD_DIR}/services/transmit/im_message_transmit_service_server"
    [speech]="${IM_BUILD_DIR}/services/speech/im_speech_service_server"
    [gateway]="${IM_BUILD_DIR}/services/gateway/im_gateway_server"
)

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出共享业务镜像构建失败原因并终止脚本

info() {
    echo "[信息] $*"
} # info：输出共享业务镜像构建进度

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 || fail "缺少命令 ${command_name}。"
} # require_command：确认镜像构建依赖的宿主机命令存在

load_environment() {
    [[ -f "${IM_DOCKER_ENV_FILE}" ]] ||
        fail "缺少本地 Docker 配置：${IM_DOCKER_ENV_FILE}"
    set -a
    # shellcheck disable=SC1090
    source "${IM_DOCKER_ENV_FILE}"
    set +a
    [[ -n "${IM_BUSINESS_IMAGE:-}" ]] || fail "缺少 IM_BUSINESS_IMAGE。"
    [[ "${IM_RUNTIME_UID:-}" =~ ^[1-9][0-9]*$ ]] || fail "IM_RUNTIME_UID 必须是正整数。"
    [[ "${IM_RUNTIME_GID:-}" =~ ^[1-9][0-9]*$ ]] || fail "IM_RUNTIME_GID 必须是正整数。"
} # load_environment：载入被 Git 忽略的镜像标签与运行用户配置

check_binaries() {
    local service_name
    for service_name in "${!IM_RUNTIME_BINARIES[@]}"; do
        local binary="${IM_RUNTIME_BINARIES[${service_name}]}"
        [[ -x "${binary}" ]] || fail "缺少 ${service_name} 可执行文件：${binary}"
        local ldd_output
        ldd_output="$(ldd "${binary}" 2>&1)" || fail "无法解析 ${service_name} 动态库依赖。"
        [[ "${ldd_output}" != *"not found"* ]] ||
            fail "${service_name} 存在未找到的动态库依赖。"
    done
} # check_binaries：确认七个 Linux 业务二进制及其动态库闭包完整

copy_library() {
    local source_path="$1"
    local library_dir="$2"
    local resolved_path
    resolved_path="$(readlink -f "${source_path}")"
    [[ -f "${resolved_path}" ]] || fail "动态库目标不存在：${source_path}"

    local base_name
    base_name="$(basename "${resolved_path}")"
    local destination="${library_dir}/${base_name}"
    if [[ -f "${destination}" ]]; then
        [[ "$(sha256sum "${destination}" | awk '{print $1}')" == \
           "$(sha256sum "${resolved_path}" | awk '{print $1}')" ]] ||
            fail "动态库文件名冲突且内容不同：${base_name}"
    else
        cp --preserve=mode,timestamps "${resolved_path}" "${destination}"
    fi

    local alias_name
    alias_name="$(basename "${source_path}")"
    [[ "${alias_name}" == "${base_name}" ]] && return
    local alias_destination="${library_dir}/${alias_name}"
    if [[ -L "${alias_destination}" ]]; then
        [[ "$(readlink "${alias_destination}")" == "${base_name}" ]] ||
            fail "动态库别名冲突：${alias_name}"
    elif [[ -e "${alias_destination}" ]]; then
        fail "动态库别名与现有文件冲突：${alias_name}"
    else
        ln -s -- "${base_name}" "${alias_destination}"
    fi
} # copy_library：复制动态库真实文件并保留加载器所需的 SONAME 别名

stage_runtime_context() {
    local context_dir="$1"
    mkdir -p "${context_dir}/bin" "${context_dir}/lib"
    cp "${IM_REPOSITORY_ROOT}/deploy/Dockerfile.runtime" "${context_dir}/Dockerfile"
    cp "${IM_REPOSITORY_ROOT}/deploy/im-service-entrypoint.sh" "${context_dir}/"
    chmod 0755 "${context_dir}/im-service-entrypoint.sh"

    local service_name
    for service_name in "${!IM_RUNTIME_BINARIES[@]}"; do
        local binary="${IM_RUNTIME_BINARIES[${service_name}]}"
        cp --preserve=mode,timestamps "${binary}" "${context_dir}/bin/"
        while IFS= read -r library_path; do
            [[ -n "${library_path}" ]] && copy_library "${library_path}" "${context_dir}/lib"
        done < <(ldd "${binary}" | awk '
            /=>[[:space:]]+\// { print $3 }
            /^[[:space:]]*\// { print $1 }
        ')
    done
} # stage_runtime_context：在临时目录汇总七个二进制、入口脚本和动态库闭包

verify_image() {
    local expected_revision="$1"
    local actual_revision
    actual_revision="$(docker image inspect \
        --format '{{ index .Config.Labels "org.opencontainers.image.revision" }}' \
        "${IM_BUSINESS_IMAGE}")"
    [[ "${actual_revision}" == "${expected_revision}" ]] ||
        fail "镜像源码标签不匹配：预期 ${expected_revision}，实际 ${actual_revision:-空}。"

    docker run --rm --entrypoint /bin/bash "${IM_BUSINESS_IMAGE}" -c '
        set -Eeuo pipefail
        for binary in \
            /im/bin/im_file_service_server \
            /im/bin/im_user_service_server \
            /im/bin/im_message_storage_service_server \
            /im/bin/im_friend_service_server \
            /im/bin/im_message_transmit_service_server \
            /im/bin/im_speech_service_server \
            /im/bin/im_gateway_server; do
            test -x "${binary}"
            ldd_output="$(ldd "${binary}" 2>&1)"
            if [[ "${ldd_output}" == *"not found"* ]]; then
                echo "${binary} 存在未找到的动态库：${ldd_output}" >&2
                exit 1
            fi
        done
        test -x /im/bin/im-service-entrypoint.sh
    ' || fail "共享业务镜像自检失败。"
} # verify_image：核对镜像源码标签、七个入口和容器内动态库闭包

main() {
    [[ "$(uname -s)" == "Linux" ]] || fail "共享业务镜像只能从正式 Linux 构建产物生成。"
    for command_name in docker ldd readlink sha256sum awk cp chmod git mktemp ln; do
        require_command "${command_name}"
    done
    load_environment
    check_binaries

    local context_dir
    context_dir="$(mktemp -d /tmp/im-runtime-context.XXXXXX)"
    cleanup() {
        if [[ "${context_dir}" == /tmp/im-runtime-context.* && -d "${context_dir}" ]]; then
            rm -rf -- "${context_dir}"
        fi
    } # cleanup：只删除本次构建创建且前缀已核对的临时镜像上下文
    trap cleanup EXIT

    stage_runtime_context "${context_dir}"
    local source_revision
    source_revision="$(git -C "${IM_REPOSITORY_ROOT}" rev-parse HEAD)"
    info "正在构建共享业务镜像 ${IM_BUSINESS_IMAGE}。"
    docker build \
        --build-arg "IM_RUNTIME_UID=${IM_RUNTIME_UID}" \
        --build-arg "IM_RUNTIME_GID=${IM_RUNTIME_GID}" \
        --build-arg "IM_SOURCE_REVISION=${source_revision}" \
        --tag "${IM_BUSINESS_IMAGE}" \
        "${context_dir}"
    verify_image "${source_revision}"
    info "共享业务镜像已通过自检：${IM_BUSINESS_IMAGE} (${source_revision})"
    cleanup
    trap - EXIT
} # main：从正式 Linux 产物构建并验证七服务共享运行镜像

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    main "$@"
fi
