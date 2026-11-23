#!/bin/bash
set -euo pipefail
role=${1:-}
case "$role" in central|peripheral) ;; *) echo "Usage: $0 central|peripheral"; exit 2;; esac
app_dir=$(cd "$(dirname "$0")" && pwd)
sdk_dir=${NCS_SDK_DIR:-/opt/nordic/ncs/v3.4.0}
# Use an explicit matching bundle, or inherit an activated NCS terminal.
if [ -n "${NCS_TOOLCHAIN_DIR:-}" ]; then
    export PATH="$NCS_TOOLCHAIN_DIR/bin:$NCS_TOOLCHAIN_DIR/opt/bin:$PATH"
    export ZEPHYR_TOOLCHAIN_VARIANT=zephyr/gnu
    export ZEPHYR_SDK_INSTALL_DIR="$NCS_TOOLCHAIN_DIR/opt/zephyr-sdk"
fi
# Do not silently compile different SDK patch versions across teammates.
python3 - "$sdk_dir/nrf/VERSION" <<'PY'
import pathlib, re, sys
version = pathlib.Path(sys.argv[1]).read_text()
for key, expected in (("VERSION_MAJOR", "3"), ("VERSION_MINOR", "4"), ("PATCHLEVEL", "0")):
    if not re.search(rf"^{key}\s*=\s*{expected}\s*$", version, re.M):
        sys.exit("Team baseline is NCS 3.4.0; select the matching SDK.")
PY
export ZEPHYR_BASE="$sdk_dir/zephyr"
cd "$sdk_dir"
cmake_args=(-DEXTRA_CONF_FILE="$role.conf")
if [ "$role" = peripheral ]; then
    cmake_args+=(-DEXTRA_DTC_OVERLAY_FILE="$app_dir/belayer/feedback.overlay")
fi
west build --sysbuild -p always -b xiao_ble/nrf52840 "$app_dir" -d "$app_dir/build_$role" -- "${cmake_args[@]}"
