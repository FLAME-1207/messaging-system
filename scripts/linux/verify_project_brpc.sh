#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_BRPC_VERSION="1.16.0"
readonly IM_BRPC_COMMIT="37efd2e2b26aa6408fd308490acf14d86713c3fc"
readonly IM_EXPECTED_PROTOBUF_VERSION="3.12.4"
readonly IM_EXPECTED_ES_VERSION="7.17.21"
readonly IM_EXPECTED_REDIS_VERSION="6.0.16"
readonly IM_EXPECTED_HIREDIS_VERSION="0.14.1"
readonly IM_EXPECTED_REDIS_PLUS_PLUS_VERSION="1.3.15"
readonly IM_EXPECTED_RABBITMQ_VERSION="4.3.4"
readonly IM_EXPECTED_AMQP_CPP_VERSION="4.3.27"
readonly IM_EXPECTED_HTTPLIB_VERSION="0.16.0"
readonly IM_EXPECTED_WEBSOCKETPP_VERSION="0.8.2"
readonly IM_ETCD_ENDPOINT="${IM_ETCD_ENDPOINT:-http://127.0.0.1:2379}"
readonly IM_ETCD_PORT="${IM_ETCD_PORT:-2379}"
readonly IM_REDIS_TEST_HOST="127.0.0.1"
readonly IM_REDIS_TEST_PORT="${IM_REDIS_TEST_PORT:-16379}"
readonly IM_REDIS_TEST_DB="0"
readonly IM_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly IM_REPOSITORY_ROOT="$(cd "${IM_SCRIPT_DIR}/../.." && pwd)"
readonly IM_BRPC_ROOT="${IM_PROJECT_BRPC_ROOT:-${IM_REPOSITORY_ROOT}/../im-brpc-work/brpc-1.16.0/build-im/output}"
readonly IM_BRPC_SOURCE_DIR="${IM_BRPC_ROOT}/../.."
readonly IM_ES_DEPENDENCY_ROOT="${IM_PROJECT_ES_ROOT:-/opt/im-deps/es}"
readonly IM_REDIS_DEPENDENCY_ROOT="${IM_PROJECT_REDIS_ROOT:-/opt/im-deps/redis}"
readonly IM_RABBITMQ_DEPENDENCY_ROOT="${IM_PROJECT_RABBITMQ_ROOT:-/usr/local}"
readonly IM_HTTP_DEPENDENCY_ROOT="${IM_PROJECT_HTTP_ROOT:-/opt/im-deps/gateway/cpp-httplib}"
readonly IM_WEBSOCKETPP_DEPENDENCY_ROOT="${IM_PROJECT_WEBSOCKETPP_ROOT:-/opt/im-deps/gateway/websocketpp}"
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

