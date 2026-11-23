# waveform_acquisition

XIAO throat-sensor acquisition and experimental personal LOWER matching.

See [中文交接文档](HANDOFF_中文.md) for setup, wiring, window controls, calibration, data locations and limitations.

## Run on macOS

```sh
python3 -m venv .venv
.venv/bin/python -m pip install numpy scipy matplotlib pyserial
.venv/bin/python live_waveform.py --cutoff 1000 --window 5
# Close the voltage window before opening LOWER:
.venv/bin/python live_lower.py --cutoff 1000 --window 5
```

Use one window at a time. `Live_Waveform.command` and `Live_Lower.command` are double-click launchers. The LOWER window uses one manually recorded template and a provisional distance threshold of 0.160. It does not transmit commands.

Raw recordings: `data/`. Current calibration: `templates/sessions/current_bank.json`. Original LOWER samples: `templates/lower_personal_v1/`.

Firmware: `src/main.c`, `app.overlay`, `prj.conf`, `CMakeLists.txt`. `build.sh` requires the local Nordic NCS 3.4.0 toolchain; build output is regenerated and ignored by Git. Opening the GUI does not flash firmware.

`.venv/` is local only and must be recreated on another machine.
