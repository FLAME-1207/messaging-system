#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_TEST_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=im_compose.sh
source "${IM_TEST_SCRIPT_DIR}/im_compose.sh"

IM_TEST_COUNT=0
IM_TEST_PASSED=0

expect_success() {
    local test_name="$1"
    shift
    IM_TEST_COUNT=$((IM_TEST_COUNT + 1))
    if ("$@" >/dev/null 2>&1); then
        IM_TEST_PASSED=$((IM_TEST_PASSED + 1))
        echo "[通过] ${test_name}"
    else
        echo "[失败] ${test_name}" >&2
        ("$@") >&2 || true
    fi
} # expect_success：断言部署校验场景应成功并累计确定性测试结果

expect_failure() {
    local test_name="$1"
    shift
    IM_TEST_COUNT=$((IM_TEST_COUNT + 1))
    if ("$@" >/dev/null 2>&1); then
        echo "[失败] ${test_name} 意外成功" >&2
    else
        IM_TEST_PASSED=$((IM_TEST_PASSED + 1))
        echo "[通过] ${test_name}"
    fi
} # expect_failure：断言危险、缺失或不兼容配置必须安全失败

write_secret() {
    local path="$1"
    local value="$2"
    printf '%s\n' "${value}" >"${path}"
    chmod 600 "${path}"
} # write_secret：为测试场景创建权限受限且只含单行的本地密钥文件

prepare_fixture() {
    local root="$1"
    mkdir -p \
        "${root}/etcd/member" \
        "${root}/mysql/mysql" \
        "${root}/redis" \
        "${root}/elasticsearch/nodes" \
        "${root}/plugins/analysis-ik" \
        "${root}/ik-config" \
        "${root}/rabbitmq/mnesia/rabbit@test-rabbit" \
        "${root}/files" \
        "${root}/secrets"
    : >"${root}/redis/dump.rdb"
    : >"${root}/mysql/auto.cnf"
    : >"${root}/plugins/analysis-ik/plugin-descriptor.properties"
    local ik_file
    for ik_file in IKAnalyzer.cfg.xml main.dic surname.dic quantifier.dic \
        suffix.dic preposition.dic stopword.dic; do
        : >"${root}/ik-config/${ik_file}"
    done
    write_secret "${root}/secrets/mysql-app" app-secret
    write_secret "${root}/secrets/rabbit-uri" 'amqp://im_user:secret@rabbitmq:5672/'
    write_secret "${root}/secrets/backup" 'I_HAVE_A_RECOVERABLE_BACKUP=YES'
    write_secret "${root}/secrets/dev-code" '2468'
} # prepare_fixture：建立最小现有数据、插件、备份标记和密钥测试夹具

export_fixture() {
    local root="$1"
    local fixture_uid
    local fixture_gid
    fixture_uid="$(stat -c '%u' "${root}")"
    fixture_gid="$(stat -c '%g' "${root}")"
    if [[ "${fixture_uid}" == "0" ]]; then
        chown -R 1000:1000 "${root}"
        fixture_uid=1000
        fixture_gid=1000
    fi
    export IM_BUSINESS_IMAGE=im-business:test
    export IM_RUNTIME_UID="${fixture_uid}"
    export IM_RUNTIME_GID="${fixture_gid}"
    export IM_ETCD_DATA_DIR="${root}/etcd"
    export IM_MYSQL_DATA_DIR="${root}/mysql"
    export IM_REDIS_DATA_DIR="${root}/redis"
    export IM_ELASTICSEARCH_DATA_DIR="${root}/elasticsearch"
    export IM_ELASTICSEARCH_PLUGINS_DIR="${root}/plugins"
    export IM_ELASTICSEARCH_IK_CONFIG_DIR="${root}/ik-config"
    export IM_RABBITMQ_DATA_DIR="${root}/rabbitmq"
    export IM_FILE_DATA_DIR="${root}/files"
    export IM_ETCD_NAME=default
    export IM_ETCD_DATA_UID="${fixture_uid}"
    export IM_ETCD_DATA_GID="${fixture_gid}"
    export IM_MYSQL_DATA_UID="${fixture_uid}"
    export IM_MYSQL_DATA_GID="${fixture_gid}"
    export IM_REDIS_DATA_UID="${fixture_uid}"
    export IM_REDIS_DATA_GID="${fixture_gid}"
    export IM_ELASTICSEARCH_DATA_UID="${fixture_uid}"
    export IM_ELASTICSEARCH_DATA_GID="${fixture_gid}"
    export IM_RABBITMQ_DATA_UID="${fixture_uid}"
    export IM_RABBITMQ_DATA_GID="${fixture_gid}"
    export IM_RABBITMQ_HOSTNAME=test-rabbit
    export IM_MYSQL_APP_USER=im_test
    export IM_MYSQL_DATABASE=im
    export IM_MYSQL_APP_PASSWORD_FILE="${root}/secrets/mysql-app"
    export IM_RABBITMQ_APP_URI_FILE="${root}/secrets/rabbit-uri"
    export IM_BACKUP_CONFIRMATION_FILE="${root}/secrets/backup"
    export IM_DEV_SMS_CODE_FILE="${root}/secrets/dev-code"
    export IM_ETCD_DATA_VERSION=3.3.25
    export IM_MYSQL_DATA_VERSION=8.0.39
    export IM_REDIS_DATA_VERSION=6.0.16
    export IM_ELASTICSEARCH_DATA_VERSION=7.17.21
    export IM_RABBITMQ_DATA_VERSION=4.3.4
    export IM_ETCD_IMAGE=quay.io/coreos/etcd:v3.3.25
    export IM_MYSQL_IMAGE=mysql:8.0.39
    export IM_REDIS_IMAGE=redis:6.0.16
    export IM_ELASTICSEARCH_IMAGE=elasticsearch:7.17.21
    export IM_RABBITMQ_IMAGE=rabbitmq:4.3.4
} # export_fixture：把测试夹具映射成完整栈校验所需的环境配置