for required_command in git cmake ctest ninja protoc pkg-config awk curl grep redis-server redis-cli rabbitmqctl systemctl dpkg-query mktemp readlink ldd tail; do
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
[[ "${IM_REDIS_TEST_PORT}" =~ ^[0-9]+$ ]] &&
    ((10#${IM_REDIS_TEST_PORT} >= 1024 && 10#${IM_REDIS_TEST_PORT} <= 65535)) ||
    fail "IM_REDIS_TEST_PORT 必须是 1024 到 65535 的整数，当前值为 ${IM_REDIS_TEST_PORT}。"
[[ -n "${IM_ES_HOST:-}" ]] ||
    fail "未设置 IM_ES_HOST；请先启动 Elasticsearch 7.17.21 并导出例如 http://127.0.0.1:9200/。"
[[ -n "${IM_MYSQL_HOST:-}" && -n "${IM_MYSQL_USER:-}" && -n "${IM_MYSQL_PSWD:-}" ]] ||
    fail "未设置 IM_MYSQL_HOST/IM_MYSQL_USER/IM_MYSQL_PSWD；真实注册与 ODB 测试不得跳过。"
[[ -n "${IM_RABBITMQ_URI:-}" ]] ||
    fail "未设置 IM_RABBITMQ_URI；真实 RabbitMQ 投递测试不得跳过。"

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

httplib_header="${IM_HTTP_DEPENDENCY_ROOT}/include/httplib.h"
[[ -f "${httplib_header}" ]] ||
    fail "未找到 cpp-httplib 头文件：${httplib_header}；请先按 docs/gateway-service.md 安装固定依赖。"
grep -Eq '^#define CPPHTTPLIB_VERSION "0\.16\.0"$' "${httplib_header}" ||
    fail "cpp-httplib 版本不是固定的 ${IM_EXPECTED_HTTPLIB_VERSION}。"
websocketpp_version_header="${IM_WEBSOCKETPP_DEPENDENCY_ROOT}/include/websocketpp/version.hpp"
[[ -f "${websocketpp_version_header}" ]] ||
    fail "未找到 websocketpp 版本头：${websocketpp_version_header}；请先按 docs/gateway-service.md 安装固定依赖。"
grep -Eq 'static[[:space:]]+int[[:space:]]+const[[:space:]]+major_version[[:space:]]*=[[:space:]]*0;' "${websocketpp_version_header}" &&
grep -Eq 'static[[:space:]]+int[[:space:]]+const[[:space:]]+minor_version[[:space:]]*=[[:space:]]*8;' "${websocketpp_version_header}" &&
grep -Eq 'static[[:space:]]+int[[:space:]]+const[[:space:]]+patch_version[[:space:]]*=[[:space:]]*2;' "${websocketpp_version_header}" ||
    fail "websocketpp 版本不是固定的 ${IM_EXPECTED_WEBSOCKETPP_VERSION}。"
echo "[信息] cpp-httplib=${IM_EXPECTED_HTTPLIB_VERSION}，websocketpp=${IM_EXPECTED_WEBSOCKETPP_VERSION}"

redis_server_version="$(redis-server --version | awk '{
    for (field_index = 1; field_index <= NF; ++field_index) {
        if ($field_index ~ /^v=/) {
            sub(/^v=/, "", $field_index)
            print $field_index
            exit
        }
    }
}')"
[[ "${redis_server_version}" == "${IM_EXPECTED_REDIS_VERSION}" ]] ||
    fail "Redis Server=${redis_server_version:-未知}，课程固定版本应为 ${IM_EXPECTED_REDIS_VERSION}。"
redis_cli_version="$(redis-cli --version | awk '{print $2}')"
[[ "${redis_cli_version}" == "${IM_EXPECTED_REDIS_VERSION}" ]] ||
    fail "redis-cli=${redis_cli_version:-未知}，课程固定版本应为 ${IM_EXPECTED_REDIS_VERSION}。"

hiredis_version="$(pkg-config --modversion hiredis 2>/dev/null || true)"
[[ "${hiredis_version}" == "${IM_EXPECTED_HIREDIS_VERSION}" ]] ||
    fail "hiredis=${hiredis_version:-未知}，项目固定版本应为 ${IM_EXPECTED_HIREDIS_VERSION}。"

redis_plus_plus_version_header="${IM_REDIS_DEPENDENCY_ROOT}/include/sw/redis++/version.h"
[[ -f "${redis_plus_plus_version_header}" ]] ||
    fail "未找到 redis-plus-plus 版本头文件：${redis_plus_plus_version_header}"
redis_plus_plus_version="$(awk '
    $3 == "VERSION_MAJOR" {gsub(/;/, "", $5); major = $5}
    $3 == "VERSION_MINOR" {gsub(/;/, "", $5); minor = $5}
    $3 == "VERSION_PATCH" {gsub(/;/, "", $5); patch = $5}
    END {
        if (major != "" && minor != "" && patch != "") {
            print major "." minor "." patch
        }
    }
' "${redis_plus_plus_version_header}")"
[[ "${redis_plus_plus_version}" == "${IM_EXPECTED_REDIS_PLUS_PLUS_VERSION}" ]] ||
    fail "redis-plus-plus=${redis_plus_plus_version:-未知}，项目固定版本应为 ${IM_EXPECTED_REDIS_PLUS_PLUS_VERSION}。"
redis_runtime_library_path="${IM_REDIS_DEPENDENCY_ROOT}/lib:${IM_REDIS_DEPENDENCY_ROOT}/lib64"
if [[ -n "${LD_LIBRARY_PATH:-}" ]]; then
    redis_runtime_library_path="${redis_runtime_library_path}:${LD_LIBRARY_PATH}"
fi
export LD_LIBRARY_PATH="${redis_runtime_library_path}"

redis_plus_plus_library=""
for candidate in \
    "${IM_REDIS_DEPENDENCY_ROOT}/lib/libredis++.so" \
    "${IM_REDIS_DEPENDENCY_ROOT}/lib64/libredis++.so"; do
    [[ -e "${candidate}" ]] && redis_plus_plus_library="${candidate}" && break
done
[[ -e "${redis_plus_plus_library}" ]] ||
    fail "未在 ${IM_REDIS_DEPENDENCY_ROOT}/lib 或 lib64 找到 redis-plus-plus 共享库。"
redis_plus_plus_library_target="$(readlink -f "${redis_plus_plus_library}")"
[[ "${redis_plus_plus_library_target}" == *"/libredis++.so.${IM_EXPECTED_REDIS_PLUS_PLUS_VERSION}" ]] ||
    fail "libredis++.so 实际指向 ${redis_plus_plus_library_target:-未知}，预期版本为 ${IM_EXPECTED_REDIS_PLUS_PLUS_VERSION}。"
redis_plus_plus_ldd="$(ldd "${redis_plus_plus_library}" 2>&1)" ||
    fail "无法解析 redis-plus-plus 共享库依赖。"
grep -q 'not found' <<<"${redis_plus_plus_ldd}" &&
    fail "redis-plus-plus 存在未找到的动态库依赖。"
linked_hiredis="$(awk '/libhiredis\.so/ {print $3; exit}' <<<"${redis_plus_plus_ldd}")"
[[ -n "${linked_hiredis}" && -e "${linked_hiredis}" ]] ||
    fail "redis-plus-plus 未链接到可用的 hiredis 共享库。"
expected_hiredis_dir="$(readlink -f "$(pkg-config --variable=libdir hiredis)")"
linked_hiredis_dir="$(dirname "$(readlink -f "${linked_hiredis}")")"
[[ "${linked_hiredis_dir}" == "${expected_hiredis_dir}" ||
   "${linked_hiredis_dir}" == "${expected_hiredis_dir%/}/"* ]] ||
    fail "redis-plus-plus 链接的 hiredis 位于 ${linked_hiredis_dir}，但 pkg-config 选中 ${expected_hiredis_dir}。"
echo "[信息] Redis Server/CLI=${redis_server_version}，hiredis=${hiredis_version}，redis-plus-plus=${redis_plus_plus_version}"

[[ "$(systemctl is-active rabbitmq-server 2>/dev/null || true)" == "active" ]] ||
    fail "rabbitmq-server 未运行，请先启动课程 RabbitMQ 服务。"
rabbitmq_version="$(rabbitmqctl version 2>/dev/null | tail -n 1 || true)"
if [[ -z "${rabbitmq_version}" ]]; then
    rabbitmq_package_version="$(dpkg-query -W -f='${Version}' rabbitmq-server 2>/dev/null || true)"
    rabbitmq_package_version="${rabbitmq_package_version#*:}"
    rabbitmq_version="${rabbitmq_package_version%%-*}"
fi
if [[ -z "${rabbitmq_version}" ]] && command -v sudo >/dev/null 2>&1; then
    rabbitmq_version="$(sudo -n rabbitmqctl version 2>/dev/null | tail -n 1 || true)"
fi
[[ -n "${rabbitmq_version}" ]] ||
    fail "无法读取 RabbitMQ 版本；RabbitMQ 4.x 管理命令需要权限，请先单独执行 sudo -v 后重试。"
[[ "${rabbitmq_version}" == "${IM_EXPECTED_RABBITMQ_VERSION}" ]] ||
    fail "RabbitMQ=${rabbitmq_version}，当前 Ubuntu 验收环境固定版本应为 ${IM_EXPECTED_RABBITMQ_VERSION}（课程参考版本为 3.9.13）。"
amqp_cpp_version="$(pkg-config --modversion amqpcpp 2>/dev/null || true)"
[[ "${amqp_cpp_version}" == "${IM_EXPECTED_AMQP_CPP_VERSION}" ]] ||
    fail "AMQP-CPP=${amqp_cpp_version:-未知}，当前 Ubuntu 验收环境固定版本应为 ${IM_EXPECTED_AMQP_CPP_VERSION}；请检查 ${IM_RABBITMQ_DEPENDENCY_ROOT}/lib/pkgconfig/amqpcpp.pc。"
[[ -f "${IM_RABBITMQ_DEPENDENCY_ROOT}/include/amqpcpp.h" ]] ||
    fail "未在 ${IM_RABBITMQ_DEPENDENCY_ROOT}/include 找到 amqpcpp.h。"
rabbitmq_cpp_library=""
for candidate in \
    "${IM_RABBITMQ_DEPENDENCY_ROOT}/lib/libamqpcpp.so" \
    "${IM_RABBITMQ_DEPENDENCY_ROOT}/lib64/libamqpcpp.so"; do
    [[ -e "${candidate}" ]] && rabbitmq_cpp_library="${candidate}" && break
done
[[ -e "${rabbitmq_cpp_library}" ]] ||
    fail "未在 ${IM_RABBITMQ_DEPENDENCY_ROOT}/lib 或 lib64 找到 AMQP-CPP 共享库。"
rabbitmq_cpp_ldd="$(ldd "${rabbitmq_cpp_library}" 2>&1)" ||
    fail "无法解析 AMQP-CPP 共享库依赖。"
grep -q 'not found' <<<"${rabbitmq_cpp_ldd}" &&
    fail "AMQP-CPP 存在未找到的动态库依赖。"
rabbitmq_runtime_library_path="${IM_RABBITMQ_DEPENDENCY_ROOT}/lib:${IM_RABBITMQ_DEPENDENCY_ROOT}/lib64"
export LD_LIBRARY_PATH="${rabbitmq_runtime_library_path}:${LD_LIBRARY_PATH}"
echo "[信息] RabbitMQ=${rabbitmq_version}，AMQP-CPP=${amqp_cpp_version}"

etcd_port_open() {
    (exec 3<>"/dev/tcp/127.0.0.1/${IM_ETCD_PORT}") 2>/dev/null
} # etcd_port_open：探测本地 Etcd 端口是否可连接

redis_port_open() {
    (exec 4<>"/dev/tcp/${IM_REDIS_TEST_HOST}/${IM_REDIS_TEST_PORT}") 2>/dev/null
} # redis_port_open：探测临时 Redis 测试端口是否已被占用

started_etcd=""
started_redis=""
redis_temp_dir=""

cleanup_dependencies() {
    if [ -n "${started_redis}" ]; then
        kill "${started_redis}" 2>/dev/null || true
        wait "${started_redis}" 2>/dev/null || true
    fi
    if [[ "${redis_temp_dir}" == /tmp/im-redis-verify.* ]]; then
        rm -rf -- "${redis_temp_dir}" || true
    fi
    if [ -n "${started_etcd}" ]; then
        kill "${started_etcd}" 2>/dev/null || true
        wait "${started_etcd}" 2>/dev/null || true
    fi
} # cleanup_dependencies：精确停止脚本启动的 Redis 与 Etcd 并删除临时 Redis 目录
trap cleanup_dependencies EXIT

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

redis_port_open &&
    fail "临时 Redis 端口 ${IM_REDIS_TEST_PORT} 已被占用；请设置其他 IM_REDIS_TEST_PORT，脚本不会复用或停止未知实例。"
redis_temp_dir="$(mktemp -d /tmp/im-redis-verify.XXXXXX)"
unset REDISCLI_AUTH || true
redis-server \
    --bind "${IM_REDIS_TEST_HOST}" \
    --protected-mode yes \
    --port "${IM_REDIS_TEST_PORT}" \
    --dir "${redis_temp_dir}" \
    --save "" \
    --appendonly no \
    --maxmemory 64mb \
    --maxmemory-policy noeviction \
    >"${redis_temp_dir}/redis.log" 2>&1 &
started_redis=$!
for _ in $(seq 1 50); do
    [[ "$(redis-cli -h "${IM_REDIS_TEST_HOST}" -p "${IM_REDIS_TEST_PORT}" ping 2>/dev/null || true)" == "PONG" ]] && break
    sleep 0.2
done
if [[ "$(redis-cli -h "${IM_REDIS_TEST_HOST}" -p "${IM_REDIS_TEST_PORT}" ping 2>/dev/null || true)" != "PONG" ]]; then
    tail -n 50 "${redis_temp_dir}/redis.log" >&2 || true
    fail "临时 Redis 启动失败。"
fi

export IM_REDIS_HOST="${IM_REDIS_TEST_HOST}"
export IM_REDIS_PORT="${IM_REDIS_TEST_PORT}"
export IM_REDIS_DB="${IM_REDIS_TEST_DB}"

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
    -DIM_ENABLE_REDIS=ON \
    -DIM_ENABLE_RABBITMQ=ON \
    -DIM_ENABLE_GATEWAY=ON \
    -DIM_ES_ROOT="${IM_ES_DEPENDENCY_ROOT}" \
    -DIM_REDIS_ROOT="${IM_REDIS_DEPENDENCY_ROOT}" \
    -DIM_RABBITMQ_ROOT="${IM_RABBITMQ_DEPENDENCY_ROOT}" \
    -DIM_HTTP_ROOT="${IM_HTTP_DEPENDENCY_ROOT}" \
    -DIM_WEBSOCKETPP_ROOT="${IM_WEBSOCKETPP_DEPENDENCY_ROOT}" \
    -DIM_BRPC_ROOT="${IM_BRPC_ROOT}"

cmake --build "${IM_BUILD_DIR}" --parallel "${IM_BUILD_JOBS}"
all_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N |
    awk '/Total Tests:/ {print $3}')"
