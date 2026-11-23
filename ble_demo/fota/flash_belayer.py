"""Install a signed BELAYER build over the factory XIAO USB bootloader."""

import argparse
import os
import re
import struct
import time
from pathlib import Path

import serial

from package_usb import package


BELAYER_STATUS = r"STATUS role=peripheral .*self=BELAYER partner=CLIMBER"


def query_console(console, commands):
    time.sleep(0.2)
    console.reset_input_buffer()
    reply = bytearray()
    # CDC may miss the first request as the application port opens.
    for _ in range(3):
        console.write(commands.encode("ascii"))
        deadline = time.monotonic() + 0.7
        while time.monotonic() < deadline:
            reply.extend(console.read(console.in_waiting or 1))
        if b"Firmware version:" in reply:
            break
    return reply.decode("utf-8", errors="replace")


def xiao_volumes():
    volumes = {}
    for drive in os.listdrives():
        root = Path(drive)
        try:
            info = (root / "INFO_UF2.TXT").read_text(encoding="ascii")
        except OSError:
            continue
        if re.search(r"Board-ID: Seeed_XIAO_nRF52840\b|Board-ID: Seeed_XIAO_nRF52840_Sense\b", info):
            volumes[root] = info
    return volumes


def flash(args):
    build = args.build.resolve()
    app = build / "ble_demo" / "zephyr"
    config = set((app / ".config").read_text(encoding="utf-8").splitlines())
    required = {'CONFIG_DEMO_DEVICE_ID="BELAYER"', 'CONFIG_DEMO_PARTNER_ID="CLIMBER"',
                "CONFIG_BOOTLOADER_MCUBOOT=y", "CONFIG_CLIMBLINK_FOTA=y"}
    if not required <= config or "CONFIG_DEMO_CENTRAL=y" in config:
        raise ValueError("Select a signed BELAYER FOTA build directory.")
    header = (app / "zephyr.signed.bin").read_bytes()
    major, minor, revision = struct.unpack_from("<BBH", header, 20)
    version = f"{major}.{minor}.{revision}"
    package(build)
    image = (build / "usb_install.uf2").read_bytes()

    if not args.manual:
        if xiao_volumes():
            raise ValueError("Disconnect other XIAO bootloader volumes before using software entry.")
        with serial.Serial(args.port, 115200, timeout=0.1, write_timeout=1) as console:
            reply = query_console(console, "/status\n/bootloader status\n/version\n")
            if not re.search(BELAYER_STATUS, reply) or "BOOTLOADER role=BELAYER layout=fota uf2=1" not in reply:
                raise ValueError("No compatible BELAYER console found. For first install use --manual and double-press RESET on BELAYER.")
            current_version = re.search(r"Firmware version: (\d+\.\d+\.\d+)", reply)
            if not current_version:
                raise ValueError("Couldn't read the running BELAYER firmware version.")
            if current_version[1] == version:
                raise ValueError("Use a new image version so the installed build can be verified.")
            console.write(b"/bootloader\n")
            console.flush()
    else:
        print("Waiting for the BELAYER UF2 volume. Double-press RESET on BELAYER only.", flush=True)

    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        volumes = xiao_volumes()
        if len(volumes) > 1:
            raise ValueError("Multiple XIAO bootloader volumes found.")
        if volumes:
            root, info = next(iter(volumes.items()))
            if "UF2 Bootloader 0.6.1" not in info or "S140 version 7.3.0" not in info:
                raise ValueError("The UF2 bootloader or SoftDevice differs from the BELAYER FOTA layout.")
            break
        time.sleep(0.25)
    else:
        raise TimeoutError("No XIAO UF2 volume appeared. Nothing was written.")

    try:
        (root / "BELAYER-usb-install.uf2").write_bytes(image)
    except OSError as error:
        print(f"UF2 write reported {error}. Checking the running firmware.", flush=True)

    port = args.verify_port or args.port
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        if root in xiao_volumes():
            time.sleep(0.25)
            continue
        try:
            with serial.Serial(port, 115200, timeout=0.1, write_timeout=1) as console:
                reply = query_console(console, "/status\n/version\n/diag\n")
        except serial.SerialException:
            time.sleep(0.25)
            continue
        if (re.search(BELAYER_STATUS, reply)
                and re.search(rf"Firmware version: {re.escape(version)}\s", reply)
                and re.search(r"Update slot capacity: 512 KiB", reply)):
            print(f"BELAYER {version} verified on {port}, with its BLE FOTA update slot.")
            return
    raise TimeoutError(f"Install unconfirmed. Check the firmware and serial port (expected BELAYER {version} on {port}).")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="BELAYER FOTA build directory")
    parser.add_argument("--port", required=True, help="BELAYER application port, e.g. COM13")
    parser.add_argument("--verify-port", help="Application port after flashing, if different")
    parser.add_argument("--manual", action="store_true", help="Wait for manual UF2 entry on the first installation")
    args = parser.parse_args()
    if os.name != "nt" or not hasattr(os, "listdrives"):
        parser.error("This helper requires Windows and Python 3.12 or later.")
    try:
        flash(args)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"{error}\n")
