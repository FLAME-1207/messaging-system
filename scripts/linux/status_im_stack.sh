#!/usr/bin/env bash

set -Eeuo pipefail

readonly IM_STACK_WRAPPER_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "${IM_STACK_WRAPPER_DIR}/im_stack.sh" status "$@"