redis_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L redis |
    awk '/Total Tests:/ {print $3}')"
brpc_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L brpc |
    awk '/Total Tests:/ {print $3}')"
odb_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L odb |
    awk '/Total Tests:/ {print $3}')"
rabbitmq_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L rabbitmq |
    awk '/Total Tests:/ {print $3}')"
es_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L es |
    awk '/Total Tests:/ {print $3}')"
transmit_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N \
    -R '^(MessageTransmitRpcTest\.|OdbMysqlTest\.ChatSessionMember|RabbitMessagePublisherIntegrationTest\.)' |
    awk '/Total Tests:/ {print $3}')"
message_storage_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N \
    -R '^(MessagePersistenceHandlerTest\.|MessageStorageRpcTest\.|MessageStorageAdapterIntegrationTest\.|OdbMessageTest\.|OdbMessageMysqlTest\.|EsMessageIndexJsonTest\.|EsMessageIndexIntegrationTest\.|RabbitMessageConsumerIntegrationTest\.)' |
    awk '/Total Tests:/ {print $3}')"
friend_service_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N \
    -R '^(FriendRpcTest\.|FriendProductionAdapterTest\.|OdbFriendMysqlTest\.|EsUserIndexIntegrationTest\.TypedSearchDistinguishesMissingIndexAndEmptyResult$|EsUserIndexTypedSearchTest\.)' |
    awk '/Total Tests:/ {print $3}')"