wrong_secret_owner_environment() {
    local foreign_uid=$((IM_RUNTIME_UID + 1))
    IM_RUNTIME_UID="${foreign_uid}" validate_runtime_secret_owner IM_MYSQL_APP_PASSWORD_FILE
} # wrong_secret_owner_environment：构造运行 UID 与应用密钥所有者不一致的安全失败场景

wrong_data_owner_environment() {
    local foreign_uid=$((IM_MYSQL_DATA_UID + 1))
    IM_MYSQL_DATA_UID="${foreign_uid}" \
        validate_data_owner IM_MYSQL_DATA_DIR IM_MYSQL_DATA_UID IM_MYSQL_DATA_GID
} # wrong_data_owner_environment：构造现有数据所有者与容器运行 UID 不一致的安全失败场景

nested_path_environment() {
    IM_REDIS_DATA_DIR="${IM_MYSQL_DATA_DIR}/mysql" validate_environment
} # nested_path_environment：构造两个直挂数据目录嵌套的危险边界

secret_inside_data_environment() {
    local nested_secret="${IM_FILE_DATA_DIR}/nested-app-secret"
    write_secret "${nested_secret}" app-secret
    IM_MYSQL_APP_PASSWORD_FILE="${nested_secret}" \
        validate_control_file_outside_data IM_MYSQL_APP_PASSWORD_FILE
} # secret_inside_data_environment：构造业务密钥落入可写数据挂载的隔离失败场景

valid_environment() {
    validate_environment
} # valid_environment：验证完整且安全的现有数据配置能够通过

relative_path_environment() {
    IM_MYSQL_DATA_DIR=relative/path validate_environment
} # relative_path_environment：构造相对数据路径并期待安全拒绝

root_path_environment() {
    IM_FILE_DATA_DIR=/ validate_environment
} # root_path_environment：构造系统根数据路径并期待安全拒绝

duplicate_path_environment() {
    IM_REDIS_DATA_DIR="${IM_MYSQL_DATA_DIR}" validate_environment
} # duplicate_path_environment：构造两个组件共享同一数据目录并期待拒绝

missing_backup_environment() {
    IM_BACKUP_CONFIRMATION_FILE=/missing/backup-confirmed.env validate_environment
} # missing_backup_environment：构造缺失备份确认文件并期待拒绝

wide_secret_environment() {
    chmod 644 "${IM_MYSQL_APP_PASSWORD_FILE}"
    validate_environment
} # wide_secret_environment：构造权限过宽的数据库密钥并期待拒绝

downgrade_environment() {
    IM_RABBITMQ_IMAGE=rabbitmq:3.9.13 validate_environment
} # downgrade_environment：构造 RabbitMQ 数据降级镜像并期待拒绝

