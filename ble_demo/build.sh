#!/bin/bash
set -euo pipefail
role=${1:-}
case "$role" in central|peripheral) ;; *) echo "Usage: $0 central|peripheral"; exit 2;; esac
app_dir=$(cd "$(dirname "$0")" && pwd)
sdk_dir=${NCS_SDK_DIR:-/opt/nordic/ncs/v3.4.1}
toolchain_dir=${NCS_TOOLCHAIN_DIR:-/opt/nordic/ncs/toolchains/97226bad62}
export PATH="$toolchain_dir/bin:$toolchain_dir/opt/bin:$PATH"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr/gnu
export ZEPHYR_SDK_INSTALL_DIR="$toolchain_dir/opt/zephyr-sdk"
export ZEPHYR_BASE="$sdk_dir/zephyr"
cd "$sdk_dir"
west build -p auto -b xiao_ble/nrf52840 "$app_dir" -d "$app_dir/build_$role" -- -DEXTRA_CONF_FILE="$role.conf"
