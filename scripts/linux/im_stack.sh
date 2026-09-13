#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_STACK_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_STACK_REPOSITORY_ROOT="$(cd "${IM_STACK_SCRIPT_DIR}/../.." && pwd)"
readonly IM_STACK_ENV_FILE="${IM_STACK_ENV_FILE:-${IM_STACK_REPOSITORY_ROOT}/config/local.im-stack.env}"

if [[ -f "${IM_STACK_ENV_FILE}" ]]; then
    set -a
    # shellcheck disable=SC1090
    source "${IM_STACK_ENV_FILE}"
    set +a
fi

readonly IM_STACK_BUILD_DIR="${IM_BUILD_DIR:-${IM_STACK_REPOSITORY_ROOT}/build/brpc-linux}"
readonly IM_STACK_RUNTIME_DIR="${IM_STACK_RUNTIME_DIR:-${IM_STACK_REPOSITORY_ROOT}/build/im-stack-runtime}"
readonly IM_STACK_PID_DIR="${IM_STACK_RUNTIME_DIR}/pids"
readonly IM_STACK_LOG_DIR="${IM_STACK_RUNTIME_DIR}/logs"
readonly IM_STACK_FLAG_DIR="${IM_STACK_RUNTIME_DIR}/flags"

readonly IM_STACK_ETCD_HOST="${IM_ETCD_HOST:-http://127.0.0.1:2379}"
readonly IM_STACK_MYSQL_HOST="${IM_MYSQL_HOST:-127.0.0.1}"
readonly IM_STACK_MYSQL_PORT="${IM_MYSQL_PORT:-3306}"
readonly IM_STACK_MYSQL_USER="${IM_MYSQL_USER:-im_test}"
readonly IM_STACK_MYSQL_DB="${IM_MYSQL_DB:-im}"
readonly IM_STACK_MYSQL_CSET="${IM_MYSQL_CSET:-utf8mb4}"
readonly IM_STACK_MYSQL_POOL_COUNT="${IM_MYSQL_POOL_COUNT:-4}"
readonly IM_STACK_ES_HOST="${IM_ES_HOST:-http://127.0.0.1:9200}"
readonly IM_STACK_REDIS_HOST="${IM_REDIS_HOST:-127.0.0.1}"
readonly IM_STACK_REDIS_PORT="${IM_REDIS_PORT:-6379}"
readonly IM_STACK_REDIS_DB="${IM_REDIS_DB:-0}"
readonly IM_STACK_RABBITMQ_URI="${IM_RABBITMQ_URI:-amqp://guest:guest@127.0.0.1:5672/}"
readonly IM_STACK_FILE_STORAGE_PATH="${IM_FILE_STORAGE_PATH:-/im/data/}"
readonly IM_STACK_RPC_THREADS="${IM_RPC_THREADS:-4}"
readonly IM_STACK_START_INFRA="${IM_START_INFRA:-1}"
readonly IM_STACK_STOP_INFRA="${IM_STOP_INFRA:-0}"
readonly IM_STACK_INCLUDE_SPEECH="${IM_INCLUDE_SPEECH:-0}"
readonly IM_STACK_START_TIMEOUT="${IM_START_TIMEOUT:-20}"
readonly IM_STACK_STOP_TIMEOUT="${IM_STOP_TIMEOUT:-10}"
readonly IM_STACK_LOG_LINES="${IM_LOG_LINES:-80}"

readonly IM_STACK_BRPC_ROOT="${IM_PROJECT_BRPC_ROOT:-${IM_STACK_REPOSITORY_ROOT}/../im-brpc-work/brpc-1.16.0/build-im/output}"
readonly IM_STACK_ES_DEPENDENCY_ROOT="${IM_PROJECT_ES_ROOT:-/opt/im-deps/es}"
readonly IM_STACK_REDIS_DEPENDENCY_ROOT="${IM_PROJECT_REDIS_ROOT:-/opt/im-deps/redis}"
readonly IM_STACK_RABBITMQ_DEPENDENCY_ROOT="${IM_PROJECT_RABBITMQ_ROOT:-/usr/local}"

