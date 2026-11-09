# Fleet evidence images

The conversation screenshots were visible in chat but were not available as
local image files when the README was prepared. No screenshots were fabricated.
The root README currently uses visible pending-image notes, not broken links.

Save/upload the original screenshots with these names, then replace each note
with `![Short caption](image/fleet/FILENAME.png)` in the root README:

| Filename | Screenshot from the session |
|---|---|
| ota-phone.png | iPhone OTA Update Available dialog, version 1.0.6, 306 kB |
| ota-version.png | Cloud Devices table, serial 4ACA5CAC462F1B76, version 1.0.6 |
| coredump.png | Issues list: Assert at fleet_command, Assert, firmware 1.0.4, one trace |
| reboots.png | Reboots table showing User Reset and Pin Reset |
| power.png | Timeline: climb_usb_vbus_present, value 1 |
| default-metrics.png | Timeline: AllTasksCpuUsage, approximately 1.96M |
| business-metric.png | Timeline: climb_commands_received, nonzero point; prefer tooltip showing 2 |

Additional outstanding evidence: serial 1.0.6 / Confirmed and a successful
post-update business command. The session established 1.0.6 / Trial and cloud
version reporting, not final confirmation/retention.