wrong_node_environment() {
    IM_RABBITMQ_HOSTNAME=another-node validate_environment
} # wrong_node_environment：构造与现有 Mnesia 不一致的节点名并期待拒绝

missing_ik_config_environment() {
    IM_ELASTICSEARCH_IK_CONFIG_DIR=/missing/ik-config validate_environment
} # missing_ik_config_environment：拒绝不存在的 IK 词典挂载源目录

missing_ik_dictionary_environment() {
    IM_ELASTICSEARCH_IK_CONFIG_DIR="${IM_ELASTICSEARCH_PLUGINS_DIR}/analysis-ik" \
        validate_existing_data_markers
} # missing_ik_dictionary_environment：拒绝只有插件描述而缺少内置词典的配置目录

invalid_sms_environment() {
    write_secret "${IM_DEV_SMS_CODE_FILE}" '12ab'
    validate_environment
} # invalid_sms_environment：构造非四位数字开发验证码并期待拒绝

invalid_uri_environment() {
    write_secret "${IM_RABBITMQ_APP_URI_FILE}" 'not-an-amqp-uri'
    validate_environment
} # invalid_uri_environment：构造非 AMQP 密钥内容并期待拒绝

main() {
    local fixture_root
    fixture_root="$(mktemp -d /tmp/im-compose-test.XXXXXX)"
    cleanup() {
        if [[ "${fixture_root}" == /tmp/im-compose-test.* && -d "${fixture_root}" ]]; then
            rm -rf -- "${fixture_root}"
        fi
    } # cleanup：只删除本轮测试创建且前缀已核对的临时夹具目录
    trap cleanup EXIT

    prepare_fixture "${fixture_root}"
    export_fixture "${fixture_root}"
    expect_success "完整安全配置" valid_environment
    expect_failure "拒绝相对数据路径" relative_path_environment
    expect_failure "拒绝系统根数据路径" root_path_environment
    expect_failure "拒绝重复数据路径" duplicate_path_environment
    expect_failure "拒绝嵌套数据路径" nested_path_environment
    expect_failure "拒绝密钥位于数据挂载内" secret_inside_data_environment
    expect_failure "拒绝缺失备份确认" missing_backup_environment
    expect_failure "拒绝权限过宽密钥" wide_secret_environment

    chmod 600 "${IM_MYSQL_APP_PASSWORD_FILE}"
    expect_failure "拒绝业务密钥所有者不匹配" wrong_secret_owner_environment
    expect_failure "拒绝数据目录所有者不匹配" wrong_data_owner_environment
    expect_failure "拒绝 RabbitMQ 数据降级" downgrade_environment
    expect_failure "拒绝 RabbitMQ 节点名漂移" wrong_node_environment
    expect_failure "拒绝缺失 IK 配置目录" missing_ik_config_environment
    expect_failure "拒绝缺失 IK 内置词典" missing_ik_dictionary_environment
    expect_failure "拒绝非法开发验证码" invalid_sms_environment

    write_secret "${IM_DEV_SMS_CODE_FILE}" '2468'
    expect_failure "拒绝非法 AMQP URI" invalid_uri_environment

    expect_success "接受唯一回环端口绑定" gateway_binding_is_loopback '127.0.0.1:9000;' 9000
    expect_failure "拒绝公开网关端口" gateway_binding_is_loopback '0.0.0.0:9000;' 9000
    expect_failure "拒绝重复网关端口绑定" gateway_binding_is_loopback '127.0.0.1:9000;0.0.0.0:9000;' 9000
    expect_failure "拒绝网关端口漂移" gateway_binding_is_loopback '127.0.0.1:9001;' 9000

    local expected_count=20
    if [[ "$(uname -s)" == Linux ]]; then
        expect_success "动态库 SONAME 别名与冲突" bash "${IM_TEST_SCRIPT_DIR}/test_build_im_runtime_image.sh"
        expected_count=21
    fi

    [[ "${IM_TEST_COUNT}" == "${expected_count}" ]] || fail "部署测试数量异常：${IM_TEST_COUNT}"
    [[ "${IM_TEST_PASSED}" == "${IM_TEST_COUNT}" ]] ||
        fail "部署测试通过 ${IM_TEST_PASSED}/${IM_TEST_COUNT}。"
    info "部署脚本测试通过：${IM_TEST_PASSED}/${IM_TEST_COUNT}。"
    cleanup
    trap - EXIT
} # main：运行配置安全测试，并在 Linux 验证动态库别名和冲突边界

main "$@"
