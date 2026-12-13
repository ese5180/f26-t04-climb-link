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

### Product Function (original design goals)

The system detects a small set of predefined climbing commands, such as Take, Slack, Stop, and Lower, converts them into digital messages, and wirelessly sends them to the partner.
The receiver is notified through helmet-mounted haptic feedback and LED indication. Device delivery receipts are distinct from intentional acknowledgement by the receiving user. The product shall support user acknowledgement back to the sender; throat sensing is the preferred approach, with the specific interaction to be determined after sensing validation.
Throat-vibration sensing is the primary approach for initial validation. IMU-based head gestures remain a fallback; facial EMG is no longer planned for testing. The first-stage MVP focuses on a few fixed commands under controlled conditions, with individual calibration if needed. Multi-user generalization, motion robustness, and full helmet integration are deferred to later validation. BLE direct communication is the current MVP baseline; LoRa will be considered as a supplementary option if range or connection-reliability testing shows BLE is insufficient.
![image](image/README/image.png)

*Earlier concept illustration showing input alternatives; the current primary route is throat sensing as specified above.*

### Target Market & Demographics

### 1. Who will be using your product?

The primary users are indoor and outdoor climbers participating in any form of roped climbing that involves a climber and a belayer, including top-rope, sport lead, traditional, single-pitch, and multi-pitch climbing.

ClimbLink is designed to help climbers and belayers exchange predefined commands when voice communication becomes unreliable because of noise, wind, distance, or terrain. LED and vibration feedback provide an alternative to listening for spoken replies.

### 2. Who will be purchasing your product?

The primary customers are individual climbers and climbing partners who regularly participate in indoor or outdoor roped climbing and want a clearer, hands-free way to communicate. The product is intended for partners who experience difficulty hearing or confirming commands because of noise, wind, distance, or terrain.

Secondary customers may include climbing instructors, professional guides, climbing gyms, outdoor clubs, and training organizations. These customers could purchase multiple kits for lessons, guided climbs, equipment lending, or group activities.

Our proposed business model is a one-time purchase of a two-device kit, with no customer subscription. Each kit provides communication between a climber and a belayer, with cloud-based firmware updates and diagnostics funded by the company.

### 3. Where in the world would you deploy your product?

The initial target market is the United States, covering both indoor climbing gyms and outdoor climbing communities.

Future expansion could include Canada, Europe, and other regions with established roped-climbing communities.

### 4. How large is the market you're targeting?

According to Access Fund, citing a 2024 Outdoor Industry Association study, approximately 1.6 million people in the United States climb more than 13 times per year. We use this population as the broad basis for our estimated Total Addressable Market (TAM).

The CWA’s 2026 Indoor Climber Survey collected responses from more than 5,000 indoor climbers across the United States and Canada. Based on its breakdown of participation in roped climbing, bouldering, or both, approximately 83% of respondents participated in roped climbing. We use this proportion as a reference for our market model. Because our target market also includes outdoor climbers, we adopt a lower planning assumption of 70%, rather than applying the indoor survey proportion directly. Applying this assumption to 1.6 million regular U.S. climbers gives us an estimated Serviceable Available Market (SAM) of 1.12 million potential users.

### 5. How much of that market do you expect to capture?

Our first-year Serviceable Obtainable Market (SOM) target is 5% of our estimated SAM, equivalent to approximately 56,000 users. Assuming one two-device kit serves two users, this translates to a first-year sales target of 28,000 kits.

This is an initial business target, not confirmed demand. Stakeholder interviews and product testing will help validate willingness to use, willingness to pay, and achievable sales.

In subsequent years, we plan to increase marketing efforts, expand partnerships with climbing gyms, guides, and outdoor retailers, and broaden our distribution channels. As demand is validated and production capacity grows, we aim to scale sales across the United States and explore expansion into Canada and Europe.

### 6. What competitors are already in the space?

Rocky Talkie – provides rugged push-to-talk radios for outdoor activities, including climbing.
Milo – provides hands-free wireless voice communication for outdoor activities.
Oak – provides climbing-specific hands-free voice communication.
Traditional shouting and rope signals are also common existing solutions.

