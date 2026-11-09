# Assignment 3.6: diagnostics, items 2-4

Status: 1.0.4 diagnostics were built and installed during this session. Observed
results include cloud heartbeats, USB VBUS=1, default CPU metrics, Pin Reset/User
Reset, and a symbolicated assertion coredump (`Assert at fleet_command`). These
are session observations, not an automated test suite. Business receive counting
was observed locally and as a nonzero timeline point.
This profile targets BELAYER (peripheral). CLIMBER remains on its existing
wireless firmware. It does not implement assignment item 1 (cloud OTA release
management) by default, change the signing key, or automatically confirm firmware.
Item 1 is now a separate **not yet built/tested** `-CloudOta` profile; see
[cloud OTA instructions](CLOUD_OTA.md).

## Implemented code

| Requirement | Implementation |
|---|---|
| Coredump collection | Memfault fault handlers and 16 KiB noinit RAM storage; explicit optional assertion command |
| MCU reboot reasons | SDK hardware-reset capture and reboot event serialization; deliberate user-reset command |
| Power status | Actual nRF52840 USB VBUS detection, reported as 0/1; battery percentage and charging are not inferred |
| Zephyr default metrics | SDK CPU/thread metrics, Nordic stack/Bluetooth metrics |
| Critical business information | Actual command send/receive counts, device ACKs, command ACK timeouts, interrupted delivery, send failures |
| Upload | Nordic Memfault Diagnostic Service (MDS), forwarded by the existing iPhone nRF Connect Device Manager |

Counters are per-heartbeat deltas (60 seconds), not lifetime totals. Link and
power metrics are snapshots at collection time. An ACK is a device receipt,
not a human acknowledgement. Timeout/connection-loss means delivery is unknown,
not proof that the partner did not receive a command. Send failures here mean
errors after transport transmission began; local validation/busy/not-connected
rejections are not counted. Firmware version is supplied by `-ImageVersion`,
including matching MCUboot metadata when `-Fota` is used. Device serial uses
Nordic's hardware ID, so two boards are not merged under one shared role name.

## Local configuration (do not commit credentials)

Create a Memfault/nRF Cloud project for the Nordic device. Copy
`fleet/local.conf.example` to `fleet/local.conf` and replace the placeholder with
the actual **Project Key**. The local file is ignored by Git. Build directories
and firmware contain the key as required by MDS, so handle artifacts accordingly.
Do not substitute a personal API token or the team's firmware signing private key.

## Build commands for a later, explicitly authorized build

No build command was run when adding this code. On Windows, in `ble_demo`, the
following is the intended invocation after configuration and review:

```powershell
.\build.ps1 peripheral -Fota -Fleet -FleetDemo -ImageVersion 1.0.4 -MemfaultConfig .\fleet\local.conf -SigningKey C:\private\climblink-signing.pem -SdkDir C:\ncs\v3.4.0 -ToolchainDir C:\ncs\toolchains\4f5b6ad6dd
```

Use the actual SDK/toolchain and existing team key paths. `-FleetDemo` is optional;
omit it to disable deliberate crash/reboot commands. This profile can also be
built without `-Fota` for a non-MCUboot peripheral, but **do not install an ordinary
Wireless UF2 on the current FOTA BELAYER**. The signed FOTA artifact is expected at
`build_usb_1.0.4_fleet/ble_demo/zephyr/zephyr.signed.bin`.
Existing non-Fleet build commands and artifacts retain their original behavior.
The macOS `build.sh` has not been extended for Fleet; use the documented PowerShell
entry point for this profile.

Without `-CloudOta`, there is no cloud query/release integration. Installing the first
diagnostic-capable image still uses the existing manual BLE signed-BIN flow.
This does not require replacing the matching MCUboot bootloader.

## Phone forwarding and later checkoff procedure

1. Keep BELAYER powered, disconnect/unplug CLIMBER, and connect the existing
   iPhone nRF Connect Device Manager to BELAYER. Only one BLE connection is allowed.
