# ESE5180: IoT Venture

**Team Number: T04**

**Team Name: Deepsick**

| Team Member Name | Email Address                  |
| ---------------- | ------------------------------ |
| Silin Chen       | chen47@engineering.upenn.edu   |
| Yuyue Cao        | yuyuecao@engineering.upenn     |
| Robert Zhang     | mianjunz@engineering.upenn.edu |

**GitHub Repository URL: [ese5180/f26-t04-climb-link](https://github.com/ese5180/f26-t04-climb-link)**

## Concept Development

### Description

Climblink is a hands-free climbing communication system designed to improve communication reliability between climbers and belayers during outdoor roped climbing. Its primary sensing approach captures speech-related throat vibrations through a contact sensor for local recognition of a small command vocabulary.

### Product Function

The system detects a small set of predefined climbing commands, such as Take, Slack, Stop, and Lower, converts them into digital messages, and wirelessly sends them to the partner.
The receiver is notified through helmet-mounted haptic feedback and LED indication. Device delivery receipts are distinct from intentional acknowledgement by the receiving user. The product shall support user acknowledgement back to the sender; throat sensing is the preferred approach, with the specific interaction to be determined after sensing validation.
Throat-vibration sensing is the primary approach for initial validation. IMU-based head gestures remain a fallback; facial EMG is no longer planned for testing. The first-stage MVP focuses on a few fixed commands under controlled conditions, with individual calibration if needed. Multi-user generalization, motion robustness, and full helmet integration are deferred to later validation. BLE direct communication is the current MVP baseline; LoRa will be considered as a supplementary option if range or connection-reliability testing shows BLE is insufficient.
![image](image/README/image.png)

*Earlier concept illustration showing input alternatives; the current primary route is throat sensing as specified above.*

### Target Market & Demographics

### 1. Who will be using your product?

The primary users are outdoor roped climbers who regularly climb with a partner, especially those participating in lead, trad, single-pitch, and multi-pitch climbing.
Climbers and belayers can use Climblink to exchange important commands when normal voice communication becomes unreliable because of wind, distance, terrain, or environmental noise.

### 2. Who will be purchasing your product?

The primary customers are individual climbers or climbing partners who regularly participate in outdoor roped climbing.
Secondary customers may include climbing instructors, guides, outdoor clubs, and training organizations.
The expected business model is a one-time hardware purchase for a pair of devices.

### 3. Where in the world would you deploy your product?

The initial target market is the United States, focusing on outdoor climbing communities where roped climbing is common.
Future expansion could include Canada, Europe, and other regions with established outdoor climbing communities.

### 4. How large is the market you're targeting?

The initial target market is U.S. outdoor roped climbers who regularly climb with a belayer or climbing partner.
Because public datasets do not clearly separate outdoor roped climbers from the overall climbing population, we plan to estimate the serviceable market using climbing participation data together with stakeholder interviews.

### 5. How much of that market do you expect to capture?

We have not yet finalized a market-capture estimate because we are still validating how many climbers experience communication problems frequently enough to purchase a dedicated solution.
Stakeholder interviews will be used to estimate willingness to use, willingness to pay, and the percentage of climbers who consider this problem significant enough to justify purchasing the product.

### 6. What competitors are already in the space?

Rocky Talkie – provides rugged push-to-talk radios for outdoor activities, including climbing.
Milo – provides hands-free wireless voice communication for outdoor activities.
Oak – provides climbing-specific hands-free voice communication.
Traditional shouting and rope signals are also common existing solutions.

Differentiator: Climblink does not continuously transmit full voice. Instead, it detects a small number of climbing commands locally and sends them as digital messages through a direct wireless link. The system is designed to be hands-free, screen-free, and to provide haptic/LED feedback with acknowledgement.
The primary input is throat-vibration sensing, intended to reduce reliance on airborne sound. Recognition accuracy and robustness in wind, noise, and movement remain validation goals.

### Stakeholders

WE ARE STILL WORKING ON STAKHOLDERS REVIEW (10 people dataset)

### System-Level Diagrams

```text
CLIMBER                                          BELAYER
Throat sensor                                    Throat sensor
      |                                                |
AFE + ADC                                        AFE + ADC
      |                                                |
XIAO nRF52840 Sense + Zephyr  <-- BLE commands --> XIAO nRF52840 Sense + Zephyr
Local recognition              + device receipts Local recognition
      |                                                |
Helmet vibration + LED                           Helmet vibration + LED
Rechargeable battery                             Rechargeable battery

Receiving user -- intentional acknowledgement --> Sender
                 (interaction TBD; throat sensing preferred)

Either device <-- BLE maintenance --> Phone <-- Internet --> Memfault / nRF Cloud
```

The diagram shows the target throat-sensing architecture. User acknowledgement interaction remains subject to sensing validation. Cloud access is for maintenance; core partner communication operates offline.

### Safety and Security Requirements Specification

## Overview

ClimbiLink is a supplemental communication aid for outdoor climbing. It shall improve communication between a climber and a belayer without replacing standard verbal commands, partner checks, established belay procedures, or user judgment.

## Requirements

SEC-01 — Unknown-input handling
Unrecognized or ambiguous inputs shall not be transmitted as climbing commands.

SEC-02 — Communication confirmation
The system shall distinguish between a command being sent, delivered, and acknowledged by the receiving user.

SEC-03 — Connection-loss handling
Both devices shall clearly notify the users when the wireless link is unavailable.

SEC-04 — Wearable safety
The device shall not permanently modify the helmet or straps and shall not obstruct vision, hearing, head movement, rope handling, or other climbing equipment.

SEC-05 — Environmental protection
The device and its mounting system shall tolerate sweat, dust, light rain, and normal outdoor climbing movement.

### Hardware Requirements Specification

## Overview

ClimbiLink shall consist of paired wearable devices used by a climber and a belayer. Each device shall detect a hands-free input, classify it locally as a predefined command, transmit the digital command directly to the paired device, and provide haptic and visual feedback.

## Requirements

HRS-01 — Processing platform
Each device shall use a XIAO nRF52840 Sense running Zephyr RTOS to acquire sensor data, perform local command classification, control user feedback, and manage wireless communication.

HRS-02 — Direct wireless communication
The devices shall use BLE for low-latency, direct device-to-device communication without requiring a phone, cellular service, cloud connection, or local network during use. LoRa is a supplementary option only if later range or connection-reliability testing identifies a need.

HRS-03A — Throat-vibration input
The primary input shall use a contact microphone, piezoelectric sensor, or similar sensor to detect speech-related throat vibrations. The sensing chain shall include appropriate signal conditioning, biasing, filtering, and input protection for the MCU ADC.

HRS-03B — Facial-motion input (not pursued)
Facial EMG was considered but is no longer included in planned testing.

HRS-03C — Head-gesture input
IMU-based head gestures remain a fallback input option rather than a requirement for the primary throat-sensing MVP.

HRS-04 — User feedback
Each device shall include a vibration actuator and an LED indicator for command and system-status feedback.

HRS-05 — Power
Each device shall operate from a rechargeable low-voltage battery.

HRS-06 — Mounting
The electronics, vibration actuator, and LED shall attach securely and removably to the helmet or helmet strap without affecting helmet fit or normal climbing activity. The throat sensor shall maintain stable skin contact through a safe, removable mount without restricting neck movement. Full helmet integration is a later validation milestone.

### Software Requirements Specification

## 1. Overview

The ClimbiLink software shall acquire wearable sensor data, detect deliberate user input, classify a small set of predefined climbing commands, exchange digital command messages between paired devices, and provide haptic and LED feedback.

Command recognition shall occur locally. The core communication function shall remain available without a phone, cloud service, cellular signal, or Internet connection.

## 2. Definitions

The system shall support the following states:

* READY: The device is paired and waiting for input.
* INPUT_DETECTED: A possible deliberate input is being evaluated.
* RECOGNIZED: A supported command has been classified.
* UNKNOWN: The input is ambiguous, unsupported, or below the confidence threshold.
* TRANSMITTING: The device is sending a command to its paired partner.
* DELIVERED: The receiving device has confirmed message receipt.
* ACKNOWLEDGED: The receiving user has intentionally confirmed the command.
* DISCONNECTED: A reliable paired link is unavailable.

## 3. Software Requirements

SRS-01 — Sensor acquisition
The software shall acquire throat-vibration data through the ADC and signal-conditioning chain under Zephyr RTOS. IMU sensing remains a fallback; facial EMG is outside the planned validation scope.

SRS-02 — Command recognition
The software shall process the selected sensor data and recognize a limited set of predefined climbing commands.

SRS-03 — Command vocabulary
The system shall support a configurable command set including at least TAKE, SLACK, and STOP. Additional commands such as LOWER and SAFE may be added following user validation.

SRS-04 — Invalid-input rejection
The software shall transmit a command only when the input is recognized with sufficient confidence. Unrecognized or ambiguous inputs shall be classified as UNKNOWN.

SRS-05 — Digital command transmission
Each recognized input shall be converted into a digital command and sent directly to the paired device without transmitting continuous audio.

SRS-06 — Receiver feedback
Each supported command shall produce a distinct, documented vibration pattern and LED pattern on the receiving device.

SRS-07 — Delivery confirmation
The receiving device shall confirm successful receipt of a command, and the sender shall indicate whether the command was delivered.

SRS-08 — User acknowledgement
The receiving user shall be able to intentionally acknowledge a received command back to the sender, separately from automatic device delivery receipts. Throat sensing is the preferred acknowledgement input; the specific interaction shall be determined after sensing validation.

SRS-09 — Secure firmware maintenance
Both devices shall support signed FOTA with firmware-version reporting, image verification, and recovery from an unconfirmed update. Maintenance shall be separate from active climbing communication.

SRS-10 — Fleet management
Both devices shall support Memfault / nRF Cloud diagnostics through a BLE-connected phone gateway, including coredumps, reboot reasons, battery or power status, Zephyr metrics, and critical command-related metrics. Internet connectivity shall be required only for cloud maintenance.

## 3.5 Wireless Demo & Secure Firmware Updates

Two XIAO nRF52840 Sense boards run the same Zephyr project with CLIMBER (central) and BELAYER (peripheral) roles. BLE communication supports five climbing commands, text, device receipts, and reconnection. The Section 3.5 baseline used confirmed BELAYER firmware **1.0.3** with signed BLE FOTA. The Section 3.6 cloud update reached **1.0.6**; CLIMBER runs the wireless application without FOTA.

### 3.5.1 Bootloading process and firmware security

**Bootloading procedure.** MCUboot checks for a pending update and verifies its integrity and signature. A valid candidate is swapped from external Flash into the internal application slot and started; otherwise, MCUboot boots the valid existing application. A trial image is retained after confirmation, or reverted on the next reset if left unconfirmed.

![Signed BLE firmware update: download and boot validation](image/README/bootloading-process.png)

[View the detailed bootloading flow](image/README/bootloading-process-detailed.png)

*Flow shown: Test Only with manual confirmation. Test & Confirm lets the phone app confirm automatically after reconnecting. A valid existing image is assumed on the fallback paths.*

**How large is the bootloader?**

MCUboot uses **39,120 bytes of Flash** and **19,328 bytes of RAM**, with a **64 KiB** reserved partition.

**How large is the application?**

Firmware **1.0.3** uses **248,760 bytes of Flash** and **62,788 bytes of RAM**, with a **512 KiB** application slot. These are linker usage figures.

**Does the bootloader or application download the firmware?**

The **Zephyr application** receives the firmware from the phone through MCUmgr over BLE and writes it to the external update slot. MCUboot does not handle the Bluetooth transfer; it verifies and switches images after reset. This separates wireless downloading from boot-time validation.

**Which wireless protocol is used, and why?**

**BLE using MCUmgr SMP.** It reuses the XIAO radio and our existing BLE application, so no additional radio, Wi-Fi network, or gateway is needed. Zephyr MCUmgr and the phone update app provide the transfer mechanism, simplifying implementation. BLE suits our nearby, phone-assisted updates, and successful transfers and reconnection have been demonstrated in our setup.

**Where are downloaded images stored?**

In the onboard **external QSPI Flash (`p25q16h`)**, at secondary-slot offset **`0x0`**, with **512 KiB** capacity. The running application is stored in internal Flash.

**How are update failures handled?**

- **Invalid signatures:** MCUboot rejects images that fail verification against the team's public key.
- **Corrupted downloads:** integrity/signature checks reject modified images.
- **Interrupted downloads:** the incomplete candidate stays in the external update slot, leaving the running application intact.
- **Faulty code with a valid signature:** run it in **Test Only** mode and check functionality before confirming. Without confirmation, the next reset restores the previous version.

**Required FOTA implementation:**

| Requirement                     | Status                                  |
| ------------------------------- | --------------------------------------- |
| MCUboot support in Zephyr       | Implemented                             |
| External Flash image storage    | Implemented — 512 KiB QSPI update slot |
| Uniquely generated signing keys | Implemented — team ECDSA-P256 key pair |
| Wireless FOTA                   | Implemented — BLE MCUmgr               |

**Validation:** BLE upgrade, unconfirmed rollback, confirmation/retention, and post-update wireless operation were demonstrated. In the wrong-key phone test, the device remained on 1.0.3; the exact rejection stage was not captured. Corrupt-image rejection was checked offline; interrupted downloads were not separately tested on hardware. See the [FOTA validation summary](ble_demo/validation/FOTA.md).

[Download BELAYER 1.0.3: signed BIN, initial-install UF2, and public key](ble_demo/releases/1.0.3/README.md)

## 3.6 Fleet Management

BELAYER sends diagnostics to **Memfault / nRF Cloud** through the iPhone **nRF Connect Device Manager**. CLIMBER provides test commands.

### OTA and version information

Firmware releases are managed in Memfault / nRF Cloud. The phone reads BELAYER’s hardware, software type, and current version, then downloads the matching activated release. It transfers the signed image to BELAYER over BLE using MCUmgr.

![1794285173573](image/README/1794285173573.png)

![1794239468880](image/README/1794239468880.jpg)

<!-- Evidence destination: image/fleet/ota-phone.png -->

![1794239523868](image/README/1794239523868.png)

MCUboot verifies the image and starts it in trial mode. After checking device operation, /confirm keeps the new version; otherwise, the next reset rolls back. The screenshots show cloud discovery of version 1.0.6 and the device reporting that version after the update.

<!-- Evidence destination: image/fleet/ota-version.png -->

### Coredump collection

Memfault captures coredumps when a supported fault occurs, preserving the crash context for debugging. We tested this using `/fleet crash ASSERT` to trigger a deliberate assertion. After restart, the phone forwarded the coredump to the cloud, where the matching application ELF enabled function names and the call stack to be resolved.

![1794284822795](image/README/1794284822795.png)

<!-- Evidence destination: image/fleet/coredump.png -->

### MCU reboot reasons

Memfault records the reset cause during startup and uploads a reboot event through the phone. Running `/fleet reboot CONFIRM` marks an intentional user reset before restarting the device.

![1794240798942](image/README/1794240798942.png)

<!-- Evidence destination: image/fleet/reboots.png -->

### Metrics

**Power:** BELAYER reads the nRF52840 USB VBUS detection status and includes it in each heartbeat. The metric `climb_usb_vbus_present = 1` confirms that USB power was detected.

![1794285023135](image/README/1794285023135.png)

<!-- Evidence destination: image/fleet/power.png -->

**Zephyr defaults:** The Memfault integration collects Zephyr runtime metrics, including CPU and thread information, together with Bluetooth metrics. Reports are normally generated every 60 seconds and forwarded by the phone.`AllTasksCpuUsage` reports CPU cycles.

![1794240947387](image/README/1794240947387.png)

<!-- Evidence destination: image/fleet/default-metrics.png -->

**Business data:** CLIMBER sent TAKE commands over BLE, and BELAYER counted the received commands. We then disconnected CLIMBER and connected the phone to forward the buffered reports to the cloud. The metric climb_commands_received shows the number of commands received during each heartbeat interval.

![1794242224820](image/README/1794242224820.png)

<!-- Evidence destination: image/fleet/business-metric.png -->

## 3.7 Closing the Loop: HIL Testing + AI — Low Power

Codex on Windows assisted firmware changes, build/signing, installation and PPK2
measurement, followed by BLE command regression. BELAYER 1.0.7 disables the green
LED; 1.0.8 also replaces connected idle polling with an event-woken wait of up to
100 ms while preserving handshake/ACK timing and BLE connection parameters.

At 5 V, paired 15-second PPK2 measurements showed **3.7%** total savings for V1
and **4.6%** for V2. V2 averaged **2.92 → 2.79 mA**, followed by **5/5 command ACKs**.
These short runs do not isolate CPU-only savings or resolve earlier intermittent
BLE timeouts. Git records were consolidated retrospectively on 2026-11-16.

[Prompts, iteration log, measurements and HIL evidence](ble_demo/validation/hil/README.md).
This section covers the low-power feature; the separate peripheral-feature
requirement and Gradescope submission are not claimed complete here.