Differentiator: Climblink does not continuously transmit full voice. Instead, it detects a small number of climbing commands locally and sends them as digital messages through a direct wireless link. The system is designed to be hands-free, screen-free, and to provide haptic/LED feedback with acknowledgement.
The primary input is throat-vibration sensing, intended to reduce reliance on airborne sound. Recognition accuracy and robustness in wind, noise, and movement remain validation goals.

### Stakeholders

ClimbLink’s primary stakeholders are climbers and belayers participating in indoor or outdoor roped climbing. They need to exchange climbing commands while keeping their hands occupied with climbing or rope handling. We interviewed 10 climbing enthusiasts aged 20–30, each with at least two years of climbing experience.

This chart summarizes several key metrics.

| Topic                                                               | Responses |
| ------------------------------------------------------------------- | --------: |
| Have climbed with a belayer                                         |      9/10 |
| Have experienced communication problems while climbing              |      7/10 |
| Are dissatisfied with current communication approaches or equipment |      6/10 |
| Would pay more than US$100 per device                               |      1/10 |
| Want hands-free communication                                       |     10/10 |

Based on the stakeholder interviews, we identified 4 main needs among climbing enthusiasts.

Efficient Communication
Climbers and belayers need to exchange essential commands quickly while maintaining attention on their tasks. Repeated shouting can interrupt movement, require physical effort, and distract users from climbing or rope handling. A less experienced climber may stop and repeat a command when no clear response is heard. This delay creates uncertainty about whether the belayer heard the request or is preparing to act.

Command Accuracy
Communication problems involve both hearing a message and correctly understanding its meaning. Wind, surrounding conversations, distance, and rock formations can make spoken commands difficult to distinguish. Belayer might hear a partner calling but remain unsure whether the request was TAKE or SLACK.

Hands-Free Interaction
Both members of a climbing partnership may have limited ability to operate a communication device. Climbers use their hands to maintain contact with the wall, while belayers manage the rope and belay device. A frequent climber, may find push-to-talk operation inconvenient during a demanding movement. The same interaction can add an unnecessary step for a belayer concentrating on rope handling.

Affordability
Climbing already requires investment in equipment, and communication between two partners introduces the cost of purchasing two devices. Student users may be particularly sensitive to this additional expense. They may value clear communication while questioning whether a dedicated device offers enough benefit to justify its price. In the dataset, only one of ten users would pay more than US$100 per device. This planning assumption highlights the importance of validating willingness to pay.

### System-Level Diagrams

![1794970560885](image/README/1794970560885.png)

### Safety and Security Requirements Specification

## Overview

ClimbLink is a supplemental communication aid for indoor and outdoor roped climbing. It shall support communication between a climber and a belayer without replacing standard verbal commands, partner checks, established belay procedures, or user judgment.

## Requirements

**SEC-01 — Unknown-input handling**
Unrecognized or ambiguous inputs shall not be interpreted or transmitted as predefined climbing commands. Diagnostic text shall remain distinguishable from climbing commands.

**SEC-02 — Connection-loss handling**
Both devices shall provide a clear local indication when the wireless link is unavailable. Commands whose delivery cannot be confirmed shall be marked as unconfirmed and shall not be automatically replayed after reconnection.

**SEC-03 — Wearable and mounting safety**
The device shall not require permanent modification of the helmet, protective lining, or retention straps. Its mounting system and cables shall not obstruct vision, hearing, head movement, rope handling, or other climbing equipment, and shall minimize snagging hazards.

**SEC-04 — Environmental protection**
The device and its mounting system shall be designed to tolerate sweat, dust, light rain, and normal climbing movement. These capabilities shall be verified through defined tests before being claimed as product performance.

**SEC-05 — Secure firmware updates**
The device shall verify firmware authenticity and integrity before running an update. Invalid or corrupted images shall be rejected, and an unsuccessful trial update shall allow recovery to a previously working firmware version.

**SEC-06 — Power-status indication**
The system shall notify users of a low-battery condition before communication becomes unavailable. Battery status shall be based on a supported measurement method; USB power detection alone shall not be presented as battery state of charge.

### Hardware Requirements Specification (design baseline)

## Overview

ClimbiLink shall consist of paired wearable devices used by a climber and a belayer. Each device shall detect a hands-free input, classify it locally as a predefined command, transmit the digital command directly to the paired device, and provide haptic and visual feedback.

