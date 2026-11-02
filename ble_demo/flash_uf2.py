#!/usr/bin/env python3
"""Copy a built UF2 to an explicitly selected XIAO bootloader volume."""
import argparse
import errno
import shutil
import os
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("role", choices=("central", "peripheral"))
parser.add_argument("volume", type=Path, help="XIAO bootloader volume, e.g. E:/ or /Volumes/XIAO-SENSE")
args = parser.parse_args()
volume = args.volume.resolve()
info = volume / "INFO_UF2.TXT"
valid_mount = (volume == Path(volume.anchor)) if os.name == "nt" else (volume.parent == Path("/Volumes"))
# Require a Windows volume root or a macOS mount, plus the board identity file.
# An arbitrary project directory must never be treated as a flashing target.
if not valid_mount or not info.is_file():
    parser.error("Choose a mounted UF2 bootloader volume with INFO_UF2.TXT")
identity = info.read_text()
if "XIAO" not in identity.upper() or "NRF52840" not in identity.upper():
    parser.error("Volume does not identify as an XIAO nRF52840")
source = Path(__file__).parent / f"build_{args.role}" / "ble_demo/zephyr/zephyr.uf2"
if not source.is_file():
    parser.error(f"Build first: ./build.sh {args.role}")
print(identity)
try:
    # Stream bytes instead of macOS fcopyfile on the synthetic UF2 filesystem.
    with source.open("rb") as src, (volume / f"{args.role}.uf2").open("wb") as dst:
        shutil.copyfileobj(src, dst, length=16384)
except OSError as exc:
    if exc.errno not in (errno.EIO, errno.ENXIO):
        raise
    print("USB reported an I/O error during transfer; UF2 bootloaders may reboot at this point.")
    print("Transfer status is unconfirmed: verify firmware role over serial and run smoke_test.py.")
else:
    print(f"Copied {args.role}; verify serial status and run smoke_test.py.")