2. Use the app's **Observability / diagnostic forwarding** feature, allow Internet
   access, and start forwarding. Labels may differ by installed app version.
   Selecting firmware or pressing Check for Updates is not diagnostic forwarding.
   The optional profile advertises the MDS UUID to support discovery. BLE SMP
   remains registered, but its UUID is not in the Fleet scan response because
   two 128-bit UUIDs plus the name exceed the legacy advertising limit. Verify
   both diagnostic discovery and manual OTA discovery with the installed app.
3. Run `/fleet` to inspect serial/version, power, saved reboot reason and pending
   coredump. Hex reboot values use Memfault's reason enumeration, not raw RESETREAS
   bit flags. The SDK already captures/clears the hardware register during init.
4. Run `/fleet heartbeat` or wait 60 seconds, then verify metrics and reboot data
   appear under the correct device in the cloud. A local print is not evidence
   of successful cloud ingestion. No Internet/cloud receipt is assumed by firmware.
5. For real business values, disconnect the phone and reconnect CLIMBER. Exchange
   commands, then disconnect CLIMBER and reconnect the phone to forward buffered
   metrics. To exercise timeouts, interrupt receipt handling on the partner while
   maintaining the BLE link; unplugging normally exercises connection-loss instead.
   Buffering is finite: reconnect promptly; RAM events do not survive power loss.
6. Upload the **exact matching `zephyr.elf`** as the Memfault symbol file before
   examining coredumps. Keep the ELF with the signed BIN for each build; another
   build's ELF can give incorrect stack traces.
7. With a confirmed firmware baseline and `-FleetDemo`, run
   `/fleet reboot CONFIRM` for an intentional user reboot; reconnect and forward.
   Run `/fleet crash ASSERT` only when ready to demonstrate an intentional
   assertion. Firmware refuses another demo reset while a coredump is pending
   and refuses demo resets while the business link is ready. Commands are never
   executed automatically. After the crash, reconnect without removing power,
   inspect `/fleet`, and forward the coredump. No automatic coredump erase command
   is provided; the SDK packetizer owns consumption during forwarding.

## Coredump retention limitation requiring hardware verification

The profile uses the official RAM-backed backend to avoid reallocating any
existing MCUboot, scratch, settings, or factory-boot flash regions. It survives
only resets that preserve the noinit RAM contents. **Power loss loses the dump.**
The retained factory bootloader and MCUboot may overwrite this RAM before the
application restarts. One assertion -> reset -> retained dump -> symbolicated
cloud issue was observed with 1.0.4 in this session; this is not a general
retention guarantee for other boot paths or builds. For every changed build verify
an assertion -> reset ->
pending dump -> cloud issue/backtrace before claiming success. If either
bootloader destroys the buffer, a separately designed persistent coredump
partition or jointly reserved RAM region in the boot chain is required. Do not
silently allocate flash inside the existing image slots/settings/factory regions.
The same retention caution applies to retained software reboot annotations;
hardware reset-cause capture is provided independently by the SDK, subject to
the boot chain preserving RESETREAS until app initialization.

## Further validation

- New CloudOta profile: Kconfig/API/build compatibility and resource use.
- Cloud discovery, download, trial, confirmation and version adoption.
- Physical USB VBUS transitions beyond the observed USB-present reading.
- Reset/coredump retention for new builds and additional reset types.
- Existing two-board business behavior and manual signed BLE OTA regression.
- CLIMBER coverage if the TA requires fleet features on both devices.

Do not treat 1.0.4 diagnostic observations as cloud OTA validation. Staged
rollout/A-B testing (extra credit) is deferred.

References: [NCS integration](https://docs.nrfcloud.com/docs/mcu/nordic-nrf-connect-sdk-guide),
[MDS](https://docs.memfault.com/docs/mcu/mds),
[NCS 3.4.0 integration source](https://github.com/nrfconnect/sdk-nrf/tree/v3.4.0/modules/memfault-firmware-sdk),
[Memfault 1.40.0 Zephyr port](https://github.com/memfault/memfault-firmware-sdk/tree/1.40.0/ports/zephyr).
