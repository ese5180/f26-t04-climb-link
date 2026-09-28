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

### Security Requirements Specification

## Overview

The system shall fail safely when machine status cannot be determined and shall remain secure and physically stable in a hotel laundry-room environment.

## Requirements

SEC-01 — Offline-device handling
The cloud service shall classify a monitoring node as OFFLINE when it does not receive a valid status message or heartbeat within the configured timeout. An offline washing machine shall not be displayed as AVAILABLE.

SEC-02 — Unknown-state handling
The monitoring node shall report UNKNOWN when required sensor data is missing, invalid, contradictory, or unstable. A machine in the UNKNOWN state shall not be displayed as AVAILABLE.

SEC-03 — Water and moisture resistance
All externally mounted electronic components shall be enclosed and positioned to resist water splashes, condensation, and moisture expected in a hotel laundry-room environment.

SEC-04 — Installation stability
All sensors, magnets, enclosures, load-cell assemblies, and cables shall remain securely attached during normal washing-machine operation and vibration. The installation shall not obstruct the washer door, interfere with the original locking mechanism, reduce the stability of the machine, or create a tripping hazard.

### Hardware Requirements Specification

## 1. Overview

The system shall be a non-invasive monitoring device for existing hotel washing machines. It shall determine the operating and availability status of a washing machine without modifying the machine’s internal electronics, drum, door lock, or mains-voltage wiring.

## 2. Definitions

* IMU: Inertial Measurement Unit used to measure washing-machine vibration.
* Load cell: A force sensor used to measure changes in the total weight supported by the washing machine.
* Hall-effect sensor: A magnetic sensor used with an external magnet to detect whether the washing-machine door is open or closed.
* Non-invasive: Installed without opening or electrically modifying the washing machine.
* Monitoring node: The sensing, processing, and wireless communication hardware installed on one washing machine.

## 3. Hardware Requirements

HRS-01 — Processing platform
The monitoring node shall use a microcontroller capable of running Zephyr RTOS and processing data from the selected sensors.

HRS-02 — Wireless connectivity
The monitoring node shall include Wi-Fi connectivity, either directly or through a dedicated wireless gateway, to transmit washing-machine status to a cloud service.

HRS-03 — Operating-state sensor
The monitoring node shall include a three-axis IMU mounted externally on the washing machine to measure vibration and determine whether the machine is operating.

HRS-04A — Weight-based availability sensor
If the weight-based design is selected, the system shall include externally installed load cells capable of measuring changes in the total weight supported by the washing machine. The load-cell assembly shall have sufficient rated capacity to support the washing machine, water, laundry, and expected dynamic loading.

HRS-04B — Door-based availability sensor
If the door-based design is selected, the system shall include an externally mounted Hall-effect sensor and magnet capable of detecting the open and closed positions of the washing-machine door.

HRS-05 — Non-invasive installation
All sensors, processing hardware, power connections, and communication hardware shall be installed outside the washing machine. The system shall not require access to the washer drum, internal wiring, internal door-lock mechanism, or mains-voltage conductors.

HRS-06 — Sensor fault detection
The monitoring node shall provide sufficient sensor-health information for the firmware to detect loss of communication with the IMU and the selected availability sensor.

### Software Requirements Specification

## 1. Overview

The firmware shall determine the washing machine’s state from external sensor data and transmit the resulting state over Wi-Fi to a cloud service. Users shall be able to remotely view the current state of each monitored washing machine.

## 2. Definitions

The system shall support the following user-visible states:

* AVAILABLE: The machine is considered available for a new user.
* OCCUPIED: Laundry is inferred to be inside the machine, but the machine is not currently operating. This state applies primarily to the weight-based implementation.
* RUNNING: The machine is actively operating.
* COMPLETED: The wash cycle has ended, but the system has not yet detected the event required to return the machine to AVAILABLE.
* UNKNOWN: Sensor data is missing, invalid, contradictory, or unstable.
* OFFLINE: The monitoring node is no longer communicating with the cloud service.

## 3. Software Requirements

SRS-01 — Running-state detection
The firmware shall classify the washing machine as RUNNING when the IMU detects vibration matching the experimentally established washing-machine operating profile for at least 10 consecutive seconds.

SRS-02 — Completion detection
After the machine has entered the RUNNING state, the firmware shall classify it as COMPLETED when the measured vibration remains below the experimentally established operating threshold for at least 60 consecutive seconds.

SRS-03A — Weight-based availability classification
If the weight-based design is selected, the firmware shall classify the machine as AVAILABLE only when:

1. The machine is not operating;
2. The measured weight has remained stable for at least 30 consecutive seconds; and
3. The measured weight is within the experimentally established empty-machine tolerance.

If the machine has stopped operating but the stable measured weight remains above the empty-machine threshold, the firmware shall classify the machine as COMPLETED or OCCUPIED.

SRS-03B — Door-based availability classification
If the door-based design is selected, the firmware shall classify the machine as AVAILABLE when:

1. The machine has previously entered the COMPLETED state; and
2. The door sensor subsequently detects a valid transition from CLOSED to OPEN.

The system shall not require the door to be closed again before reporting the machine as AVAILABLE.

SRS-04 — Door-event validation
The firmware shall recognize a door-opening event only when the Hall-effect sensor transitions from CLOSED to OPEN and remains in the OPEN state for at least 500 milliseconds.

A door-opening event detected before the completion of a wash cycle shall not be interpreted as laundry removal.

SRS-05 — Cloud reporting
The system shall transmit the following information to the cloud service within 10 seconds of a confirmed state transition:

* Machine identifier;
* Current machine state;
* State-change timestamp;
* Sensor-health status;
* Firmware version.

SRS-06 — Remote status display
The cloud application shall display the latest confirmed state of each washing machine to authorized users. The displayed state shall be updated within 10 seconds of receiving a valid status message from the monitoring node.

SRS-07 — Offline detection
The cloud application shall classify a monitoring node as OFFLINE if it does not receive a status message or heartbeat within the configured heartbeat timeout.

An offline machine shall not be displayed as AVAILABLE.

SRS-08 — Invalid-state handling
The firmware shall classify the machine as UNKNOWN rather than AVAILABLE when:

* Required sensor data is missing or invalid;
* The sensor readings remain unstable beyond the configured timeout;
* The IMU or selected availability sensor reports a fault; or
* The observed sensor sequence does not correspond to a valid state transition.
