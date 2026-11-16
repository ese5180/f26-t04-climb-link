# 3.7 — AI-assisted low-power HIL record

Recorded retrospectively on 2026-11-16. These commits consolidate work already
performed; they are not contemporaneous commits for each development step.
This record covers the **low-power feature**, not the separate peripheral-feature requirement.

## Requirement and workflow

Reduce BELAYER power while preserving BLE business commands and receive feedback.
Use Codex on Windows to inspect and modify the Zephyr firmware, build and sign it,
install it on a XIAO nRF52840 Sense, measure with PPK2, then recheck communication.
The instructor's discussion allowed direct AI tooling instead of Hapimatic;
this implementation uses Codex, not a Hapimatic host.

Human work: wiring, entering UF2 mode, phone OTA interaction, and confirming the
physical LED response. Codex work: code changes, builds/signature verification,
USB copying, serial commands/log capture, Power Profiler operation and analysis.
This was a hardware-assisted development loop with human setup, not unattended flashing.

## Requirements-based prompts and iterations

The following English prompts are faithful **summaries**, not verbatim transcripts:

1. **V1 / BELAYER 1.0.7:** Add a minimal switchable low-power feature. Turn off the
   green connection LED while keeping BLE communication and receive feedback.
   Allow CLIMBER to control it remotely so BELAYER needs no USB during PPK2 tests.
2. **V2 / BELAYER 1.0.8:** Further reduce CPU wakeups while preserving BLE stability.
   Build the firmware, install it and measure the result using HIL.
3. **Validation:** Measure normal and low-power modes, report the reduction, and
   verify that business commands still receive acknowledgements.

| Step | Change / observation | Decision |
|---|---|---|
| V1 | Added `/lowpower on`, `off`, and status; LED off only | Keep BLE parameters and the 10 ms loop unchanged |
| V1 installation | Phone reported upload completion before running-version evidence was clear | Verify actual command response; use Test & Confirm |
| V1 measurement | 15-second pair showed about 3.7% reduction | Keep the feature; investigate CPU wakeups next |
| Build issue | Long Windows output paths failed | Add optional `-BuildRoot` and build under `C:\ncs\climblink-build` |
| V2 | Binary semaphore wakes main on queued BLE/serial RX; connected idle waits up to 100 ms | Keep original 10 ms cadence during handshake and pending ACKs; preserve feedback deadline |
| V2 installation | Signed 1.0.8 verified; USB UF2 installed; serial reported 1.0.8 Confirmed | Run hardware comparison and command regression |
| V2 measurement | About 4.6% total reduction; 5/5 ACKs afterward | Retain implementation, qualify short-run results |

`main.c` implements mode selection and bounded waits. `ble_transport.c` signals
the semaphore when a BLE packet is queued. Queue contents retain the data;
the binary semaphore coalesces wake notifications without clearing a pending
notification before sleep. Zephyr's Bluetooth threads continue running.
This reduces **main-loop timed wakeups**, not all CPU or radio wakeups.

## PPK2 results

Both modes: 5 V source meter, 100 kHz sampling, 15 seconds per measurement,
BELAYER powered only by PPK2 VOUT → VUSB and GND → GND; CLIMBER connected by USB.
BLE business link established; measurements were idle, and command tests followed.

| Firmware | Normal / low average current | Normal / low charge | Reduction |
|---|---|---|---|
| 1.0.7 — LED only | 2.93 / 2.82 mA | 44.01 / 42.36 mC | 3.75% |
| 1.0.8 — LED + idle wait | 2.92 / 2.79 mA | 43.85 / 41.82 mC | 4.63% |

Reduction = `(normal charge - low charge) / normal charge`, with equal durations.
Displayed current values are rounded. V2 average input power calculated from
charge is 14.62 → 13.94 mW. Separate short runs do **not** isolate CPU-only savings.

V1 also had an initial 60-second low-power run with large spikes: 2.97 mA average,
125.89 mA peak. It is retained in `comparison.csv` and the raw data, not presented
as a clean improvement or silently discarded; the spike cause was not established.

## Functional verification and limits

- V2 post-measurement test: TAKE, SLACK, STOP, LOWER, SAFE; sent=5, acked=5,
  timeouts=0, unknown=0, failed=0; final link READY and low-power status confirmed.
- No disconnect message was captured during the paired V2 measurement monitoring.
  The normal monitor log is empty; the low-mode log includes a final READY status.
- Earlier tests showed intermittent `0x08` connection timeouts. One failed/reconnect
  run is preserved in `1.0.8-ack-test.log`. Subsequent normal and low idle checks
  each lasted 45 seconds without a captured disconnect. Root cause remains unresolved.
- These are short measurements, not a long-term stability or battery-life qualification.
- The build used NCS 3.4.0 and toolchain `4f5b6ad6dd`. Artifacts were produced before
  this Git cleanup, from a workspace also containing CLIMBER FOTA/Fleet changes.
  The low-power commit alone is not claimed to reproduce their exact binary hashes.

## Evidence and quick demonstration

[Evidence manifest and signed BIN hashes](2026-11-16/manifest.json) ·
[V2 results](2026-11-16/1.0.8-HIL-results.json) ·
[V2 command regression](2026-11-16/1.0.8-power-regression.log)

Raw PPK2 sessions in `2026-11-16/`:

| Mode | File |
|---|---|
| V1 normal / low | `ppk2-20261116T161524.ppk2` / `ppk2-20261116T161659.ppk2` |
| V1 initial spike run | `ppk2-20261116T161328.ppk2` |
| V2 normal / low | `ppk2-20261116T175904.ppk2` / `ppk2-20261116T180101.ppk2` |

From CLIMBER serial, use `/send /lowpower off` for baseline, `/send /lowpower on`
for low power, and `/send /lowpower` to verify the remote state. Wait for the reply
before each capture. Send 1–5 after sampling and check `/fleet` counters within
one heartbeat interval. If the link disconnects during sampling, record it and
repeat a matched pair after restoring the link.

中文摘要：这份记录补齐“需求 → AI 修改 → 构建烧录 → PPK2 测量 → 通信复测”的证据链。
提交属于事后补录；两项合计节电约 4.6%，不代表 CPU 单项节电 4.6%。历史间歇断线仍未定位。