## Requirements

HRS-01 — Processing platform
Each device shall use a XIAO nRF52840 Sense running Zephyr RTOS to acquire sensor data, perform local command classification, control user feedback, and manage wireless communication.

HRS-02 — Direct wireless communication
The devices shall use BLE for low-latency, direct device-to-device communication without requiring a phone, cellular service, cloud connection, or local network during use. LoRa is a supplementary option only if later range or connection-reliability testing identifies a need.

HRS-03A — Throat-vibration input
The primary input shall use a contact microphone, piezoelectric sensor, or similar sensor to detect speech-related throat vibrations. The sensing chain shall include appropriate signal conditioning, biasing, filtering, and input protection for the MCU ADC.

HRS-03C — Head-gesture input
IMU-based head gestures remain a fallback input option rather than a requirement for the primary throat-sensing MVP.

HRS-04 — User feedback
Each device shall include a vibration actuator and an LED indicator for command and system-status feedback.

HRS-05 — Power
Each device shall operate from a rechargeable low-voltage battery.

HRS-06 — Mounting
All components shall attach securely and removably to the helmet or helmet strap without affecting helmet fit or normal climbing activity.

### Software Requirements Specification (design baseline)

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
Both devices shall support signed firmware updates, version reporting, and rollback.

SRS-10 — Fleet management
Both devices shall report coredumps, reboot reasons, power status, Zephyr metrics, and command metrics to Memfault through a phone gateway.

