#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_RUNTIME_DIR="/im/runtime"
readonly IM_SERVICE_NAME="${1:-}"

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出容器入口失败原因并终止当前业务服务

require_value() {
    local variable_name="$1"
    [[ -n "${!variable_name:-}" ]] || fail "缺少环境变量 ${variable_name}。"
} # require_value：确认容器运行所需的非敏感配置已经提供

validate_single_line() {
    local field_name="$1"
    local field_value="$2"
    [[ "${field_value}" != *$'\n'* && "${field_value}" != *$'\r'* ]] ||
        fail "${field_name} 不能包含换行符。"
} # validate_single_line：防止环境变量或密钥破坏逐行 gflags 文件

read_secret() {
    local field_name="$1"
    local file_path="$2"
    [[ -f "${file_path}" ]] || fail "缺少 ${field_name} 密钥文件。"
    local secret_value
    secret_value="$(<"${file_path}")"
    [[ -n "${secret_value}" ]] || fail "${field_name} 密钥文件不能为空。"
    validate_single_line "${field_name}" "${secret_value}"
    printf '%s' "${secret_value}"
} # read_secret：从只读挂载读取单行敏感值且不写入日志

append_flag() {
    local flag_file="$1"
    local flag_name="$2"
    local flag_value="$3"
    validate_single_line "${flag_name}" "${flag_value}"
    printf -- '--%s=%s\n' "${flag_name}" "${flag_value}" >>"${flag_file}"
} # append_flag：向权限受限的容器内临时文件写入一项 gflags 配置

write_common_flags() {
    local flag_file="$1"
    local instance_name="$2"
    local access_host="$3"
    local listen_port="$4"
    : >"${flag_file}"
    append_flag "${flag_file}" run_mode false
    append_flag "${flag_file}" log_level 0
    append_flag "${flag_file}" registry_host "${IM_REGISTRY_HOST}"
    append_flag "${flag_file}" base_service /service
    append_flag "${flag_file}" instance_name "${instance_name}"
    append_flag "${flag_file}" access_host "${access_host}"
    append_flag "${flag_file}" listen_port "${listen_port}"
    append_flag "${flag_file}" rpc_timeout -1
    append_flag "${flag_file}" rpc_threads "${IM_RPC_THREADS}"
} # write_common_flags：写入统一服务骨架共享的注册、监听与线程参数

append_mysql_flags() {
    local flag_file="$1"
    local mysql_password
    mysql_password="$(read_secret IM_MYSQL_PASSWORD "${IM_MYSQL_PASSWORD_FILE}")"
    append_flag "${flag_file}" mysql_host "${IM_MYSQL_HOST}"
    append_flag "${flag_file}" mysql_port "${IM_MYSQL_PORT}"
    append_flag "${flag_file}" mysql_user "${IM_MYSQL_USER}"
    append_flag "${flag_file}" mysql_pswd "${mysql_password}"
    append_flag "${flag_file}" mysql_db "${IM_MYSQL_DB}"
    append_flag "${flag_file}" mysql_cset "${IM_MYSQL_CSET}"
    append_flag "${flag_file}" mysql_pool_count "${IM_MYSQL_POOL_COUNT}"
} # append_mysql_flags：从密钥挂载读取密码并写入数据服务的 MySQL 参数

append_rabbitmq_flags() {
    local flag_file="$1"
    local rabbitmq_uri
    rabbitmq_uri="$(read_secret IM_RABBITMQ_URI "${IM_RABBITMQ_URI_FILE}")"
    append_flag "${flag_file}" mq_uri "${rabbitmq_uri}"
    append_flag "${flag_file}" mq_exchange msg_exchange
    append_flag "${flag_file}" mq_queue msg_queue
    append_flag "${flag_file}" mq_routing_key msg_queue
} # append_rabbitmq_flags：从密钥挂载读取 AMQP URI 并写入消息服务参数