readonly -a IM_STACK_INFRA_UNITS=(
    mysql
    redis-server
    etcd
    elasticsearch
    rabbitmq-server
)

IM_STACK_SERVICES=(file user message friend transmit)
if [[ "${IM_STACK_INCLUDE_SPEECH}" == "1" ]]; then
    IM_STACK_SERVICES+=(speech)
fi
IM_STACK_SERVICES+=(gateway)

declare -Ar IM_STACK_SERVICE_BINARIES=(
    [file]="${IM_STACK_BUILD_DIR}/services/file/im_file_service_server"
    [user]="${IM_STACK_BUILD_DIR}/services/user/im_user_service_server"
    [message]="${IM_STACK_BUILD_DIR}/services/message/im_message_storage_service_server"
    [friend]="${IM_STACK_BUILD_DIR}/services/friend/im_friend_service_server"
    [transmit]="${IM_STACK_BUILD_DIR}/services/transmit/im_message_transmit_service_server"
    [speech]="${IM_STACK_BUILD_DIR}/services/speech/im_speech_service_server"
    [gateway]="${IM_STACK_BUILD_DIR}/services/gateway/im_gateway_server"
)

declare -Ar IM_STACK_SERVICE_PORTS=(
    [file]="10002"
    [user]="8000"
    [message]="10005"
    [friend]="10006"
    [transmit]="10004"
    [speech]="10001"
    [gateway]="9000 9001"
)

declare -Ar IM_STACK_SERVICE_LABELS=(
    [file]="文件服务"
    [user]="用户服务"
    [message]="消息存储服务"
    [friend]="好友服务"
    [transmit]="消息转发服务"
    [speech]="语音服务"
    [gateway]="网关服务"
)

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出联调栈操作失败原因并终止脚本

info() {
    echo "[信息] $*"
} # info：输出联调栈普通进度信息

warn() {
    echo "[警告] $*" >&2
} # warn：输出不阻断后续操作的联调栈警告

usage() {
    cat <<'EOF'
用法：
  scripts/linux/im_stack.sh start
  scripts/linux/im_stack.sh stop
  scripts/linux/im_stack.sh status
  scripts/linux/im_stack.sh logs [all|file|user|message|friend|transmit|speech|gateway]

常用环境变量：
  IM_MYSQL_PASSWORD       MySQL 密码；未设置时 start 会安全询问一次
  IM_RABBITMQ_URI         RabbitMQ URI，默认 amqp://guest:guest@127.0.0.1:5672/
  IM_BUILD_DIR            Linux 构建目录，默认 build/brpc-linux
  IM_FILE_STORAGE_PATH    文件数据目录，默认沿用 /im/data/
  IM_INCLUDE_SPEECH=1     同时启动当前文字消息阶段不需要的语音服务
  IM_START_INFRA=0        不自动启动 MySQL、Redis、Etcd、ES、RabbitMQ
  IM_STOP_INFRA=1         stop 时同时停止上述基础组件，默认不停止

可将本地配置写入被 Git 忽略的 config/local.im-stack.env。
EOF
} # usage：展示一键联调栈的子命令和本地配置方式

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 ||
        fail "缺少命令 ${command_name}。"
} # require_command：确认一键联调栈依赖的系统命令存在

ensure_runtime_directories() {
    umask 077
    mkdir -p \
        "${IM_STACK_PID_DIR}" \
        "${IM_STACK_LOG_DIR}" \
        "${IM_STACK_FLAG_DIR}"
} # ensure_runtime_directories：创建被构建目录忽略的 PID、日志、参数和数据目录

validate_single_line() {
    local field_name="$1"
    local field_value="$2"
    [[ "${field_value}" != *$'\n'* && "${field_value}" != *$'\r'* ]] ||
        fail "${field_name} 不能包含换行符。"
} # validate_single_line：防止本地配置值破坏逐行 gflags 参数文件