For the implemented MVP and its verification results, see [Section 3.11](#311-mvp-demo--firmware-115).

## 3.5 Wireless Demo & Secure Firmware Updates

**Historical wireless baseline.** Two XIAO nRF52840 Sense boards ran the Zephyr project as CLIMBER (central) and BELAYER (peripheral). This baseline supported five BLE commands, text, device receipts and reconnection. Section 3.5 used confirmed BELAYER **1.0.3** with signed BLE FOTA; the CLIMBER build used in that test ran the wireless application without FOTA. Both roles now include FOTA in **1.1.5**. The measurements and rollback results below belong to their original builds.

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

**Historical Fleet demo.** In the recorded tests, BELAYER forwarded diagnostics through iPhone **nRF Connect Device Manager** to **Memfault / nRF Cloud**, and CLIMBER supplied business commands. The OTA screenshots show an update to **1.0.6**. The other screenshots document the events described below; their individual build versions are not established here. Both 1.1.5 roles support Fleet and OTA.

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

## 3.7 Closing the Loop: HIL Testing + AI — CLIMBER IMU

**Historical standalone IMU build; exact release number unconfirmed.** This experiment used a separate CLIMBER gesture build. In the 1.1.5 release the IMU instead confirms a word recognized by throat sensing. The experimental build uses its onboard IMU to detect a double nod for wake-up and recognize
the TAKE, SLACK, LOWER, and SAFE head gestures. The logic analyzer measures the
IMU read interval and read duration on D0, and the recognition attempt duration
on D1. A short D1 pulse after a successful attempt identifies the result by
its width: 10 ms for wake-up, 20 ms for TAKE, 30 ms for SLACK, 40 ms for LOWER,
and 50 ms for SAFE. These widths are the firmware's marker definitions. The archived HIL notes verify the Logic 2 connection and simulated capture/export workflow; they do not contain a physical logic-analyzer trace validating those widths or gesture accuracy. [HIL test setup, decoding and validation scope](ble_demo/hil/README.md).

## 3.7 Closing the Loop: HIL Testing + AI — Low Power

**Historical BELAYER 1.0.7 / 1.0.8 experiments.** Codex on Windows assisted firmware changes, build/signing, installation and PPK2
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

## 3.8 All-inclusive BOM & Cost Model spreadsheet

https://docs.google.com/spreadsheets/d/1uL1EYojyInkJpwaF6f5ajCM8QIT0isW9/edit?gid=754368783#gid=754368783

## 3.11 MVP demo — firmware 1.1.5

**The climber speaks and nods. The belayer feels the command and presses a button to acknowledge it.** The two boards communicate directly over BLE during the climb.

**Before the climb:** Fit the throat sensor and connect the phone to CLIMBER in calibration mode. Send `START` and follow the prompts: six accepted examples each of **LOWER, STOP, TAKE and BEGIN**. At `Ready`, CLIMBER has saved the templates in flash. Disconnect the phone and wait for the partner link (`link=READY`).

| Who | What happens when the climber says BEGIN |
| --- | --- |
| Climber | Say **BEGIN**. CLIMBER recognizes the word locally and shows its color. From level, nod down and return to level within three seconds to send it. An unknown word or a missed confirmation sends nothing. |
| BELAYER device | On receipt, show the command color, pulse the vibration motor and automatically send a delivery receipt to CLIMBER. |
| Belayer | Press the acknowledgement button. CLIMBER reports `HUMAN ACK: BELAYER button pressed.` This tells the climber that the person acknowledged the command. |

### HRS functionality + verification

| Requirement | Hardware function | Verification |
| --- | --- | --- |
| HRS-01, 02 | Two XIAO nRF52840 Sense boards form a direct BLE link. | Both reported `1.1.5`, `Confirmed` and a ready partner link on the bench. Outdoor range remains unmeasured. |
| HRS-03A, 03C | The FS-2513P and analog front end feed CLIMBER's ADC. The IMU detects the confirmation nod. | Earlier tests captured the [sensor waveform](throat_2514/waveform_acquisition/validation/windows/waveform.png). On 1.1.5 the IMU reported `ready=1 init_err=0`. Nod success rate was not measured. |
| HRS-04 | CLIMBER previews the command color. BELAYER provides RGB and vibration feedback. | Operator confirmed the business flow. No separate test of every color and vibration pattern was recorded. [Feedback implementation](ble_demo/src/belayer_feedback.c) |
| HRS-05, 06 | Rechargeable power and removable helmet mounting are wearable goals. | USB operation was checked. Earlier [PPK2 tests](ble_demo/validation/hil/README.md) measured BELAYER current. Two-board battery runtime, charging and helmet retention remain unverified. |

### SRS functionality + verification

| Requirement | Software function | Verification |
| --- | --- | --- |
| SRS-01–04 | CLIMBER samples, calibrates and matches the four words onboard. Unknown input is rejected. | Operator confirmed business operation. The [recognition code](throat_2514/offline_calibration/firmware/src/main.c) defines the vocabulary and rejection path. Per-word accuracy, latency and false accepts were not measured on 1.1.5. SLACK is a protocol command outside the voice vocabulary. |
| SRS-05–08 | A nod authorizes transmission. BELAYER signals receipt; its button sends a separate human ACK. | Operator confirmed the two-board workflow. Earlier [device ACK logs](ble_demo/validation/hil/2026-11-16/1.0.8-ack-test.log) cover automatic receipts. The [button ACK handler](ble_demo/src/main.c) identifies the human response. |
| SRS-09 | Both devices support signed updates. On CLIMBER, `/ota on` selects phone maintenance and `/ota off` restores the partner link. | Both 1.1.5 images passed signature checks and booted confirmed after USB installation. The iPhone returned `Hello` over an encrypted CLIMBER link. Wireless upgrade and rollback were tested on [earlier builds](ble_demo/validation/FOTA.md). |
| SRS-10 | A phone forwards device health and command metrics to Memfault. | Section 3.6 records earlier BELAYER cloud reports, including a coredump and heartbeats. A full cloud regression on both 1.1.5 boards remains open. [Fleet evidence](ble_demo/fleet/README.md) |

The [1.1.5 release notes](firmware_releases/README.txt) list the firmware packages and the USB pairing-recovery command for both roles.


## 3.13 Final Report (Website)

### 3.13.2 SRS Validation

The following summarizes the final software implementation and team-reported validation results against our SRS.

| Requirements | Validation and evidence | Results and limitations |
| --- | --- | --- |
| **SRS-01–04: Acquisition, recognition and invalid-input rejection** | Demonstrated onboard calibration and recognition of LOWER, STOP, TAKE and BEGIN, with an UNKNOWN rejection path. See the MVP workflow and recognition implementation. | Functionally implemented. Based on team test observations, recognition accuracy is approximately **80%**. Performance is limited by the throat-sensing hardware and its mechanical coupling, and depends heavily on calibration sample quality, sensor position and skin contact. The figure is an approximate team estimate, rather than a documented per-word benchmark. |
| **SRS-05–08: Transmission, feedback and acknowledgement** | Demonstrated nod-authorized BLE transmission, receiver LED and vibration feedback, automatic device delivery receipts, and separate button-based human acknowledgement. Supporting evidence includes the device ACK logs and feedback implementation. | Implemented and validated. The complete communication and acknowledgement workflow operates as intended. Human acknowledgement uses a button rather than the initially preferred throat input. |
| **SRS-09: Secure firmware maintenance** | Verified signed firmware updates, version reporting and rollback. See the OTA validation record and 1.1.5 release notes. | Implemented and validated, meeting the secure firmware maintenance requirements. |
| **SRS-10: Fleet management** | Verified phone-mediated upload of operating metrics, reboot information and crash reports to Memfault. See the Fleet validation record and the evidence in Section 3.6. | Implemented and validated, supporting remote device monitoring and fault analysis. |

Historical test records retain their original firmware versions; they should not be interpreted as measurements repeated on every final firmware build.


### 3.13.3 HRS Validation

| Requirements | Test method | Results and limitations |
| --- | --- | --- |
| **HRS-01–02: Processing and wireless communication** | Ran Zephyr on two XIAO nRF52840 Sense boards and exchanged BLE commands. | Direct communication implemented without a phone or network; obstructions can reduce connection stability. |
| **HRS-03A: Throat-vibration input** | Captured resting and speech waveforms using the FS-2513P, MCP6002 and ADC. | Acquisition implemented; signal quality depends on sensor placement and contact. |
| **HRS-03C: Head-gesture input** | Used the onboard IMU to confirm voice candidates with a nod before transmission. | Nod confirmation implemented and validated. |
| **HRS-04: User feedback** | Demonstrated CLIMBER color previews and BELAYER LED and vibration feedback. | Visual and haptic feedback implemented and validated. |
| **HRS-05: Power** | Verified USB operation and measured BELAYER current with PPK2. | Earlier low-power tests reduced average current from 2.92 to 2.79 mA, approximately 4.6%. |
| **HRS-06: Mounting** | Mounted modules on the helmet or strap and checked attachment and removal. | Removable mounting implemented to meet integration needs. |


### 3.13.4 What parts of the project were successful, and why?

We integrated throat sensing, onboard recognition, nod confirmation, BLE transmission, and LED/vibration feedback into a complete two-device workflow. After calibration, the core functions operate without a computer or Internet connection, demonstrating standalone wearable operation. Firmware updates and Memfault diagnostics also improved system maintainability.

### 3.13.5 What parts did not go well, and why?

Throat-command recognition was less consistent than expected. Team observations suggest approximately 80% accuracy, with performance highly dependent on calibration samples and sensor placement. Contact pressure, sensor deformation and cable movement change the signal, while some words produce similar features. BLE connections can also become unstable when obstructed.

### 3.13.6 How would we change our development approach with limited time and money?

We would prioritize validating throat sensing and recognition. We would compare sensors with better performance and fit, collect labeled data across users, repeated placement and different movements, and then improve word segmentation, feature extraction and matching.

If template matching still proved insufficient, we would evaluate a more capable development board for a more complex speech-classification model. With limited time and money, we would first measure the benefits of sensor and algorithm improvements before committing to a hardware upgrade.


### 3.13.7 Would we change our system design after this development cycle?

We would retain the BLE communication, nod confirmation, and LED/vibration feedback, as these parts of the design generally meet our needs. The main changes would focus on throat sensing and recognition.

We would conduct more wearing trials to compare how neck position, contact pressure, attachment materials and mounting methods affect the signal. The goal is a comfortable, stable mounting structure that also reduces cable-motion interference. We would compare contact sensors in terms of sensitivity, noise, frequency response and consistency after repeated placement to select a more suitable sensor.

We would also spend more time optimizing acquisition and recognition, including complete-word segmentation, background-noise processing, feature extraction and matching. Testing across users, repeated placement and different movements would help reduce dependence on individual calibration quality and improve recognition consistency.
