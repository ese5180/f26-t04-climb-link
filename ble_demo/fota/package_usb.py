"""Package ONLY the relocated MCUboot and signed app for factory USB installation.

Requires intelhex (included in the Nordic toolchain). Does not flash a device.
Reject address-zero/SWD builds and exclude UICR, preserving factory boot settings.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from intelhex import IntelHex

BOOT_START, APP_START, APP_END = 0x27000, 0x37000, 0xB7000
FAMILY = 0xADA52840


def read_region(path, start, end):
    source = IntelHex(str(path))
    data = {}
    for address in source.addresses():
        if 0x10001000 <= address < 0x10002000:
            # UICR reset-pin data from Zephyr must NOT change factory boot settings.
            continue
        if not start <= address < end:
            raise ValueError(f"{path.name}: forbidden address 0x{address:x}")
        data[address] = source[address]
    if start not in data:
        raise ValueError(f"{path.name}: missing image at 0x{start:x}")
    return data


def package(build):
    boot = read_region(build / 'mcuboot/zephyr/zephyr.hex', BOOT_START, APP_START)
    app = read_region(build / 'ble_demo/zephyr/zephyr.signed.hex', APP_START, APP_END)
    header = bytes(app[APP_START + i] for i in range(32))
    magic, _, header_size = struct.unpack_from('<IIH', header)
    if magic != 0x96F3B83D or header_size < 32:
        raise ValueError('Application is not an MCUboot signed image')
    # Catch a bootloader linked at the wrong address before creating a USB file.
    sp, reset = struct.unpack('<II', bytes(boot[BOOT_START+i] for i in range(8)))
    if not 0x20000000 < sp <= 0x20040000 or not (reset & 1 and BOOT_START <= (reset & ~1) < APP_START):
        raise ValueError('Invalid relocated MCUboot vector table')
    data = {**boot, **app}
    addresses = sorted({address & ~255 for address in data})
    blocks = []
    for index, address in enumerate(addresses):
        # Sparse HEX gaps become erased bytes only inside a permitted 256-byte block.
        payload = bytes(data.get(address+i, 255) for i in range(256))
        block_header = struct.pack('<8I', 0x0A324655, 0x9E5D5157, 0x2000,
                                   address, 256, index, len(addresses), FAMILY)
        blocks.append(block_header + payload + bytes(220) + struct.pack('<I', 0x0AB16F30))
    output = build / 'usb_install.uf2'
    output.write_bytes(b''.join(blocks))
    report = {'file': output.name, 'sha256': hashlib.sha256(output.read_bytes()).hexdigest(),
              'blocks': len(blocks), 'boot_start': hex(BOOT_START), 'app_start': hex(APP_START),
              'highest_written_address': hex(addresses[-1]+255),
              'factory_bootloader_and_uicr': 'not included', 'hardware_validated': False}
    output.with_suffix('.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    package(parser.parse_args().build.resolve())