validate_positive_integer() {
    local field_name="$1"
    local field_value="$2"
    [[ "${field_value}" =~ ^[1-9][0-9]*$ ]] ||
        fail "${field_name} 必须是正整数，当前值为 ${field_value}。"
} # validate_positive_integer：校验端口、线程数和等待秒数能够安全用于算术与服务参数

validate_configuration() {
    validate_positive_integer IM_MYSQL_PORT "${IM_STACK_MYSQL_PORT}"
    validate_positive_integer IM_MYSQL_POOL_COUNT "${IM_STACK_MYSQL_POOL_COUNT}"
    validate_positive_integer IM_REDIS_PORT "${IM_STACK_REDIS_PORT}"
    validate_positive_integer IM_RPC_THREADS "${IM_STACK_RPC_THREADS}"
    validate_positive_integer IM_START_TIMEOUT "${IM_STACK_START_TIMEOUT}"
    validate_positive_integer IM_STOP_TIMEOUT "${IM_STACK_STOP_TIMEOUT}"
    validate_positive_integer IM_LOG_LINES "${IM_STACK_LOG_LINES}"
    [[ "${IM_STACK_REDIS_DB}" =~ ^[0-9]+$ ]] ||
        fail "IM_REDIS_DB 必须是非负整数，当前值为 ${IM_STACK_REDIS_DB}。"
    [[ "${IM_STACK_START_INFRA}" == "0" || "${IM_STACK_START_INFRA}" == "1" ]] ||
        fail "IM_START_INFRA 只能是 0 或 1。"
    [[ "${IM_STACK_STOP_INFRA}" == "0" || "${IM_STACK_STOP_INFRA}" == "1" ]] ||
        fail "IM_STOP_INFRA 只能是 0 或 1。"
    [[ "${IM_STACK_INCLUDE_SPEECH}" == "0" || "${IM_STACK_INCLUDE_SPEECH}" == "1" ]] ||
        fail "IM_INCLUDE_SPEECH 只能是 0 或 1。"
} # validate_configuration：集中校验本地联调配置的数值范围和布尔开关

append_flag() {
    local flag_file="$1"
    local flag_name="$2"
    local flag_value="$3"
    validate_single_line "${flag_name}" "${flag_value}"
    printf -- '--%s=%s\n' "${flag_name}" "${flag_value}" >>"${flag_file}"
} # append_flag：向权限受限的临时文件追加一项 gflags 参数

write_runtime_library_path() {
    local -a candidates=(
        "${IM_STACK_BRPC_ROOT}/lib"
        "${IM_STACK_BRPC_ROOT}/lib64"
        "${IM_STACK_ES_DEPENDENCY_ROOT}/lib"
        "${IM_STACK_ES_DEPENDENCY_ROOT}/lib64"
        "${IM_STACK_REDIS_DEPENDENCY_ROOT}/lib"
        "${IM_STACK_REDIS_DEPENDENCY_ROOT}/lib64"
        "${IM_STACK_RABBITMQ_DEPENDENCY_ROOT}/lib"
        "${IM_STACK_RABBITMQ_DEPENDENCY_ROOT}/lib64"
    )
    local candidate
    local combined="${LD_LIBRARY_PATH:-}"
    for candidate in "${candidates[@]}"; do
        if [[ -d "${candidate}" ]]; then
            combined="${candidate}${combined:+:${combined}}"
        fi
    done
    export LD_LIBRARY_PATH="${combined}"
} # write_runtime_library_path：补齐 brpc、ES、Redis 与 RabbitMQ 的运行时共享库搜索路径