gateway_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N -L gateway |
    awk '/Total Tests:/ {print $3}')"
registration_test_count="$(ctest --test-dir "${IM_BUILD_DIR}" -N \
    -R '^(DevelopmentPhoneCodeTest\.|PasswordHasherTest\.|UserRegistrationRpcTest\.|UserLoginRpcTest\.|UserProfileRpcTest\.|UserAvatarRpcTest\.|PhoneCodeRpcTest\.|PhoneRegistrationRpcTest\.|PhoneLoginRpcTest\.|PhoneRebindRpcTest\.|UserRegistrationMysqlTest\.|UserAvatarFileAdapterTest\.|UserAvatarFileIntegrationTest\.)' |
    awk '/Total Tests:/ {print $3}')"
[[ "${all_test_count}" == "241" ]] ||
    fail "CTest 注册数量=${all_test_count:-未知}，预期 241。"
[[ "${redis_test_count}" == "9" ]] ||
    fail "Redis 测试数量=${redis_test_count:-未知}，预期 9。"
[[ "${brpc_test_count}" == "105" ]] ||
    fail "brpc 测试数量=${brpc_test_count:-未知}，预期 105。"
[[ "${odb_test_count}" == "13" ]] ||
    fail "ODB/MySQL 测试数量=${odb_test_count:-未知}，预期 13。"
