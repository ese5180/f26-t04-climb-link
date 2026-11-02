"""Create labelled BLE failure-test images without altering the installed device.

Run using the Nordic Python environment. The alternate signing key is kept outside
the repository. All test files are delivered separately from normal firmware.
"""
import argparse
from pathlib import Path
import subprocess
import sys
import hashlib
import json
import re


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--sdk', type=Path, required=True)
    p.add_argument('--key', type=Path, required=True)
    p.add_argument('--test-key', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--version', required=True, help='Dedicated test version, e.g. 1.0.4')
    a = p.parse_args()
    if not re.fullmatch(r'\d+\.\d+\.\d+', a.version):
        p.error('--version must be major.minor.patch')
    repo = Path(__file__).resolve().parents[2]
    for key in (a.key, a.test_key):
        if key.resolve().is_relative_to(repo):
            p.error('Private keys must be outside the repository')
    if a.key.resolve() == a.test_key.resolve():
        p.error('The wrong-signature test must use a DIFFERENT key')
    imgtool = a.sdk / 'bootloader/mcuboot/scripts/imgtool.py'
    def run(*args, success=True):
        result = subprocess.run([sys.executable, str(imgtool), *map(str,args)],
                                capture_output=True, text=True)
        if (result.returncode == 0) != success:
            raise RuntimeError(result.stdout + result.stderr)
        return result.stdout.strip()
    a.output.mkdir(parents=True, exist_ok=True)
    if not a.test_key.exists():
        a.test_key.parent.mkdir(parents=True, exist_ok=True)
        run('keygen', '-k', a.test_key, '-t', 'ecdsa-p256')
    source = a.build / 'ble_demo/zephyr/zephyr.bin'
    valid = a.output / f'01-VALID-{a.version}-interruption-test.bin'
    wrong = a.output / f'02-INVALID-wrong-key-{a.version}.bin'
    corrupt = a.output / f'03-INVALID-corrupt-{a.version}.bin'
    for key, output in ((a.key, valid), (a.test_key, wrong)):
        run('sign', '--version', a.version, '--header-size', '0x200',
            '--slot-size', '524288', '--align', '4', '--key', key, source, output)
    # Alter the signed application body, preserving the parsable image header.
    data = bytearray(valid.read_bytes())
    data[0x240] ^= 0x01
    corrupt.write_bytes(data)
    run('verify', '-k', a.key, valid)
    run('verify', '-k', a.test_key, wrong)
    run('verify', '-k', a.key, wrong, success=False)
    run('verify', '-k', a.key, corrupt, success=False)
    report = {'offline_checks': 'PASS; valid accepted, wrong-key and corruption rejected',
              'hardware_checks': 'PENDING',
              'files': {f.name: hashlib.sha256(f.read_bytes()).hexdigest()
                        for f in (valid, wrong, corrupt)}}
    (a.output / 'manifest.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
