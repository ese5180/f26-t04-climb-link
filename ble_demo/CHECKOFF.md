# Wireless & FOTA checkoff

Current demo: two XIAO nRF52840 Sense boards communicate over BLE. BELAYER runs confirmed firmware **1.0.3** with MCUboot and BLE FOTA. CLIMBER currently runs the wireless application without FOTA.

双板 BLE 业务正常；BELAYER 已完成 1.0.3 签名 FOTA，CLIMBER 的 FOTA 留待最终提交。

## Demo

1. Power both boards. Use `/status` to identify CLIMBER and BELAYER and check the business link.
2. Demonstrate `1`–`5` (TAKE, SLACK, STOP, LOWER, SAFE), text, receipts, and reconnection. A receipt is a device acknowledgement, not a human acknowledgement.
3. Disconnect the phone from any previous session, then unplug CLIMBER before the BLE update demo. BELAYER stays powered. Record `/version` and `/diag`.
4. Connect the phone to BELAYER. Import a valid, team-signed candidate and select **Test Only** to demonstrate the manual decision point. A valid 1.0.4 test candidate is available outside the repo; its board installation is not yet verified.
5. After the update, check the actual version and unconfirmed status. Reset without confirming to demonstrate rollback. Alternatively, repeat the update, test functions, use `/confirm`, and reset to demonstrate retention.
6. Disconnect the phone and reconnect CLIMBER. Demonstrate wireless commands after the update.

Do not reinstall an identical already-confirmed image to demonstrate a fresh trial. Test & Confirm automatically confirms after the upgrade app reconnects; it does not leave a manual functional-test window.

先展示双板通信，再断开 CLIMBER，用手机更新 BELAYER；选择 Test Only 展示手动确认或 Reset 回退，最后恢复双板业务。

## Boot process / 启动流程

```mermaid
flowchart TD
    A[Reset] --> B[Retained factory boot chain]
    B --> C[MCUboot at 0x27000]
    C --> D[Process pending update or unconfirmed-trial rollback]
    D --> E[Verify selected application]
    E --> F[Start signed application]
    F --> G{Unconfirmed trial?}
    G -->|No| H[Keep version after reset]
    G -->|Yes| I{Confirmed before next reset?}
    I -->|Yes| H
    I -->|No| J[Revert at next reset]
```

**原厂启动链 → 二级 MCUboot → 签名应用**
应用负责下载，MCUboot 负责启动时验证与切换；保留原厂 USB 入口


| Required explanation | Our implementation |
|---|---|
| Bootloader size | MCUboot linker FLASH usage **39,120 bytes**, RAM **19,328 bytes**; reserved partition **64 KiB**. These figures exclude the retained factory boot chain. |
| Application size | Version 1.0.3 linker FLASH usage **248,760 bytes**, RAM **62,788 bytes**. Application slot reserves **512 KiB**, including image metadata/trailer space. Figures are from the 1.0.3 build log, not UF2 file size. |
| Who downloads? | The running Zephyr application receives the image through MCUmgr. MCUboot validates and switches images during boot. |
| Wireless protocol | BLE SMP/MCUmgr. BLE already exists on both XIAO boards and supports phone-based updates without a separate gateway. |
| Download location | External QSPI `p25q16h`, secondary slot offset **0**, size **0x80000 / 512 KiB**. Internal primary slot starts at **0x37000**. Scratch: **0xB7000**, 4 KiB. Settings: **0xB8000**, 32 KiB. |
| Signature | ECDSA-P256 with a team-generated private key kept outside the repo. MCUboot trusts the corresponding public key. The private key is not shipped in the update. |

中文摘要：MCUboot 实际占用约 39 KB，应用约 249 KB；表中为准确字节数。候选固件通过 BLE 下载到外部 Flash 的 512 KiB 更新槽，私钥不随固件发送。

## Failure handling / 失败处理

- **Wrong signature:** the candidate cannot pass verification against the trusted key. Offline rejection was checked. In the phone test, the app reported Success but the board remained on 1.0.3; the exact rejection stage was not captured. Do not claim a captured MCUboot rejection log.
- **Corrupted download:** integrity/signature validation prevents a changed candidate from booting. A deliberately corrupted file was rejected offline; no separate hardware test was performed.
- **Interrupted download:** reception uses the external secondary slot, leaving the current application intact. An incomplete upload should not be scheduled for boot. No separate hardware interruption test was performed.
- **Valid signature but faulty code:** signing does not prove functional correctness. An unconfirmed trial can revert on the next reset. Trial rollback and manual confirmation/retention were demonstrated. No intentional crash or watchdog-driven recovery was tested.
- **Confirmation:** `/confirm` retains the currently running application; it does not validate its business behavior. Test Only leaves confirmation to us. Test & Confirm lets the phone upgrade flow confirm after reconnecting. Confirm Only schedules a permanent upgrade before its first boot.

The retained factory USB bootloader permits physical reflashing outside the MCUboot update policy. This design demonstrates signed BLE updates, not a fully locked physical root of trust. UART bootloader serial recovery extra credit is not implemented.

中文摘要：错误签名或损坏内容不能通过验证；中断下载保留当前运行槽。合法签名不保证没有 bug，因此使用试运行与确认机制。`/confirm` 保留当前版本，Test & Confirm 则由手机重连后自动执行确认。

## Evidence / 验证记录

- Baseline automated wireless test: [wireless_current_both_boards.log](validation/wireless_current_both_boards.log).
- Trial and rollback: [trial log](validation/ble_fota_test_only_serial.log), [rollback log](validation/ble_fota_rollback_serial.log).
- Latest results and test scope: [FOTA validation summary](validation/FOTA.md). Post-update business operation was confirmed by the user, not by a new automated test run.

中文摘要：升级、未确认回退、确认后保留及升级后业务均有实测记录；错误签名测试记录实际现象，不声称捕获了启动程序拒绝日志。损坏文件和下载中断未单独做板上测试。

Team pull/build/flash has been confirmed by the team. GitHub and Gradescope submission are managed separately by the team; Manual 3.5.6 requires submission before requesting checkoff.

Build/install details: [FOTA usage](fota/README.md), [initial USB setup](fota/USB_INSTALL.md). Exercises are preparation and are not submitted for grading; completion of every exercise is not claimed here.
