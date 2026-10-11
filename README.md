# ESE5180: IoT Venture

**Team Number: T04**

**Team Name: Deepsick**

| Team Member Name | Email Address                  |
| ---------------- | ------------------------------ |
| Silin Chen       | chen47@engineering.upenn.edu   |
| Yuyue Cao        | yuyuecao@engineering.upenn     |
| Robert Zhang     | mianjunz@engineering.upenn.edu |

**GitHub Repository URL: [github.com/ese5180/ESE5180_IoT_venture_T04_Deepsick.git](https://github.com/ese5180/ESE5180_IoT_venture_T04_Deepsick.git)**

## Concept Development

### Product Function

Our product is a **non-invasive** IoT monitoring system designed to **detect the real-time operating status of washers in shared laundry facilities**, including whether a machine is idle, running, or finished with laundry still waiting to be collected. The system wirelessly uploads washer status to an online platform so hotel guests can check availability remotely and avoid unnecessary trips to the laundry room. It also helps hotel operators improve laundry-room management and equipment utilization, while remaining applicable to other shared laundry environments such as apartments, dormitories, and laundromats.

**NON-INVASIVE**: The device can be externally installed without modifying the washer, accessing its internal electronics, or relying on proprietary machine interfaces. This allows easier deployment across different washer brands while reducing installation complexity and maintenance risk.

### Target Market & Demographics

### 1. Who will be using your product?

The primary users are guests staying at hotels that provide shared self-service laundry facilities. Guests can remotely check the operating status of a washer and avoid unnecessary trips to the laundry room.

Hotel staff and property managers are secondary users. They can monitor washer utilization and improve the management of shared laundry facilities.

### 2. Who will be purchasing your product?

The primary customers are hotel owners, operators, and property-management companies that operate hotels with guest laundry facilities.

The proposed business model is a one-time hardware purchase for each washer, with an optional software subscription. The optional software subscription provides hotel operators with cloud-based monitoring, washer utilization rates, peak usage periods, historical usage trends, average idle time after cycle completion, and multi-property fleet management.

### 3. Where in the world would you deploy your product?

The initial target market is the United States, focusing on non-luxury hotels that provide shared self-service laundry facilities.

Future expansion could include Canada, Europe, and Asia-Pacific, as well as other shared-laundry environments such as dormitories and apartment buildings.

### 4. How large is the market you're targeting?

The United States has more than 64,000 lodging properties and approximately 5.7 million guest rooms, according to the American Hotel & Lodging Association.

Because no public dataset specifically tracks hotels with self-service guest laundry, we conservatively assume that approximately 30% of U.S. hotel properties fit our target profile. Assuming an average of 3 washers per property, this represents approximately:

19,000 target hotels

57,000 addressable washers

At an estimated hardware price of $60 per washer, the initial hardware market opportunity is approximately $3.4 million, with additional recurring revenue potential from optional cloud software subscriptions.

### 5. How much of that market do you expect to capture?

We estimate an initial U.S. addressable hardware market of approximately $3–4 million.

If we capture approximately 1–3% of this market during the first 3–5 years of commercialization, this corresponds to approximately $35,000–$100,000 in hardware revenue, or roughly 600–1,700 monitored washers.

### 6. What competitors are already in the space?

CSC ServiceWorks / LaundryView – provides remote machine availability, cycle tracking, notifications, and laundry management.

Speed Queen Insights – provides connected washer status, remaining cycle time, completion alerts, and operational analytics.

WASH Connect – provides machine availability, mobile payment, cycle monitoring, and service management.

Differentiator: Our product is designed as a low-cost, non-invasive, brand-agnostic, and easy-to-deploy monitoring device that can be externally installed on existing hotel washers without accessing the washer’s internal electronics or payment system. In addition to real-time washer status for guests, the system can provide optional cloud-based utilization analytics for hotel operators.

### Stakeholders

**Our primary stakeholder is Ms. Li, a hotel operator who manages an approximately 80-room business and resort hotel with a shared self-service laundry room containing four washers.Based on her operating experience, several design considerations are especially important:

1. Real-time availability is useful for guests. In shared laundry rooms, guests may arrive only to find that all washers are occupied or that a completed load has not yet been removed. Similar issues are frequently reported in hotel and shared-laundry environments, where finished clothes can continue blocking limited machines.
2. The device should be easy to deploy across different washer brands. A non-invasive external sensor avoids modifying washer electronics or depending on proprietary machine interfaces, reducing installation complexity and making the system easier to maintain.
3. The system should distinguish between idle, running, and finished-but-not-collected states. The last state is operationally important because a completed washer can still remain unavailable to the next guest.
4. Reliability should take priority over unnecessary features. Incorrect status information would quickly reduce guest trust, so robust state detection is more important than adding many secondary functions.
5. Usage analytics could provide value to hotel operators. Washer utilization, peak usage periods, historical trends, and pickup delays could help managers evaluate whether current laundry capacity is sufficient and improve operations. Commercial hotel-laundry platforms already use real-time machine utilization and historical data for operational decision-making.
6. Low cost and simple maintenance are important for deployment at scale. Because multiple devices may be installed across one or more hotel properties, the system should be inexpensive and easy to replace without disrupting existing laundry operations.

This feedback supports our current direction of a low-cost, non-invasive washer monitoring device that provides real-time status information for guests and optional cloud-based utilization analytics for hotel operators.**

### System-Level Diagrams

![1790557199528](image/README/1790557199528.png)

![1790557213926](image/README/1790557213926.png)

![1790557232456](image/README/1790557232456.png)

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
Each device shall use a microcontroller capable of acquiring sensor data, performing local command classification, controlling user feedback, and managing wireless communication.

HRS-02 — Direct wireless communication
The devices shall support low-latency, direct device-to-device communication without requiring a phone, cellular service, cloud connection, or local network during use.

HRS-03A — Throat-vibration input
The throat-sensing option shall use a contact microphone, piezoelectric sensor, or similar sensor to detect speech-related throat vibrations.

HRS-03B — Facial-motion input
The facial-motion option shall use a sensor capable of detecting deliberate jaw, bite, cheek, or lower-face movements.

HRS-03C — Head-gesture input
The head-gesture option shall use an IMU to detect intentional head movements.

HRS-04 — User feedback
Each device shall include a vibration actuator and an LED indicator for command and system-status feedback.

HRS-05 — Power
Each device shall operate from a rechargeable low-voltage battery.

HRS-06 — Mounting
All components shall attach securely and removably to the helmet or helmet strap without affecting helmet fit or normal climbing activity.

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
The software shall collect input data from the selected throat-vibration, facial-motion, or head-gesture sensor.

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
The receiving user shall be able to send an acknowledgement back to the sender.
