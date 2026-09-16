#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_LIBRARY_TEST_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=build_im_runtime_image.sh
source "${IM_LIBRARY_TEST_DIR}/build_im_runtime_image.sh"

main() {
    local fixture_root
    fixture_root="$(mktemp -d /tmp/im-runtime-lib-test.XXXXXX)"
    cleanup() {
        if [[ "${fixture_root}" == /tmp/im-runtime-lib-test.* && -d "${fixture_root}" ]]; then
            rm -rf -- "${fixture_root}"
        fi
    } # cleanup：只清理本次动态库别名测试创建的临时目录
    trap cleanup EXIT

    mkdir -p "${fixture_root}/first" "${fixture_root}/second" \
        "${fixture_root}/third" "${fixture_root}/output"
    printf 'original\n' >"${fixture_root}/first/libexample.so.1.2.3"
    ln -s libexample.so.1.2.3 "${fixture_root}/first/libexample.so.1"

    copy_library "${fixture_root}/first/libexample.so.1" "${fixture_root}/output"
    [[ -f "${fixture_root}/output/libexample.so.1.2.3" ]] || fail "动态库真实文件未复制。"
    [[ -L "${fixture_root}/output/libexample.so.1" ]] || fail "动态库 SONAME 别名未复制。"
    [[ "$(readlink "${fixture_root}/output/libexample.so.1")" == libexample.so.1.2.3 ]] ||
        fail "动态库 SONAME 别名未指向真实文件。"
    copy_library "${fixture_root}/first/libexample.so.1" "${fixture_root}/output"
    echo "[通过] SONAME 别名和重复复制"

    printf 'different\n' >"${fixture_root}/second/libexample.so.1.2.3"
    ln -s libexample.so.1.2.3 "${fixture_root}/second/libexample.so.1"
    if (copy_library "${fixture_root}/second/libexample.so.1" "${fixture_root}/output") >/dev/null 2>&1; then
        fail "同名不同内容的动态库意外通过。"
    fi
    echo "[通过] 拒绝同名不同内容"

    printf 'alternate\n' >"${fixture_root}/third/libexample.so.1.4.0"
    ln -s libexample.so.1.4.0 "${fixture_root}/third/libexample.so.1"
    if (copy_library "${fixture_root}/third/libexample.so.1" "${fixture_root}/output") >/dev/null 2>&1; then
        fail "同名别名指向不同目标意外通过。"
    fi
    echo "[通过] 拒绝别名指向冲突"

    cleanup
    trap - EXIT
} # main：验证动态库别名保留、幂等复制和两类冲突拒绝

main "$@"
