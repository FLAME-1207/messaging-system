#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_COMPOSE_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_COMPOSE_SCRIPT_DIR}/../.." && pwd)"
readonly IM_COMPOSE_FILE="${IM_COMPOSE_FILE:-${IM_REPOSITORY_ROOT}/deploy/compose.yaml}"
readonly IM_DOCKER_ENV_FILE="${IM_DOCKER_ENV_FILE:-${IM_REPOSITORY_ROOT}/config/local.docker.env}"
readonly -a IM_INFRA_SERVICES=(etcd mysql redis elasticsearch rabbitmq)
readonly -a IM_BUSINESS_SERVICES=(file speech user message friend transmit gateway)
readonly -a IM_ALL_SERVICES=("${IM_INFRA_SERVICES[@]}" "${IM_BUSINESS_SERVICES[@]}")
readonly -a IM_HOST_UNITS=(mysql redis-server etcd elasticsearch rabbitmq-server)
readonly -a IM_RESERVED_PORTS=(2379 2380 3306 6379 9200 9300 5672 8000 10001 10002 10004 10005 10006 9000 9001)

fail() {
    echo "[失败] $*" >&2
    exit 1
} # fail：输出完整 Compose 操作失败原因并终止脚本

info() {
    echo "[信息] $*"
} # info：输出完整 Compose 操作进度

warn() {
    echo "[警告] $*" >&2
} # warn：输出不立即终止的部署风险提示

require_command() {
    local command_name="$1"
    command -v "${command_name}" >/dev/null 2>&1 || fail "缺少命令 ${command_name}。"
} # require_command：确认部署动作依赖的宿主机命令存在

load_environment() {
    [[ -f "${IM_DOCKER_ENV_FILE}" ]] ||
        fail "缺少本地 Docker 配置：${IM_DOCKER_ENV_FILE}"
    set -a
    # shellcheck disable=SC1090
    source "${IM_DOCKER_ENV_FILE}"
    : "${IM_ELASTICSEARCH_IK_CONFIG_DIR:=/etc/elasticsearch/analysis-ik}"
    set +a
} # load_environment：载入被 Git 忽略的完整栈路径、镜像与账号配置

compose() {
    docker compose --env-file "${IM_DOCKER_ENV_FILE}" -f "${IM_COMPOSE_FILE}" "$@"
} # compose：使用唯一配置文件调用 Docker Compose v2

require_environment_value() {
    local variable_name="$1"
    [[ -n "${!variable_name:-}" ]] || fail "缺少配置 ${variable_name}。"
} # require_environment_value：确认完整栈必填配置非空

resolved_path() {
    readlink -f -- "$1"
} # resolved_path：把已经存在的部署路径解析为无歧义绝对路径