write_common_service_flags() {
    local flag_file="$1"
    local instance_name="$2"
    local access_host="$3"
    local listen_port="$4"
    : >"${flag_file}"
    append_flag "${flag_file}" run_mode false
    append_flag "${flag_file}" log_level 0
    append_flag "${flag_file}" registry_host "${IM_STACK_ETCD_HOST}"
    append_flag "${flag_file}" base_service /service
    append_flag "${flag_file}" instance_name "${instance_name}"
    append_flag "${flag_file}" access_host "${access_host}"
    append_flag "${flag_file}" listen_port "${listen_port}"
    append_flag "${flag_file}" rpc_timeout -1
    append_flag "${flag_file}" rpc_threads "${IM_STACK_RPC_THREADS}"
} # write_common_service_flags：生成统一服务骨架使用的注册、监听和线程参数

append_mysql_flags() {
    local flag_file="$1"
    append_flag "${flag_file}" mysql_host "${IM_STACK_MYSQL_HOST}"
    append_flag "${flag_file}" mysql_port "${IM_STACK_MYSQL_PORT}"
    append_flag "${flag_file}" mysql_user "${IM_STACK_MYSQL_USER}"
    append_flag "${flag_file}" mysql_pswd "${IM_MYSQL_PASSWORD}"
    append_flag "${flag_file}" mysql_db "${IM_STACK_MYSQL_DB}"
    append_flag "${flag_file}" mysql_cset "${IM_STACK_MYSQL_CSET}"
    append_flag "${flag_file}" mysql_pool_count "${IM_STACK_MYSQL_POOL_COUNT}"
} # append_mysql_flags：写入三个数据服务共享的 MySQL 连接参数

append_rabbitmq_flags() {
    local flag_file="$1"
    append_flag "${flag_file}" mq_uri "${IM_STACK_RABBITMQ_URI}"
    append_flag "${flag_file}" mq_exchange msg_exchange
    append_flag "${flag_file}" mq_queue msg_queue
    append_flag "${flag_file}" mq_routing_key msg_queue
} # append_rabbitmq_flags：写入消息转发和存储服务共享的 RabbitMQ 参数

write_service_flag_file() {
    local service_name="$1"
    local flag_file="${IM_STACK_FLAG_DIR}/${service_name}.flags"

    case "${service_name}" in
    file)
        write_common_service_flags \
            "${flag_file}" /file_service/instance 127.0.0.1:10002 10002
        append_flag "${flag_file}" storage_path "${IM_STACK_FILE_STORAGE_PATH}"
        ;;
    user)
        : >"${flag_file}"
        append_flag "${flag_file}" run_mode false
        append_flag "${flag_file}" log_level 0
        append_flag "${flag_file}" registry_host "${IM_STACK_ETCD_HOST}"
        append_flag "${flag_file}" base_service /service
        append_flag "${flag_file}" instance_name /user_service/instance
        append_flag "${flag_file}" access_host 127.0.0.1:8000
        append_flag "${flag_file}" im_rpc_listen_address 127.0.0.1
        append_flag "${flag_file}" im_rpc_listen_port 8000
        append_flag "${flag_file}" im_rpc_idle_timeout_s -1
        append_flag "${flag_file}" im_rpc_thread_count "${IM_STACK_RPC_THREADS}"
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_STACK_ES_HOST}"
        append_flag "${flag_file}" redis_host "${IM_STACK_REDIS_HOST}"
        append_flag "${flag_file}" redis_port "${IM_STACK_REDIS_PORT}"
        append_flag "${flag_file}" redis_db "${IM_STACK_REDIS_DB}"
        append_flag "${flag_file}" redis_keep_alive true
        append_flag "${flag_file}" file_service /service/file_service
        ;;
    message)
        write_common_service_flags \
            "${flag_file}" /message_service/instance 127.0.0.1:10005 10005
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" file_service /service/file_service
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_STACK_ES_HOST}"
        append_rabbitmq_flags "${flag_file}"
        ;;
    friend)
        write_common_service_flags \
            "${flag_file}" /friend_service/instance 127.0.0.1:10006 10006
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" message_service /service/message_service
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_STACK_ES_HOST}"
        ;;
    transmit)
        write_common_service_flags \
            "${flag_file}" /transmite_service/instance 127.0.0.1:10004 10004
        append_flag "${flag_file}" user_service /service/user_service
        append_mysql_flags "${flag_file}"
        append_rabbitmq_flags "${flag_file}"
        ;;
    speech)
        write_common_service_flags \
            "${flag_file}" /speech_service/instance 127.0.0.1:10001 10001
        ;;
    gateway)
        : >"${flag_file}"
        append_flag "${flag_file}" run_mode false
        append_flag "${flag_file}" log_level 0
        append_flag "${flag_file}" registry_host "${IM_STACK_ETCD_HOST}"
        append_flag "${flag_file}" base_service /service
        append_flag "${flag_file}" http_listen_host 127.0.0.1
        append_flag "${flag_file}" http_listen_port 9000
        append_flag "${flag_file}" websocket_listen_port 9001
        append_flag "${flag_file}" gateway_rpc_timeout_ms 3000
        append_flag "${flag_file}" websocket_auth_timeout_ms 5000
        append_flag "${flag_file}" websocket_ping_interval_ms 60000
        append_flag "${flag_file}" redis_host "${IM_STACK_REDIS_HOST}"
        append_flag "${flag_file}" redis_port "${IM_STACK_REDIS_PORT}"
        append_flag "${flag_file}" redis_db "${IM_STACK_REDIS_DB}"
        append_flag "${flag_file}" redis_keep_alive true
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" friend_service /service/friend_service
        append_flag "${flag_file}" message_service /service/message_service
        append_flag "${flag_file}" transmite_service /service/transmite_service
        append_flag "${flag_file}" file_service /service/file_service
        append_flag "${flag_file}" speech_service /service/speech_service
        ;;
    *)
        fail "未知服务：${service_name}"
        ;;
    esac

    chmod 600 "${flag_file}"
} # write_service_flag_file：按服务生成不进入 Git 且不暴露在进程参数中的完整配置

