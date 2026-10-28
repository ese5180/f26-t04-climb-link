# Hardware validation — 2026-10-28

Two XIAO nRF52840 Sense boards, USB-powered, tested with nRF Connect SDK v3.4.1.

- Central: `/dev/cu.usbmodem101`, USB serial `BE086B1433A8BB39`.
- Peripheral: `/dev/cu.usbmodem1101`, USB serial `507BEA72820D742A`.
- Both roles built and flashed as UF2 applications at 0x27000.
- Both reported LINK READY.
- TAKE, SLACK and STOP passed in both directions, with application-level delivery receipts.
- UNKNOWN console input was rejected without transmission.
- Forced disconnect automatically recovered, including GATT discovery and notification subscription.
- STOP was delivered again after reconnection.
- smoke_test.py exited 0 and printed PASS. Raw console capture: hardware_test.log.

Observed application receipt latencies in this short run: 62–91 ms. These are a few local samples, not a range, reliability, or performance qualification. Sensor recognition, haptic feedback, human acknowledgement, authenticated pairing, OTA and outdoor range were not tested or implemented here.

macOS reported EIO when UF2 boards automatically rebooted during file transfer. Firmware identity and the successful end-to-end hardware test were used to confirm the final programming outcome. USB port names may change after reconnecting.

## Serial output update

Updated both boards and reran smoke_test.py successfully (exit 0). Sender prints `data TAKE sent`; receiver prints `received data TAKE` (likewise SLACK and STOP). Bidirectional transmission, background delivery receipts, invalid-input rejection, reconnect and post-reconnect delivery passed. Capture: serial_output_test.log.

## Generic text update

Both boards updated. smoke_test.py exited 0: bidirectional numbers, spaces/punctuation, ordinary `status`/`disconnect`, protocol-looking text, UTF-8 Chinese, 14/15/160-byte lines, background delivery receipts, 161-byte input rejection, reconnect and post-reconnect delivery all passed. Capture: generic_text_test.log. Local commands are now `/status` and `/disconnect`; plain words transmit as data.

## Encapsulated transport and preset commands

Both XIAO boards updated on 2026-10-28. Full hardware smoke test exited 0 and printed PASS. Inputs 1–5 mapped to TAKE, SLACK, STOP, LOWER and SAFE in both directions as typed command messages. Plain TAKE, `/send 1`, numeric 6 and `/send /status` remained generic text, with no command dispatch. Generic UTF-8 text, fragmentation through 160 bytes, oversized-line rejection, device receipts and automatic reconnection passed. Capture: commands_test.log.

## Partner ID confirmation and display

Both boards updated on 2026-10-28. Full smoke_test.py passed with central `/dev/cu.usbmodem1101` (CLIMBER) and peripheral `/dev/cu.usbmodem101` (BELAYER). Confirmed both `/status` ID displays, reciprocal expected IDs, and `pair device confirmed` before LINK READY on each side after reconnect. Generic text, five typed commands, raw escaping, UTF-8, 160-byte fragmentation, receipts and length limits passed. Portable peer_identity_test.c passed malformed/wrong-source/wrong-partner checks; these rejection cases were tested on the host, not with mismatched firmware on real boards. Capture: identity_test.log.

## ID-prefixed business logs

Both boards updated and hardware smoke test passed on 2026-10-28. CLIMBER is `/dev/cu.usbmodem101` (USB serial BE086B1433A8BB39); BELAYER is `/dev/cu.usbmodem1101` (USB serial 507BEA72820D742A). Confirmed local ID prefixes, partner source labels, all five commands in both directions, generic text, UTF-8, fragmentation, receipts, length limits and reconnection with ID confirmation. Capture: id_prefix_test.log. USB volume names were mapped to device serials before flashing.