validate_data_directory() {
    local variable_name="$1"
    local path_value="${!variable_name:-}"
    [[ "${path_value}" == /* ]] || fail "${variable_name} 必须是绝对路径。"
    [[ -d "${path_value}" ]] || fail "${variable_name} 目录不存在。"
    [[ ! -L "${path_value}" ]] || fail "${variable_name} 不接受符号链接目录。"
    local resolved
    resolved="$(resolved_path "${path_value}")"
    case "${resolved}" in
    / | /bin | /boot | /dev | /etc | /home | /im | /lib | /lib64 | /opt | /proc | /root | /run | /sbin | /srv | /sys | /tmp | /usr | /var | /var/lib)
        fail "${variable_name} 指向系统或过宽目录 ${resolved}。"
        ;;
    esac
    [[ -n "${resolved}" && "${resolved}" != "${IM_REPOSITORY_ROOT}" ]] ||
        fail "${variable_name} 指向危险或过宽目录。"
    [[ "${resolved}" != *','* && "${resolved}" != *$'\n'* && "${resolved}" != *$'\r'* ]] ||
        fail "${variable_name} 不能包含逗号或换行符。"
    printf '%s' "${resolved}"
} # validate_data_directory：验证现有数据路径明确、存在且不会指向根目录或仓库根

validate_numeric_identity() {
    local variable_name="$1"
    [[ "${!variable_name:-}" =~ ^[1-9][0-9]*$ ]] ||
        fail "${variable_name} 必须是非 root 正整数。"
} # validate_numeric_identity：验证直挂数据容器只能以明确的非 root UID 或 GID 运行

validate_data_owner() {
    local path_variable="$1"
    local uid_variable="$2"
    local gid_variable="$3"
    local path_value="${!path_variable}"
    local actual_uid
    local actual_gid
    actual_uid="$(stat -c '%u' "${path_value}")"
    actual_gid="$(stat -c '%g' "${path_value}")"
    [[ "${actual_uid}" == "${!uid_variable}" && "${actual_gid}" == "${!gid_variable}" ]] ||
        fail "${path_variable} 所有者为 ${actual_uid}:${actual_gid}，与 ${uid_variable}:${gid_variable}=${!uid_variable}:${!gid_variable} 不一致。"
} # validate_data_owner：确保容器使用现有数据目录的原 UID/GID 而不触发镜像改权

validate_secret_file() {
    local variable_name="$1"
    local file_path="${!variable_name:-}"
    [[ "${file_path}" == /* ]] || fail "${variable_name} 必须是绝对路径。"
    [[ -f "${file_path}" && ! -L "${file_path}" ]] ||
        fail "${variable_name} 必须指向普通非符号链接文件。"
    [[ -s "${file_path}" ]] || fail "${variable_name} 不能为空。"
    local file_mode
    file_mode="$(stat -c '%a' "${file_path}")"
    [[ "${file_mode}" == "400" || "${file_mode}" == "600" ]] ||
        fail "${variable_name} 权限必须是 400 或 600，当前为 ${file_mode}。"
    [[ "$(awk 'END {print NR}' "${file_path}")" == "1" ]] ||
        fail "${variable_name} 必须只包含一行。"
    ! grep -q $'\r' "${file_path}" || fail "${variable_name} 不能包含回车符。"
} # validate_secret_file：验证敏感文件为权限受限的单行普通文件

validate_runtime_secret_owner() {
    local variable_name="$1"
    local file_path="${!variable_name}"
    local file_uid
    file_uid="$(stat -c '%u' "${file_path}")"
    [[ "${file_uid}" == "${IM_RUNTIME_UID}" ]] ||
        fail "${variable_name} 所有者 UID 必须与 IM_RUNTIME_UID=${IM_RUNTIME_UID} 一致，当前为 ${file_uid}。"
} # validate_runtime_secret_owner：确保文件型 Compose secret 能被非 root 业务容器读取

validate_control_file_outside_data() {
    local variable_name="$1"
    local control_path
    control_path="$(resolved_path "${!variable_name}")"
    local data_variable
    for data_variable in \
        IM_ETCD_DATA_DIR IM_MYSQL_DATA_DIR IM_REDIS_DATA_DIR \
        IM_ELASTICSEARCH_DATA_DIR IM_RABBITMQ_DATA_DIR IM_FILE_DATA_DIR; do
        local data_path
        data_path="$(resolved_path "${!data_variable}")"
        [[ "${control_path}" != "${data_path}" && "${control_path}" != "${data_path}"/* ]] ||
            fail "${variable_name} 不能位于直接挂载的 ${data_variable} 内。"
    done
} # validate_control_file_outside_data：防止密钥或备份标记被业务数据容器意外读写

validate_version_pin() {
    local component_name="$1"
    local version_variable="$2"
    local image_variable="$3"
    local version_value="${!version_variable:-}"
    local image_value="${!image_variable:-}"
    [[ "${version_value}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] ||
        fail "${version_variable} 必须是三段数字版本。"
    local escaped_version="${version_value//./\\.}"
    [[ "${image_value}" =~ :v?${escaped_version}(-[^/]*)?$ ]] ||
        fail "${component_name} 镜像 ${image_value:-空} 未固定为现有数据版本 ${version_value}。"
} # validate_version_pin：禁止基础组件镜像以低版本打开现有数据目录

validate_image_configuration() {
    local required_variable
    for required_variable in \
        IM_ETCD_DATA_VERSION IM_MYSQL_DATA_VERSION IM_REDIS_DATA_VERSION \
        IM_ELASTICSEARCH_DATA_VERSION IM_RABBITMQ_DATA_VERSION \
        IM_ETCD_IMAGE IM_MYSQL_IMAGE IM_REDIS_IMAGE \
        IM_ELASTICSEARCH_IMAGE IM_RABBITMQ_IMAGE; do
        require_environment_value "${required_variable}"
    done
    validate_version_pin Etcd IM_ETCD_DATA_VERSION IM_ETCD_IMAGE
    validate_version_pin MySQL IM_MYSQL_DATA_VERSION IM_MYSQL_IMAGE
    validate_version_pin Redis IM_REDIS_DATA_VERSION IM_REDIS_IMAGE
    validate_version_pin Elasticsearch IM_ELASTICSEARCH_DATA_VERSION IM_ELASTICSEARCH_IMAGE
    validate_version_pin RabbitMQ IM_RABBITMQ_DATA_VERSION IM_RABBITMQ_IMAGE
} # validate_image_configuration：在不读取数据或密钥的前提下校验五个基础镜像版本锁定

validate_existing_data_markers() {
    [[ -d "${IM_ETCD_DATA_DIR}/member" ]] || fail "Etcd 数据目录缺少 member。"
    [[ -d "${IM_MYSQL_DATA_DIR}/mysql" && -f "${IM_MYSQL_DATA_DIR}/auto.cnf" ]] ||
        fail "MySQL 数据目录缺少 mysql 系统库或 auto.cnf。"
    [[ -f "${IM_REDIS_DATA_DIR}/dump.rdb" || -d "${IM_REDIS_DATA_DIR}/appendonlydir" ]] ||
        fail "Redis 数据目录缺少 dump.rdb 或 appendonlydir。"
    [[ -d "${IM_ELASTICSEARCH_DATA_DIR}/nodes" ]] ||
        fail "Elasticsearch 数据目录缺少 nodes。"
    [[ -d "${IM_RABBITMQ_DATA_DIR}/mnesia" ]] || fail "RabbitMQ 数据目录缺少 mnesia。"
    [[ -f "${IM_ELASTICSEARCH_PLUGINS_DIR}/analysis-ik/plugin-descriptor.properties" ]] ||
        fail "Elasticsearch 插件目录缺少 IK 描述文件。"
    local ik_file
    for ik_file in IKAnalyzer.cfg.xml main.dic surname.dic quantifier.dic \
        suffix.dic preposition.dic stopword.dic; do
        [[ -f "${IM_ELASTICSEARCH_IK_CONFIG_DIR}/${ik_file}" ]] ||
            fail "Elasticsearch IK 词典目录缺少 ${ik_file}。"
    done

    local expected_node="rabbit@${IM_RABBITMQ_HOSTNAME}"
    find "${IM_RABBITMQ_DATA_DIR}/mnesia" -maxdepth 1 -mindepth 1 \
        -name "${expected_node}*" -print -quit | grep -q . ||
        fail "RabbitMQ Mnesia 目录与 ${expected_node} 不匹配。"
} # validate_existing_data_markers：确认 3B 挂载的是现有数据而不是误填的空目录

validate_backup_confirmation() {
    validate_secret_file IM_BACKUP_CONFIRMATION_FILE
    grep -Fxq 'I_HAVE_A_RECOVERABLE_BACKUP=YES' "${IM_BACKUP_CONFIRMATION_FILE}" ||
        fail "备份确认文件缺少 I_HAVE_A_RECOVERABLE_BACKUP=YES。"
    local marker_path
    marker_path="$(resolved_path "${IM_BACKUP_CONFIRMATION_FILE}")"
    local data_path
    for data_path in \
        "${IM_ETCD_DATA_DIR}" "${IM_MYSQL_DATA_DIR}" "${IM_REDIS_DATA_DIR}" \
        "${IM_ELASTICSEARCH_DATA_DIR}" "${IM_RABBITMQ_DATA_DIR}" "${IM_FILE_DATA_DIR}"; do
        local resolved_data_path
        resolved_data_path="$(resolved_path "${data_path}")"
        [[ "${marker_path}" != "${resolved_data_path}"/* ]] ||
            fail "备份确认文件不能位于被挂载的数据目录内。"
    done
} # validate_backup_confirmation：要求用户在数据目录之外显式确认存在可恢复备份

validate_environment() {
    local required_variable
    for required_variable in \
        IM_BUSINESS_IMAGE IM_RUNTIME_UID IM_RUNTIME_GID \
        IM_ETCD_DATA_DIR IM_MYSQL_DATA_DIR IM_REDIS_DATA_DIR \
        IM_ELASTICSEARCH_DATA_DIR IM_ELASTICSEARCH_PLUGINS_DIR \
        IM_ELASTICSEARCH_IK_CONFIG_DIR \
        IM_RABBITMQ_DATA_DIR IM_FILE_DATA_DIR IM_ETCD_NAME IM_RABBITMQ_HOSTNAME \
        IM_ETCD_DATA_UID IM_ETCD_DATA_GID IM_MYSQL_DATA_UID IM_MYSQL_DATA_GID \
        IM_REDIS_DATA_UID IM_REDIS_DATA_GID \
        IM_ELASTICSEARCH_DATA_UID IM_ELASTICSEARCH_DATA_GID \
        IM_RABBITMQ_DATA_UID IM_RABBITMQ_DATA_GID \
        IM_MYSQL_APP_USER IM_MYSQL_DATABASE \
        IM_MYSQL_APP_PASSWORD_FILE \
        IM_RABBITMQ_APP_URI_FILE IM_BACKUP_CONFIRMATION_FILE \
        IM_ETCD_DATA_VERSION IM_MYSQL_DATA_VERSION IM_REDIS_DATA_VERSION \
        IM_ELASTICSEARCH_DATA_VERSION IM_RABBITMQ_DATA_VERSION \
        IM_ETCD_IMAGE IM_MYSQL_IMAGE IM_REDIS_IMAGE \
        IM_ELASTICSEARCH_IMAGE IM_RABBITMQ_IMAGE; do
        require_environment_value "${required_variable}"
    done
    local identity_variable
    for identity_variable in \
        IM_RUNTIME_UID IM_RUNTIME_GID \
        IM_ETCD_DATA_UID IM_ETCD_DATA_GID IM_MYSQL_DATA_UID IM_MYSQL_DATA_GID \
        IM_REDIS_DATA_UID IM_REDIS_DATA_GID \
        IM_ELASTICSEARCH_DATA_UID IM_ELASTICSEARCH_DATA_GID \
        IM_RABBITMQ_DATA_UID IM_RABBITMQ_DATA_GID; do
        validate_numeric_identity "${identity_variable}"
    done
    [[ "${IM_MYSQL_POOL_COUNT:-2}" =~ ^[1-9][0-9]*$ ]] ||
        fail "IM_MYSQL_POOL_COUNT 必须是正整数。"
    [[ "${IM_RPC_THREADS:-2}" =~ ^[1-9][0-9]*$ ]] || fail "IM_RPC_THREADS 必须是正整数。"
    local gateway_port
    for gateway_port in "${IM_GATEWAY_HTTP_PORT:-9000}" "${IM_GATEWAY_WEBSOCKET_PORT:-9001}"; do
        [[ "${gateway_port}" =~ ^[1-9][0-9]*$ && "${gateway_port}" -le 65535 ]] ||
            fail "网关发布端口必须位于 1..65535。"
    done
    [[ "${IM_GATEWAY_HTTP_PORT:-9000}" != "${IM_GATEWAY_WEBSOCKET_PORT:-9001}" ]] ||
        fail "HTTP 与 WebSocket 发布端口不能相同。"

    local -A resolved_directories=()
    local directory_variable
    for directory_variable in \
        IM_ETCD_DATA_DIR IM_MYSQL_DATA_DIR IM_REDIS_DATA_DIR \
        IM_ELASTICSEARCH_DATA_DIR IM_ELASTICSEARCH_PLUGINS_DIR \
        IM_ELASTICSEARCH_IK_CONFIG_DIR \
        IM_RABBITMQ_DATA_DIR IM_FILE_DATA_DIR; do
        local directory_path
        directory_path="$(validate_data_directory "${directory_variable}")"
        local existing_path
        for existing_path in "${!resolved_directories[@]}"; do
            [[ "${directory_path}" != "${existing_path}" && \
               "${directory_path}" != "${existing_path}"/* && \
               "${existing_path}" != "${directory_path}"/* ]] ||
                fail "${directory_variable} 与 ${resolved_directories[${existing_path}]} 的路径重复或嵌套。"
        done
        resolved_directories["${directory_path}"]="${directory_variable}"
    done

    validate_data_owner IM_ETCD_DATA_DIR IM_ETCD_DATA_UID IM_ETCD_DATA_GID
    validate_data_owner IM_MYSQL_DATA_DIR IM_MYSQL_DATA_UID IM_MYSQL_DATA_GID
    validate_data_owner IM_REDIS_DATA_DIR IM_REDIS_DATA_UID IM_REDIS_DATA_GID
    validate_data_owner IM_ELASTICSEARCH_DATA_DIR IM_ELASTICSEARCH_DATA_UID IM_ELASTICSEARCH_DATA_GID
    validate_data_owner IM_RABBITMQ_DATA_DIR IM_RABBITMQ_DATA_UID IM_RABBITMQ_DATA_GID
    validate_data_owner IM_FILE_DATA_DIR IM_RUNTIME_UID IM_RUNTIME_GID

    validate_secret_file IM_MYSQL_APP_PASSWORD_FILE
    validate_secret_file IM_RABBITMQ_APP_URI_FILE
    validate_runtime_secret_owner IM_MYSQL_APP_PASSWORD_FILE
    validate_runtime_secret_owner IM_RABBITMQ_APP_URI_FILE
    validate_control_file_outside_data IM_MYSQL_APP_PASSWORD_FILE
    validate_control_file_outside_data IM_RABBITMQ_APP_URI_FILE
    grep -Eq '^amqps?://[^[:space:]]+$' "${IM_RABBITMQ_APP_URI_FILE}" ||
        fail "IM_RABBITMQ_APP_URI_FILE 必须包含单行 AMQP URI。"
    if [[ -n "${IM_DEV_SMS_CODE_FILE:-}" ]]; then
        validate_secret_file IM_DEV_SMS_CODE_FILE
        validate_runtime_secret_owner IM_DEV_SMS_CODE_FILE
        validate_control_file_outside_data IM_DEV_SMS_CODE_FILE
        grep -Eq '^[0-9]{4}$' "${IM_DEV_SMS_CODE_FILE}" ||
            fail "开发态短信验证码文件必须只包含四位数字。"
    fi
    validate_backup_confirmation
    validate_control_file_outside_data IM_BACKUP_CONFIRMATION_FILE
    validate_image_configuration
    validate_existing_data_markers
} # validate_environment：集中验证 3B 路径、备份、密钥、版本和数据标记

check_host_services_stopped() {
    local active_units=()
    local unit
    for unit in "${IM_HOST_UNITS[@]}"; do
        systemctl is-active --quiet "${unit}" && active_units+=("${unit}")
    done
    ((${#active_units[@]} == 0)) ||
        fail "宿主机基础组件仍在运行：${active_units[*]}。先停止它们，禁止双写现有数据。"

    if compose_has_containers; then
        warn "Compose 项目已经存在容器，跳过宿主机端口空闲检查以支持幂等恢复启动。"
        return
    fi

    local occupied_ports=()
    local port
    for port in "${IM_RESERVED_PORTS[@]}"; do
        ss -ltnH | awk -v suffix=":${port}" '$4 ~ suffix "$" {found=1} END {exit(found ? 0 : 1)}' &&
            occupied_ports+=("${port}")
    done
    ((${#occupied_ports[@]} == 0)) ||
        fail "宿主机仍有相关监听端口：${occupied_ports[*]}。先停止现有业务栈。"
} # check_host_services_stopped：阻止宿主机进程和容器同时写已有数据

check_resource_floor() {
    local memory_kib
    local swap_kib
    memory_kib="$(awk '/^MemTotal:/ {print $2}' /proc/meminfo)"
    swap_kib="$(awk '/^SwapTotal:/ {print $2}' /proc/meminfo)"
    ((memory_kib + swap_kib >= 3 * 1024 * 1024)) ||
        fail "内存与 Swap 合计不足 3 GiB，不允许启动完整十二容器栈。"
    local max_map_count
    max_map_count="$(sysctl -n vm.max_map_count)"
    ((max_map_count >= 262144)) ||
        fail "vm.max_map_count=${max_map_count}，Elasticsearch 7.17.21 需要至少 262144。"

    local docker_root
    local available_kib
    docker_root="$(docker info --format '{{.DockerRootDir}}')"
    available_kib="$(df -Pk "${docker_root}" | awk 'NR == 2 {print $4}')"
    [[ "${available_kib}" =~ ^[0-9]+$ ]] || fail "无法读取 Docker 数据根目录剩余空间。"
    ((available_kib >= 6 * 1024 * 1024)) ||
        fail "Docker 数据根目录剩余空间不足 6 GiB。"
} # check_resource_floor：确认完整栈的内存、Swap、Elasticsearch 映射数和 Docker 磁盘空间下限

check_required_images() {
    local image_variable
    for image_variable in \
        IM_ETCD_IMAGE IM_MYSQL_IMAGE IM_REDIS_IMAGE \
        IM_ELASTICSEARCH_IMAGE IM_RABBITMQ_IMAGE; do
        docker image inspect "${!image_variable}" >/dev/null 2>&1 ||
            fail "缺少基础镜像 ${!image_variable}，请在停止宿主机服务前先执行 pull。"
    done
} # check_required_images：确认权限探测和完整栈启动所需的固定基础镜像已在本地

probe_mount_as_numeric_user() {
    local component_name="$1"
    local image_name="$2"
    local numeric_user="$3"
    local host_path="$4"
    local access_mode="${5:-false}"
    local mount_spec="type=bind,source=${host_path},target=/probe"
    local test_command='test -r /probe && test -x /probe && test -w /probe'
    if [[ "${access_mode}" == "true" ]]; then
        mount_spec+=",readonly"
        test_command='test -r /probe && test -x /probe'
    fi
    docker run --rm --network none --read-only \
        --user "${numeric_user}" \
        --mount "${mount_spec}" \
        --entrypoint sh "${image_name}" \
        -c "${test_command}" >/dev/null ||
        fail "${component_name} 运行用户 ${numeric_user} 无法读写 ${host_path}。"
} # probe_mount_as_numeric_user：不写数据地验证显式非 root UID/GID 对直挂目录的权限

compose_has_containers() {
    [[ -n "$(compose ps -aq 2>/dev/null || true)" ]]
} # compose_has_containers：判断当前 Compose 项目是否已经创建任何容器

check_mount_permissions() {
    if compose_has_containers; then
        warn "Compose 容器已经存在，跳过额外目录挂载探测；仍保留路径和版本检查。"
        return
    fi
    probe_mount_as_numeric_user Etcd "${IM_ETCD_IMAGE}" \
        "${IM_ETCD_DATA_UID}:${IM_ETCD_DATA_GID}" "${IM_ETCD_DATA_DIR}"
    probe_mount_as_numeric_user MySQL "${IM_MYSQL_IMAGE}" \
        "${IM_MYSQL_DATA_UID}:${IM_MYSQL_DATA_GID}" "${IM_MYSQL_DATA_DIR}"
    probe_mount_as_numeric_user Redis "${IM_REDIS_IMAGE}" \
        "${IM_REDIS_DATA_UID}:${IM_REDIS_DATA_GID}" "${IM_REDIS_DATA_DIR}"
    probe_mount_as_numeric_user Elasticsearch "${IM_ELASTICSEARCH_IMAGE}" \
        "${IM_ELASTICSEARCH_DATA_UID}:${IM_ELASTICSEARCH_DATA_GID}" \
        "${IM_ELASTICSEARCH_DATA_DIR}"
    probe_mount_as_numeric_user Elasticsearch插件 "${IM_ELASTICSEARCH_IMAGE}" \
        "${IM_ELASTICSEARCH_DATA_UID}:${IM_ELASTICSEARCH_DATA_GID}" \
        "${IM_ELASTICSEARCH_PLUGINS_DIR}" true
    probe_mount_as_numeric_user Elasticsearch词典 "${IM_ELASTICSEARCH_IMAGE}" \
        "${IM_ELASTICSEARCH_DATA_UID}:${IM_ELASTICSEARCH_DATA_GID}" \
        "${IM_ELASTICSEARCH_IK_CONFIG_DIR}" true
    probe_mount_as_numeric_user RabbitMQ "${IM_RABBITMQ_IMAGE}" \
        "${IM_RABBITMQ_DATA_UID}:${IM_RABBITMQ_DATA_GID}" \
        "${IM_RABBITMQ_DATA_DIR}"
    probe_mount_as_numeric_user 文件服务 "${IM_BUSINESS_IMAGE}" \
        "${IM_RUNTIME_UID}:${IM_RUNTIME_GID}" "${IM_FILE_DATA_DIR}"
} # check_mount_permissions：在服务停写后以真实容器账号只读探测现有目录权限

check_business_image() {
    docker image inspect "${IM_BUSINESS_IMAGE}" >/dev/null 2>&1 ||
        fail "共享业务镜像不存在，请先执行 build。"
    local expected_revision
    local actual_revision
    expected_revision="$(git -C "${IM_REPOSITORY_ROOT}" rev-parse HEAD)"
    actual_revision="$(docker image inspect \
        --format '{{ index .Config.Labels "org.opencontainers.image.revision" }}' \
        "${IM_BUSINESS_IMAGE}")"
    [[ "${actual_revision}" == "${expected_revision}" ]] ||
        fail "共享业务镜像对应 ${actual_revision:-未知提交}，当前仓库为 ${expected_revision}。请重新 build。"
} # check_business_image：要求完整栈使用当前待验收提交构建的共享业务镜像

preflight() {
    [[ "$(uname -s)" == "Linux" ]] || fail "完整 Compose 只能在正式 Linux 环境运行。"
    for command_name in docker git readlink stat awk grep find ss systemctl timeout sysctl df; do
        require_command "${command_name}"
    done
    docker compose version >/dev/null 2>&1 || fail "需要 Docker Compose v2。"
    docker info >/dev/null 2>&1 || fail "Docker Engine 不可用或当前用户无权限。"
    validate_environment
    check_host_services_stopped
    check_resource_floor
    check_required_images
    check_business_image
    check_mount_permissions
    compose config --quiet
    info "前置检查通过：数据路径、备份、版本、端口、资源、镜像和 Compose 均满足启动门槛。"
} # preflight：在不修改数据的前提下完成十二容器启动前的全部保护检查

pull_images() {
    require_command docker
    docker compose version >/dev/null 2>&1 || fail "需要 Docker Compose v2。"
    validate_image_configuration
    compose pull etcd mysql redis elasticsearch rabbitmq
    check_required_images
    info "五个固定基础镜像已拉取；尚未停止宿主机服务或挂载现有数据。"
} # pull_images：在迁移停机前只拉取五个固定基础镜像供后续离线检查

wait_for_health() {
    local service_name="$1"
    local timeout_seconds="${2:-180}"
    local container_id
    container_id="$(compose ps -q "${service_name}")"
    [[ -n "${container_id}" ]] || fail "服务 ${service_name} 没有容器实例。"
    local elapsed=0
    while ((elapsed < timeout_seconds)); do
        local state
        state="$(docker inspect --format \
            '{{if .State.Health}}{{.State.Health.Status}}{{else}}{{.State.Status}}{{end}}' \
            "${container_id}")"
        case "${state}" in
        healthy | running)
            info "${service_name} 已就绪。"
            return
            ;;
        unhealthy | exited | dead)
            compose logs --tail 80 "${service_name}" >&2 || true
            fail "${service_name} 进入 ${state} 状态。"
            ;;
        esac
        sleep 2
        elapsed=$((elapsed + 2))
    done
    compose logs --tail 80 "${service_name}" >&2 || true
    fail "${service_name} 未在 ${timeout_seconds} 秒内就绪。"
} # wait_for_health：等待指定容器健康并在失败时保留最近日志

start_group() {
    local service_name
    compose up -d --no-deps "$@"
    for service_name in "$@"; do
        wait_for_health "${service_name}" 240
    done
} # start_group：启动一个受限依赖组并等待组内每个容器健康

start_stack() {
    preflight
    info "阶段 1/5：启动五个基础组件。"
    start_group etcd mysql redis elasticsearch rabbitmq
    info "阶段 2/5：启动文件与语音服务。"
    start_group file speech
    info "阶段 3/5：启动用户服务。"
    start_group user
    info "阶段 4/5：启动消息存储、好友与消息转发服务。"
    start_group message
    start_group friend transmit
    info "阶段 5/5：启动网关。"
    start_group gateway
    verify_stack
} # start_stack：在一次完整交付内按资源与调用依赖分组启动十二个容器

gateway_binding_is_loopback() {
    local binding_value="$1"
    local expected_port="$2"
    [[ "${binding_value}" == "127.0.0.1:${expected_port};" ]]
} # gateway_binding_is_loopback：要求单个网关端口只绑定预期的宿主机回环地址

verify_stack() {
    local service_name
    for service_name in "${IM_ALL_SERVICES[@]}"; do
        wait_for_health "${service_name}" 10
    done

    local registrations
    registrations="$(compose exec -T etcd sh -c \
        'ETCDCTL_API=3 etcdctl --endpoints=http://127.0.0.1:2379 get --prefix /service --keys-only')"
    local service_key
    for service_key in file_service speech_service user_service message_service friend_service transmite_service; do
        grep -q "/service/${service_key}/" <<<"${registrations}" ||
            fail "Etcd 缺少 ${service_key} 注册。"
    done

    local gateway_id
    gateway_id="$(compose ps -q gateway)"
    [[ -n "${gateway_id}" ]] || fail "网关容器不存在。"
    local binding_count
    binding_count="$(docker inspect --format '{{len .HostConfig.PortBindings}}' "${gateway_id}")"
    [[ "${binding_count}" == 2 ]] || fail "网关发布端口数量不是预期的两个。"
    local published_http
    local published_websocket
    published_http="$(docker inspect --format \
        '{{range index .HostConfig.PortBindings "9000/tcp"}}{{.HostIp}}:{{.HostPort}};{{end}}' \
        "${gateway_id}")"
    published_websocket="$(docker inspect --format \
        '{{range index .HostConfig.PortBindings "9001/tcp"}}{{.HostIp}}:{{.HostPort}};{{end}}' \
        "${gateway_id}")"
    gateway_binding_is_loopback "${published_http}" "${IM_GATEWAY_HTTP_PORT:-9000}" ||
        fail "HTTP 端口未唯一绑定到 127.0.0.1:${IM_GATEWAY_HTTP_PORT:-9000}。"
    gateway_binding_is_loopback "${published_websocket}" "${IM_GATEWAY_WEBSOCKET_PORT:-9001}" ||
        fail "WebSocket 端口未唯一绑定到 127.0.0.1:${IM_GATEWAY_WEBSOCKET_PORT:-9001}。"
    local effective_http
    local effective_websocket
    effective_http="$(docker inspect --format \
        '{{range index .NetworkSettings.Ports "9000/tcp"}}{{.HostIp}}:{{.HostPort}};{{end}}' \
        "${gateway_id}")"
    effective_websocket="$(docker inspect --format \
        '{{range index .NetworkSettings.Ports "9001/tcp"}}{{.HostIp}}:{{.HostPort}};{{end}}' \
        "${gateway_id}")"
    gateway_binding_is_loopback "${effective_http}" "${IM_GATEWAY_HTTP_PORT:-9000}" ||
        fail "Docker 未实际发布 HTTP 回环端口。"
    gateway_binding_is_loopback "${effective_websocket}" "${IM_GATEWAY_WEBSOCKET_PORT:-9001}" ||
        fail "Docker 未实际发布 WebSocket 回环端口。"
    timeout 3 bash -c "</dev/tcp/127.0.0.1/${IM_GATEWAY_HTTP_PORT:-9000}" ||
        fail "宿主机无法访问网关 HTTP 回环端口。"
    timeout 3 bash -c "</dev/tcp/127.0.0.1/${IM_GATEWAY_WEBSOCKET_PORT:-9001}" ||
        fail "宿主机无法访问网关 WebSocket 回环端口。"
    info "完整栈验证通过：12/12 容器健康、6/6 RPC 服务注册、网关仅回环可达。"
} # verify_stack：核对容器健康、Etcd 注册和网关最小暴露边界

inventory() {
    info "请在停止宿主机服务前保存本输出，不包含密码。"
    uname -a
    free -h
    df -h
    command -v etcd >/dev/null 2>&1 && etcd --version | head -n 2 || true
    if command -v mysqld >/dev/null 2>&1; then
        mysqld --version
    elif command -v mysql >/dev/null 2>&1; then
        mysql --version
    fi
    command -v redis-server >/dev/null 2>&1 && redis-server --version || true
    if command -v curl >/dev/null 2>&1; then
        curl -fsS http://127.0.0.1:9200 2>/dev/null |
            grep -E '"number"|"lucene_version"' || true
    fi
    if command -v dpkg-query >/dev/null 2>&1 &&
        dpkg-query -W -f='${Status}' rabbitmq-server 2>/dev/null |
            grep -q '^install ok installed$'; then
        dpkg-query -W -f='RabbitMQ server package ${Version}\n' rabbitmq-server
    elif command -v rabbitmqctl >/dev/null 2>&1; then
        rabbitmqctl version 2>/dev/null | head -n 1 || true
    fi
    printf '%-24s %-8s %-8s %s\n' "路径" "UID" "GID" "权限"
    local variable_name
    for variable_name in \
        IM_ETCD_DATA_DIR IM_MYSQL_DATA_DIR IM_REDIS_DATA_DIR \
        IM_ELASTICSEARCH_DATA_DIR IM_ELASTICSEARCH_PLUGINS_DIR \
        IM_ELASTICSEARCH_IK_CONFIG_DIR \
        IM_RABBITMQ_DATA_DIR IM_FILE_DATA_DIR; do
        local path_value="${!variable_name:-}"
        if stat -c "${variable_name} %u %g %a" "${path_value}" 2>/dev/null; then
            continue
        fi
        if command -v sudo >/dev/null 2>&1 &&
            sudo -n stat -c "${variable_name} %u %g %a" "${path_value}" 2>/dev/null; then
            continue
        fi
        warn "${variable_name} 无法读取或不存在：${path_value}；请使用 sudo stat 人工核对。"
    done
} # inventory：只读记录现有组件版本、资源与数据目录属主供 3B 核对

usage() {
    cat <<'EOF'
用法：scripts/linux/im_compose.sh <command>

  inventory   停止宿主机服务前只读记录版本、资源和目录属主
  config      展开并校验 Compose 配置
  pull        只拉取五个固定基础镜像，不挂载或修改现有数据
  preflight   执行不修改数据的完整启动前检查
  build       从 build/brpc-linux 构建七服务共享运行镜像
  up          前置检查后按五组启动完整十二容器栈
  verify      验证 12 个容器、6 个 Etcd 注册与网关回环端口
  status      显示 Compose 容器状态
  logs        跟随完整栈日志
  down        停止并删除容器/网络，绝不删除或移动现有数据
  test        运行部署脚本的确定性成功、失败与边界测试
EOF
} # usage：展示完整栈唯一操作入口与非破坏性边界

main() {
    local command_name="${1:-help}"
    (($# <= 1)) || fail "最多接受一个子命令。"
    case "${command_name}" in
    help | --help | -h)
        usage
        return
        ;;
    test)
        "${IM_COMPOSE_SCRIPT_DIR}/test_im_compose.sh"
        return
        ;;
    esac

    load_environment
    case "${command_name}" in
    inventory)
        inventory
        ;;
    config)
        require_command docker
        docker compose version >/dev/null 2>&1 || fail "需要 Docker Compose v2。"
        compose config
        ;;
    pull)
        pull_images
        ;;
    preflight)
        preflight
        ;;
    build)
        "${IM_COMPOSE_SCRIPT_DIR}/build_im_runtime_image.sh"
        ;;
    up)
        start_stack
        ;;
    verify)
        require_command docker
        verify_stack
        ;;
    status)
        require_command docker
        compose ps
        ;;
    logs)
        require_command docker
        compose logs --tail 100 --follow
        ;;
    down)
        require_command docker
        compose down --remove-orphans
        info "容器和网络已停止；3B 数据目录、密钥与业务镜像均未删除。"
        ;;
    *)
        usage >&2
        fail "未知子命令 ${command_name}。"
        ;;
    esac
} # main：分派完整栈盘点、构建、检查、启动、验证、日志和停止动作

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    main "$@"
fi
