# CLIMBER voice input (local integration)

For release 1.1.2, pass `-ImageVersion 1.1.2 -Fota -Fleet -FleetDemo -CloudOta` to the Windows build script for both roles. Use `-Role central -Throat` for CLIMBER and `-Role peripheral` for BELAYER. Supply the team signing-key and Fleet configuration paths used for the existing FOTA builds. The integration build uses one BLE connection and leaves the IMU input disabled.

On first boot CLIMBER advertises its calibration UART as **CLIMBER** unless a saved OTA maintenance session is active. Use Bluefruit UART and send `START`. After all 24 samples are saved, disconnect the phone so CLIMBER can connect to BELAYER. For recalibration use the CLIMBER USB text console: `/cal on` switches to the phone, and `/cal off` returns to the business link. Existing `/ota on` and `/ota off` select OTA maintenance separately. No physical mode button is required for this build.

The model has its own 32 KiB partition at 0xc0000. Enroll once for this integration build. A completed replacement is written as one checksummed NVS record. Bluetooth bonds and Fleet settings use their existing partition at 0xb8000.

The USB console and binary THM2 waveform stream use separate CDC interfaces. Run `throat_2514\offline_calibration\Start_Monitor.cmd` from the repository root. The viewer detects the waveform port automatically; use `--port COMx` to select one explicitly. The monitor is optional.

Recognized LOWER, STOP, TAKE and BEGIN use the business command channel. BEGIN is wire value 6 (yellow feedback); existing values 1–5 are unchanged. UNKNOWN is local. A serial `VOICE ... sent` indicates local submission; only a matching BELAYER ACK increments the Fleet acknowledgment counter. Use two compatible firmwares to test BEGIN.