pid_file_for() {
    echo "${IM_STACK_PID_DIR}/$1.pid"
} # pid_file_for：返回指定服务的 PID 文件路径

log_file_for() {
    echo "${IM_STACK_LOG_DIR}/$1.log"
} # log_file_for：返回指定服务的合并标准输出日志路径

is_known_service_name() {
    case "$1" in
    file | user | message | friend | transmit | speech | gateway)
        return 0
        ;;
    *)
        return 1
        ;;
    esac
} # is_known_service_name：使用固定白名单判断日志查询参数是否为已知服务名

read_managed_pid() {
    local service_name="$1"
    local pid_file
    pid_file="$(pid_file_for "${service_name}")"
    [[ -f "${pid_file}" ]] || return 1
    local pid
    pid="$(<"${pid_file}")"
    [[ "${pid}" =~ ^[0-9]+$ ]] || return 1
    echo "${pid}"
} # read_managed_pid：读取并校验脚本为指定服务保存的进程号

is_managed_service_running() {
    local service_name="$1"
    local pid
    pid="$(read_managed_pid "${service_name}")" || return 1
    kill -0 "${pid}" 2>/dev/null || return 1

    local expected_binary
    local actual_binary
    expected_binary="$(readlink -f "${IM_STACK_SERVICE_BINARIES[${service_name}]}" 2>/dev/null || true)"
    actual_binary="$(readlink -f "/proc/${pid}/exe" 2>/dev/null || true)"
    [[ -n "${expected_binary}" && "${actual_binary}" == "${expected_binary}" ]]
} # is_managed_service_running：同时核对 PID 存活和可执行文件路径，避免误操作复用后的进程号

port_is_listening() {
    local port="$1"
    ss -ltnH | awk -v suffix=":${port}" '
        $4 ~ suffix "$" { found = 1 }
        END { exit(found ? 0 : 1) }
    '
} # port_is_listening：确认指定 TCP 端口已进入监听状态

all_service_ports_listening() {
    local service_name="$1"
    local port
    for port in ${IM_STACK_SERVICE_PORTS[${service_name}]}; do
        port_is_listening "${port}" || return 1
    done
} # all_service_ports_listening：确认一个服务声明的全部端口已经就绪

