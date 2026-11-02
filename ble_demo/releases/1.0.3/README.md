# BELAYER firmware 1.0.3

Prebuilt files for **XIAO nRF52840 Sense / BELAYER**. No private key is needed to install these files. Do not use them for the CLIMBER role.

| File | Use |
|---|---|
| `BELAYER-1.0.3-usb-install.uf2` | First installation: relocated MCUboot + signed application. Copy to the target's factory UF2 drive. |
| `BELAYER-1.0.3-signed.bin` | BLE update: select this file in the phone's MCUmgr update app. Requires the matching MCUboot layout/key already installed. |
| `climblink-public.pem` | Public verification key; cannot sign firmware. |
| `SHA256.json` | File checksums. |

## Installation

1. For first installation, connect only the target BELAYER. Double-press RESET and check `INFO_UF2.TXT` identifies the expected XIAO factory layout (tested baseline: UF2 0.6.1 / S140 7.3.0).
2. Copy the UF2 to that drive. After restart, use `/version` and `/diag` in the serial console and check wireless operation. See [installation details](../../fota/README.md#首次-usb-安装-mcuboot).
3. For subsequent BLE updates, disconnect CLIMBER, connect the phone to BELAYER, and upload the signed BIN. Use a different candidate image to demonstrate a fresh trial; reinstalling the same confirmed image is not a rollback demonstration.

## Verification and scope

The BIN is the preserved 1.0.3 demo artifact. The UF2 was packaged from the rebuilt 1.0.3 application and MCUboot; its application header/payload matches the demo BIN. Both signed application artifacts passed verification using the supplied public key. UF2 address/vector checks passed; this newly packaged UF2 itself has not been flashed to hardware. The same installation layout was previously demonstrated with 1.0.0.

The build uses NCS 3.4.0, MCUboot at `0x27000`, internal application slot at `0x37000`, and an external 512 KiB update slot. Factory USB reflashing remains available.

## Building your own update

Ordinary Wireless builds need no signing key. To build FOTA accepted by this MCUboot, ask the team key custodian to sign your build or share the existing private key through a restricted, encrypted channel. Keep that private key outside the repository and pass its local path to `build.ps1 -SigningKey`. The public PEM here cannot replace it. Do not generate a different key unless you deliberately plan to reinstall the corresponding MCUboot.

中文：队友可直接使用 UF2 首次安装、BIN 做 BLE 更新，无需私钥。公钥仅用于验证；自行构建可被现有板子接受的更新时，才需要团队原私钥或由保管人签名。此发布包只适用于 BELAYER。