[[ "${rabbitmq_test_count}" == "3" ]] ||
    fail "RabbitMQ 测试数量=${rabbitmq_test_count:-未知}，预期 3。"
[[ "${es_test_count}" == "9" ]] ||
    fail "Elasticsearch 测试数量=${es_test_count:-未知}，预期 9。"
[[ "${transmit_test_count}" == "9" ]] ||
    fail "消息转发闭环测试数量=${transmit_test_count:-未知}，预期 9。"
[[ "${message_storage_test_count}" == "19" ]] ||
    fail "消息存储 1B + 2B 闭环测试数量=${message_storage_test_count:-未知}，预期 19。"
[[ "${friend_service_test_count}" == "24" ]] ||
    fail "好友服务 1B + 2B 闭环测试数量=${friend_service_test_count:-未知}，预期 24。"
[[ "${gateway_test_count}" == "21" ]] ||
    fail "网关 1A + 2A 闭环测试数量=${gateway_test_count:-未知}，预期 21。"
[[ "${registration_test_count}" == "49" ]] ||
    fail "真实注册、登录、资料、头像、手机号、索引同步与密码安全测试数量=${registration_test_count:-未知}，预期 49。"
ctest --test-dir "${IM_BUILD_DIR}" --output-on-failure

echo "[通过] 项目 CMake 已接入 brpc ${IM_BRPC_VERSION}、Etcd、ODB/MySQL、Elasticsearch、Redis、RabbitMQ/AMQP-CPP、cpp-httplib 与 websocketpp；CTest 241/241 覆盖用户服务开发配置、消息转发、消息存储、好友服务及网关 1A + 2A。"