check_service_binaries() {
    local service_name
    local missing=0
    for service_name in "${IM_STACK_SERVICES[@]}"; do
        if [[ ! -x "${IM_STACK_SERVICE_BINARIES[${service_name}]}" ]]; then
            warn "缺少 ${IM_STACK_SERVICE_LABELS[${service_name}]} 可执行文件：${IM_STACK_SERVICE_BINARIES[${service_name}]}"
            missing=1
        fi
    done
    [[ "${missing}" == "0" ]] ||
        fail "请先完成 Linux 构建，或通过 IM_BUILD_DIR 指向已有 build/brpc-linux。"
} # check_service_binaries：启动前一次性检查当前阶段需要的全部服务可执行文件

ensure_infrastructure() {
    local -a inactive_units=()
    local unit
    for unit in "${IM_STACK_INFRA_UNITS[@]}"; do
        systemctl is-active --quiet "${unit}" || inactive_units+=("${unit}")
    done

    if ((${#inactive_units[@]} == 0)); then
        info "MySQL、Redis、Etcd、Elasticsearch 与 RabbitMQ 均已运行。"
        return
    fi
    [[ "${IM_STACK_START_INFRA}" == "1" ]] ||
        fail "基础组件未运行：${inactive_units[*]}"

    info "正在启动基础组件：${inactive_units[*]}"
    sudo systemctl start "${inactive_units[@]}"
    for unit in "${inactive_units[@]}"; do
        local attempt
        for ((attempt = 0; attempt < 60; ++attempt)); do
            systemctl is-active --quiet "${unit}" && break
            sleep 1
        done
        systemctl is-active --quiet "${unit}" ||
            fail "基础组件 ${unit} 启动超时，请执行 systemctl status ${unit}。"
    done
} # ensure_infrastructure：检查并按需一次性启动五个 systemd 基础组件

load_mysql_password() {
    if [[ -v IM_MYSQL_PASSWORD ]]; then
        validate_single_line IM_MYSQL_PASSWORD "${IM_MYSQL_PASSWORD}"
        return
    fi
    [[ -t 0 ]] ||
        fail "非交互启动必须通过环境变量或 ${IM_STACK_ENV_FILE} 设置 IM_MYSQL_PASSWORD。"
    read -r -s -p "MySQL password (${IM_STACK_MYSQL_USER}@${IM_STACK_MYSQL_HOST}): " IM_MYSQL_PASSWORD
    echo
    export IM_MYSQL_PASSWORD
    validate_single_line IM_MYSQL_PASSWORD "${IM_MYSQL_PASSWORD}"
} # load_mysql_password：从本地环境读取 MySQL 密码，缺失时仅交互询问一次

start_one_service() {
    local service_name="$1"
    local pid_file
    local log_file
    pid_file="$(pid_file_for "${service_name}")"
    log_file="$(log_file_for "${service_name}")"

    if is_managed_service_running "${service_name}"; then
        info "${IM_STACK_SERVICE_LABELS[${service_name}]} 已由脚本管理，跳过重复启动。"
        return
    fi
    rm -f -- "${pid_file}"

    local port
    for port in ${IM_STACK_SERVICE_PORTS[${service_name}]}; do
        port_is_listening "${port}" &&
            fail "端口 ${port} 已被脚本外进程占用；不会覆盖启动 ${IM_STACK_SERVICE_LABELS[${service_name}]}。"
    done

    write_service_flag_file "${service_name}"
    : >"${log_file}"
    (
        cd "${IM_STACK_REPOSITORY_ROOT}"
        nohup "${IM_STACK_SERVICE_BINARIES[${service_name}]}" \
            "--flagfile=${IM_STACK_FLAG_DIR}/${service_name}.flags" \
            >>"${log_file}" 2>&1 &
        echo "$!" >"${pid_file}"
    )

    local pid
    pid="$(read_managed_pid "${service_name}")" ||
        fail "${IM_STACK_SERVICE_LABELS[${service_name}]} 未能写入有效 PID。"
    local attempt
    for ((attempt = 0; attempt < IM_STACK_START_TIMEOUT; ++attempt)); do
        if ! kill -0 "${pid}" 2>/dev/null; then
            warn "${IM_STACK_SERVICE_LABELS[${service_name}]} 启动后提前退出，最近日志如下："
            tail -n 30 "${log_file}" >&2 || true
            fail "${IM_STACK_SERVICE_LABELS[${service_name}]} 启动失败；已启动的其他服务保持运行，便于排查。"
        fi
        if is_managed_service_running "${service_name}" &&
            all_service_ports_listening "${service_name}"; then
            info "${IM_STACK_SERVICE_LABELS[${service_name}]} 已就绪：端口 ${IM_STACK_SERVICE_PORTS[${service_name}]}。"
            return
        fi
        sleep 1
    done

    if is_managed_service_running "${service_name}"; then
        warn "${IM_STACK_SERVICE_LABELS[${service_name}]} 进程仍在，但端口未在 ${IM_STACK_START_TIMEOUT} 秒内就绪。"
    else
        warn "${IM_STACK_SERVICE_LABELS[${service_name}]} PID 仍存活，但可执行文件身份未在 ${IM_STACK_START_TIMEOUT} 秒内稳定。"
    fi
    tail -n 30 "${log_file}" >&2 || true
    fail "请通过 scripts/linux/logs_im_stack.sh ${service_name} 查看完整日志。"
} # start_one_service：后台启动单个服务并等待其全部监听端口就绪

start_stack() {
    require_command systemctl
    require_command sudo
    require_command ss
    require_command awk
    require_command readlink
    require_command nohup
    require_command tail
    ensure_runtime_directories
    check_service_binaries
    ensure_infrastructure

    local needs_start=0
    local service_name
    for service_name in "${IM_STACK_SERVICES[@]}"; do
        is_managed_service_running "${service_name}" || needs_start=1
    done
    if [[ "${needs_start}" == "0" ]]; then
        info "全部业务服务已经由脚本管理，无需重复输入密码或启动。"
        return
    fi

    load_mysql_password
    validate_single_line IM_STACK_RABBITMQ_URI "${IM_STACK_RABBITMQ_URI}"
    write_runtime_library_path

    for service_name in "${IM_STACK_SERVICES[@]}"; do
        start_one_service "${service_name}"
    done

    info "联调栈已全部就绪。HTTP=http://127.0.0.1:9000，WebSocket=ws://127.0.0.1:9001/ws"
    info "集中日志：scripts/linux/logs_im_stack.sh"
} # start_stack：按依赖顺序启动基础组件和当前 Qt 阶段的全部业务服务

stop_one_service() {
    local service_name="$1"
    local pid_file
    pid_file="$(pid_file_for "${service_name}")"

    if ! is_managed_service_running "${service_name}"; then
        rm -f -- "${pid_file}"
        info "${IM_STACK_SERVICE_LABELS[${service_name}]} 未由脚本运行。"
        return
    fi

    local pid
    pid="$(read_managed_pid "${service_name}")"
    kill -TERM "${pid}"
    local attempt
    for ((attempt = 0; attempt < IM_STACK_STOP_TIMEOUT; ++attempt)); do
        kill -0 "${pid}" 2>/dev/null || break
        sleep 1
    done
    if kill -0 "${pid}" 2>/dev/null; then
        warn "${IM_STACK_SERVICE_LABELS[${service_name}]} 未在 ${IM_STACK_STOP_TIMEOUT} 秒内退出，发送 KILL。"
        kill -KILL "${pid}"
    fi
    rm -f -- "${pid_file}" "${IM_STACK_FLAG_DIR}/${service_name}.flags"
    info "${IM_STACK_SERVICE_LABELS[${service_name}]} 已停止。"
} # stop_one_service：只停止 PID 与可执行文件均匹配的受管服务并清理敏感参数文件

stop_stack() {
    require_command readlink
    ensure_runtime_directories
    local index
    for ((index = ${#IM_STACK_SERVICES[@]} - 1; index >= 0; --index)); do
        stop_one_service "${IM_STACK_SERVICES[${index}]}"
    done

    if [[ "${IM_STACK_STOP_INFRA}" == "1" ]]; then
        require_command sudo
        require_command systemctl
        info "正在按配置停止基础组件。"
        sudo systemctl stop "${IM_STACK_INFRA_UNITS[@]}"
    else
        info "基础组件保持运行；如需同时停止，可使用 IM_STOP_INFRA=1。"
    fi
} # stop_stack：按启动逆序关闭受管业务服务，默认保留系统基础组件

status_stack() {
    require_command systemctl
    require_command ss
    require_command awk
    require_command readlink
    ensure_runtime_directories
    local failed=0
    local unit
    printf '%-20s %s\n' "基础组件" "状态"
    for unit in "${IM_STACK_INFRA_UNITS[@]}"; do
        if systemctl is-active --quiet "${unit}"; then
            printf '%-20s %s\n' "${unit}" "active"
        else
            printf '%-20s %s\n' "${unit}" "inactive"
            failed=1
        fi
    done

    echo
    printf '%-12s %-10s %-13s %s\n' "业务服务" "PID" "状态" "端口"
    local service_name
    for service_name in "${IM_STACK_SERVICES[@]}"; do
        local pid="-"
        local state="stopped"
        if is_managed_service_running "${service_name}"; then
            pid="$(read_managed_pid "${service_name}")"
            if all_service_ports_listening "${service_name}"; then
                state="ready"
            else
                state="degraded"
                failed=1
            fi
        else
            if all_service_ports_listening "${service_name}"; then
                state="external"
            fi
            failed=1
        fi
        printf '%-12s %-10s %-13s %s\n' \
            "${service_name}" "${pid}" "${state}" "${IM_STACK_SERVICE_PORTS[${service_name}]}"
    done
    return "${failed}"
} # status_stack：汇总基础组件、受管 PID 与服务监听端口状态

logs_stack() {
    require_command tail
    ensure_runtime_directories
    local service_name="${1:-all}"
    local -a log_files=()

    if [[ "${service_name}" == "all" ]]; then
        local candidate
        for candidate in "${IM_STACK_SERVICES[@]}"; do
            [[ -f "$(log_file_for "${candidate}")" ]] &&
                log_files+=("$(log_file_for "${candidate}")")
        done
    elif is_known_service_name "${service_name}"; then
        [[ -f "$(log_file_for "${service_name}")" ]] ||
            fail "尚无 ${service_name} 日志，请先启动服务。"
        log_files+=("$(log_file_for "${service_name}")")
    else
        fail "未知服务 ${service_name}。"
    fi

    ((${#log_files[@]} > 0)) || fail "尚无业务服务日志，请先启动联调栈。"
    info "按 Ctrl+C 退出日志跟随，不会停止业务服务。"
    tail -n "${IM_STACK_LOG_LINES}" -F "${log_files[@]}"
} # logs_stack：在一个终端中汇总并持续跟随全部或指定服务日志

main() {
    local command_name="${1:-help}"
    shift || true
    validate_configuration
    case "${command_name}" in
    start)
        (($# == 0)) || fail "start 不接受额外参数。"
        start_stack
        ;;
    stop)
        (($# == 0)) || fail "stop 不接受额外参数。"
        stop_stack
        ;;
    status)
        (($# == 0)) || fail "status 不接受额外参数。"
        status_stack
        ;;
    logs)
        (($# <= 1)) || fail "logs 最多接受一个服务名。"
        logs_stack "${1:-all}"
        ;;
    help | --help | -h)
        usage
        ;;
    *)
        usage >&2
        fail "未知子命令：${command_name}"
        ;;
    esac
} # main：分派一键联调栈的启动、停止、状态和日志子命令

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    main "$@"
fi
