#!/bin/bash
set -euo pipefail
app_dir=$(cd "$(dirname "$0")" && pwd)
tc=/opt/nordic/ncs/toolchains/ccc010f809
export PATH="$tc/bin:$tc/opt/bin:$PATH"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr/gnu
export ZEPHYR_SDK_INSTALL_DIR="$tc/opt/zephyr-sdk"
export ZEPHYR_BASE=/opt/nordic/ncs/v3.4.0/zephyr
cd /opt/nordic/ncs/v3.4.0
west build -p always -b xiao_ble/nrf52840 "$app_dir" -d "$app_dir/build"
