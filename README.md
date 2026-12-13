# ESE5180 ClimbLink Final Report

**Team Number: T04**

**Team Name: Deepsick**

| Team Member Name | Email Address                  |
| ---------------- | ------------------------------ |
| Silin Chen       | chen47@engineering.upenn.edu   |
| Yuyue Cao        | yuyuecao@engineering.upenn     |
| Robert Zhang     | mianjunz@engineering.upenn.edu |

**GitHub Repository URL: [ese5180/f26-t04-climb-link](https://github.com/ese5180/f26-t04-climb-link)**

**Website:** [ClimbLink Final Report](https://ese5180.github.io/f26-t04-climb-link/)

## 1. Overview

Climblink is a hands-free climbing communication system designed to improve communication reliability between climbers and belayers during outdoor roped climbing. Its primary sensing approach captures speech-related throat vibrations through a contact sensor for local recognition of a small command vocabulary.

## 2. Product Function

After the climber calibrates the device with voice samples, CLIMBER uses a piezoelectric throat sensor to recognize four spoken commands locally: BEGIN, STOP, TAKE, and LOWER. Its RGB LED previews the recognized command. The onboard IMU detects the confirmation nod. If the climber nods within three seconds, CLIMBER sends the command directly to BELAYER over BLE.

On receipt, BELAYER lights its RGB LED in the same command color, vibrates, and sends an automatic delivery receipt. The belayer can press a button to send a separate human acknowledgment, which lights the CLIMBER LED green.

![1797051862781](image/FINAL_REPORT/1797051862781.png)

## 3. Product Appearance

![1797048521438](image/FINAL_REPORT/1797048521438.jpg)![1797048531037](image/FINAL_REPORT/1797048531037.jpg)

## 4. Video Demonstration

[Watch the ClimbLink demo](https://youtu.be/FBgfZwNrAOk)

## 5. Stakeholders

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
Communication problems involve both hearing a message and correctly understanding its meaning. Wind, surrounding conversations, distance, and rock formations can make spoken commands difficult to distinguish. Belayer might hear a partner calling but remain unsure whether the request was TAKE or LOWER.

Hands-Free Interaction
Both members of a climbing partnership may have limited ability to operate a communication device. Climbers use their hands to maintain contact with the wall, while belayers manage the rope and belay device. A frequent climber, may find push-to-talk operation inconvenient during a demanding movement. The same interaction can add an unnecessary step for a belayer concentrating on rope handling.

Affordability
Climbing already requires investment in equipment, and communication between two partners introduces the cost of purchasing two devices. Student users may be particularly sensitive to this additional expense. They may value clear communication while questioning whether a dedicated device offers enough benefit to justify its price. In the dataset, only one of ten users would pay more than US$100 per device. This planning assumption highlights the importance of validating willingness to pay.

## 6. System-Level Diagrams

![1797050030364](image/FINAL_REPORT/1797050030364.png)

## 7. SRS Validation

The following summarizes the final software implementation and team-reported validation results against our SRS.

| Requirement                                                                                                                                                                                               | Test Method                                                                                                                                  | Result                                                                                                                                                                                                                                                                                                      |
| --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **SRS-01 — Local recognition.** CLIMBER shall [recognize LOWER, STOP, TAKE, and BEGIN](throat_2514/offline_calibration/firmware/src/main.c "Recognition implementation") and reject unsupported input. | Say each supported command multiple times.                                                                                                   | Recognition accuracy was approximately 80%.                                                                                                                                                                                                                                                                 |
| **SRS-02 — Nod confirmation.** CLIMBER shall send the previewed command only if [confirmed by a nod within three seconds](ble_demo/src/voice_confirmation.c "Nod confirmation implementation").        | Speak a command and nod after the preview lights up.                                                                                         | After the nod, CLIMBER sent the command and BELAYER received it.                                                                                                                                                                                                                                            |
| **SRS-03 — Human acknowledgment.** BELAYER shall let the user acknowledge the latest command with a button press.                                                                                  | Press D7 after BELAYER receives a command.                                                                                                   | CLIMBER lit its green LED when the [human ACK](ble_demo/src/main.c "Human ACK handler") arrived.                                                                                                                                                                                                                |
| **SRS-04 — Secure OTA.** Both units shall support signed BLE firmware updates.                                                                                                                     | Verify the image signature and [check the device version after the OTA update](image/README/1794239523868.png "Earlier OTA version screenshot"). | The signed image passed verification, and the device reported the target firmware version after the update.                                                                                                                                                                                                 |
| **SRS-05 — Fleet diagnostics.** Both units shall generate heartbeats for phone forwarding to Memfault.                                                                                             | Trigger heartbeats locally and check earlier cloud evidence.                                                                                 | Memfault displays device diagnostics such as [command counts](image/README/1794242224820.png "Memfault command metrics screenshot"), [power status](image/README/1794285023135.png "Memfault USB power status screenshot"), and [reboot reasons](image/README/1794240798942.png "Memfault reboot reasons screenshot"). |

Historical test records retain their original firmware versions; they should not be interpreted as measurements repeated on every final firmware build.

## 8. HRS Validation

| Requirement                                                                                                                                                                                        | Test Method                                     | Result                                                                                                                                                                |
| -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **HRS-01 — Platform and BLE.** Both XIAO boards shall run Zephyr and [communicate directly over BLE](ble_demo/validation/hil/2026-11-16/1.0.8-ack-test.log "Earlier 1.0.8 BLE delivery log").   | Send three different commands over BLE.      | BELAYER received **3/3** commands.                                                                                                                              |
| **HRS-02 — Sensing.** CLIMBER device shall capture throat vibration and detect nods.                                                                                                       | Record speech and perform a confirmation nod.   | The piezo sensor captured a [speech waveform](throat_2514/waveform_acquisition/validation/windows/waveform.png "Recorded speech waveform"), and the IMU detected the nod. |
| **HRS-03 — Feedback and controls.** Both units shall use RGB LEDs. BELAYER shall also [provide vibration and an ACK button](ble_demo/src/belayer_feedback.c "BELAYER feedback implementation"). | Run one command and press the BELAYER button.   | Both LEDs responded, BELAYER vibrated, and the button triggered a green ACK on CLIMBER.                                                                               |
| **HRS-04 — Removable mounting.** Both units shall mount removably on the helmet or helmet strap.                                                                                            | Attach and remove both units from their mounts. | Both units could be attached and removed.                                                                                                                             |

## 9. What parts of the project were successful, and why?

We integrated throat sensing, onboard recognition, nod confirmation, BLE transmission, and LED/vibration feedback into a complete two-device workflow. After calibration, the core functions operate without a computer or Internet connection, demonstrating standalone wearable operation. Firmware updates and Memfault diagnostics also improved system maintainability.

## 10. What parts did not go well, and why?

Throat-command recognition was less consistent than expected. Team observations suggest approximately 80% accuracy, with performance highly dependent on calibration samples and sensor placement. Contact pressure, sensor deformation and cable movement change the signal, while some words produce similar features. BLE connections can also become unstable when obstructed.

## 11. How would we change our development approach with limited time and money?

We would prioritize validating throat sensing and recognition. We would compare sensors with better performance and fit, collect labeled data across users, repeated placement and different movements, and then improve word segmentation, feature extraction and matching.

If template matching still proved insufficient, we would evaluate a more capable development board for a more complex speech-classification model. With limited time and money, we would first measure the benefits of sensor and algorithm improvements before committing to a hardware upgrade.

## 12. Would we change our system design after this development cycle?

We would retain the BLE communication, nod confirmation, and LED/vibration feedback, as these parts of the design generally meet our needs. The main changes would focus on throat sensing and recognition.

We would conduct more wearing trials to compare how neck position, contact pressure, attachment materials and mounting methods affect the signal. The goal is a comfortable, stable mounting structure that also reduces cable-motion interference. We would compare contact sensors in terms of sensitivity, noise, frequency response and consistency after repeated placement to select a more suitable sensor.

We would also spend more time optimizing acquisition and recognition, including complete-word segmentation, background-noise processing, feature extraction and matching. Testing across users, repeated placement and different movements would help reduce dependence on individual calibration quality and improve recognition consistency.

## 13. AI Disclosure

We used OpenAI Codex to build a set of tools for hardware-in-the-loop (HIL) testing. The tools automate Zephyr firmware builds and USB flashing once the board is in bootloader mode. They also drive Logic 2 waveform capture and decode GPIO timing markers for IMU sampling and gesture recognition.