write_service_flags() {
    local flag_file="$1"
    case "${IM_SERVICE_NAME}" in
    file)
        write_common_flags "${flag_file}" /file_service/instance file:10002 10002
        append_flag "${flag_file}" storage_path "${IM_FILE_STORAGE_PATH}"
        ;;
    speech)
        write_common_flags "${flag_file}" /speech_service/instance speech:10001 10001
        ;;
    user)
        : >"${flag_file}"
        append_flag "${flag_file}" run_mode false
        append_flag "${flag_file}" log_level 0
        append_flag "${flag_file}" registry_host "${IM_REGISTRY_HOST}"
        append_flag "${flag_file}" base_service /service
        append_flag "${flag_file}" instance_name /user_service/instance
        append_flag "${flag_file}" access_host user:8000
        append_flag "${flag_file}" im_rpc_listen_address 0.0.0.0
        append_flag "${flag_file}" im_rpc_listen_port 8000
        append_flag "${flag_file}" im_rpc_idle_timeout_s -1
        append_flag "${flag_file}" im_rpc_thread_count "${IM_RPC_THREADS}"
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_ES_HOST}"
        append_flag "${flag_file}" redis_host "${IM_REDIS_HOST}"
        append_flag "${flag_file}" redis_port "${IM_REDIS_PORT}"
        append_flag "${flag_file}" redis_db "${IM_REDIS_DB}"
        append_flag "${flag_file}" redis_keep_alive true
        append_flag "${flag_file}" file_service /service/file_service
        if [[ -s "${IM_DEV_SMS_CODE_FILE:-/dev/null}" ]]; then
            export IM_DEV_SMS_CODE
            IM_DEV_SMS_CODE="$(read_secret IM_DEV_SMS_CODE "${IM_DEV_SMS_CODE_FILE}")"
            [[ "${IM_DEV_SMS_CODE}" =~ ^[0-9]{4}$ ]] ||
                fail "开发态短信验证码必须是四位数字。"
        fi
        ;;
    message)
        write_common_flags "${flag_file}" /message_service/instance message:10005 10005
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" file_service /service/file_service
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_ES_HOST}"
        append_rabbitmq_flags "${flag_file}"
        ;;
    friend)
        write_common_flags "${flag_file}" /friend_service/instance friend:10006 10006
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" message_service /service/message_service
        append_mysql_flags "${flag_file}"
        append_flag "${flag_file}" es_host "${IM_ES_HOST}"
        ;;
    transmit)
        write_common_flags "${flag_file}" /transmite_service/instance transmit:10004 10004
        append_flag "${flag_file}" user_service /service/user_service
        append_mysql_flags "${flag_file}"
        append_rabbitmq_flags "${flag_file}"
        ;;
    gateway)
        : >"${flag_file}"
        append_flag "${flag_file}" run_mode false
        append_flag "${flag_file}" log_level 0
        append_flag "${flag_file}" registry_host "${IM_REGISTRY_HOST}"
        append_flag "${flag_file}" base_service /service
        append_flag "${flag_file}" http_listen_host 0.0.0.0
        append_flag "${flag_file}" http_listen_port 9000
        append_flag "${flag_file}" websocket_listen_port 9001
        append_flag "${flag_file}" gateway_rpc_timeout_ms 3000
        append_flag "${flag_file}" websocket_auth_timeout_ms 5000
        append_flag "${flag_file}" websocket_ping_interval_ms 60000
        append_flag "${flag_file}" redis_host "${IM_REDIS_HOST}"
        append_flag "${flag_file}" redis_port "${IM_REDIS_PORT}"
        append_flag "${flag_file}" redis_db "${IM_REDIS_DB}"
        append_flag "${flag_file}" redis_keep_alive true
        append_flag "${flag_file}" user_service /service/user_service
        append_flag "${flag_file}" friend_service /service/friend_service
        append_flag "${flag_file}" message_service /service/message_service
        append_flag "${flag_file}" transmite_service /service/transmite_service
        append_flag "${flag_file}" file_service /service/file_service
        append_flag "${flag_file}" speech_service /service/speech_service
        ;;
    *)
        fail "未知业务服务 ${IM_SERVICE_NAME}。"
        ;;
    esac
} # write_service_flags：按容器角色生成与当前七服务入口一致的完整 gflags 文件

binary_for_service() {
    case "${IM_SERVICE_NAME}" in
    file) echo /im/bin/im_file_service_server ;;
    speech) echo /im/bin/im_speech_service_server ;;
    user) echo /im/bin/im_user_service_server ;;
    message) echo /im/bin/im_message_storage_service_server ;;
    friend) echo /im/bin/im_friend_service_server ;;
    transmit) echo /im/bin/im_message_transmit_service_server ;;
    gateway) echo /im/bin/im_gateway_server ;;
    *) return 1 ;;
    esac
} # binary_for_service：把 Compose 角色映射到共享镜像内的唯一业务二进制

main() {
    require_value IM_REGISTRY_HOST
    require_value IM_RPC_THREADS
    mkdir -p "${IM_RUNTIME_DIR}"
    umask 077
    local flag_file="${IM_RUNTIME_DIR}/${IM_SERVICE_NAME}.flags"
    local binary
    binary="$(binary_for_service)" || fail "无法映射业务服务 ${IM_SERVICE_NAME}。"
    [[ -x "${binary}" ]] || fail "业务二进制不存在或不可执行：${binary}"
    write_service_flags "${flag_file}"
    chmod 600 "${flag_file}"
    exec "${binary}" "--flagfile=${flag_file}"
} # main：生成当前容器的临时配置并以前台进程启动唯一业务服务

main "$@"
