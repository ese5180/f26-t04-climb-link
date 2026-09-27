# ESE5180: IoT Venture

**Team Number: T04**

**Team Name: Deepsick**

| Team Member Name | Email Address                |
| ---------------- | ---------------------------- |
| Silin Chen       | chen47@engineering.upenn.edu |
| Yuyue Cao        | [Email 2]                    |
| Robert Zhang     | mianjunz@engineering.upenn.edu|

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

### Security Requirements Specification

### Hardware Requirements Specification

### Software Requirements Specification
