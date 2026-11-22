"""Logic 2 automation and offline GPIO timing analysis; no firmware writes."""
import argparse
import csv
import json
import math
import statistics
import sys
import threading
import time
from datetime import datetime, timezone
from pathlib import Path


def stats(values):
    if not values:
        return {"count": 0}
    ordered = sorted(values)
    return {"count": len(values), "min": min(values), "max": max(values),
            "mean": statistics.mean(values), "median": statistics.median(values),
            "p95": ordered[math.ceil(.95 * len(ordered)) - 1],
            "stddev": statistics.pstdev(values)}


def read_edges(path, channels):
    """Parse Logic 2 change-only CSV, not uniformly sampled data.

    A capture beginning high has an unknown rise and is excluded from widths.
    A capture ending high has an unknown fall and is excluded as well.
    """
    result = {c: {"rises": [], "pulses": [], "clipped_start": False,
                  "clipped_end": False} for c in channels}
    previous = None
    starts = {c: None for c in channels}
    last_time = None
    with Path(path).open(encoding="utf-8-sig", newline="") as source:
        reader = csv.DictReader(source)
        required = ["Time [s]"] + [f"Channel {c}" for c in channels]
        if not reader.fieldnames or any(k not in reader.fieldnames for k in required):
            raise ValueError(f"Expected CSV columns: {required}; got {reader.fieldnames}")
        for row in reader:
            t = float(row["Time [s]"])
            if not math.isfinite(t) or t < 0 or (last_time is not None and t < last_time):
                raise ValueError("CSV timestamps must be finite, nonnegative and ordered")
            state = {c: int(row[f"Channel {c}"]) for c in channels}
            if any(v not in (0, 1) for v in state.values()):
                raise ValueError("Digital channel values must be 0 or 1")
            if previous is None:
                for c in channels:
                    result[c]["clipped_start"] = bool(state[c])
            else:
                for c in channels:
                    if state[c] == previous[c]:
                        continue
                    if state[c]:
                        result[c]["rises"].append(t)
                        starts[c] = t
                    elif starts[c] is not None:
                        if t <= starts[c]:
                            raise ValueError("Zero or negative pulse width")
                        result[c]["pulses"].append({"start_s": starts[c], "width_ms": (t-starts[c])*1000})
                        starts[c] = None
            previous, last_time = state, t
    if previous is None:
        raise ValueError("CSV contains no digital data rows")
    for c in channels:
        result[c]["clipped_end"] = bool(previous[c])
        result[c]["last_time_s"] = last_time
    return result


def decode_combined(pulses, capture_end, layout="combined"):
    # The same 20 ms frame gap is used by both firmware generations.
    # Select the layout explicitly: a 20 ms suffix has different meanings.
    if layout == "coded":
        codes = {10: ("wake_recognized", None),
                 20: ("command_recognized", "TAKE"),
                 30: ("command_recognized", "SLACK"),
                 40: ("command_recognized", "LOWER"),
                 50: ("command_recognized", "SAFE")}
        tolerance = 3
        suffix_check_seconds = .080
    elif layout == "combined":
        codes = {20: ("wake_recognized", None), 40: ("command_recognized", None)}
        tolerance = 4
        suffix_check_seconds = .070
    else:
        raise ValueError(f"Unknown combined marker layout: {layout}")
    decoded=[]
    index=0
    while index<len(pulses):
        process=pulses[index]
        end=process["start_s"]+process["width_ms"]/1000
        item={**process, "kind": "attempt_unknown", "outcome":
              "no_success_suffix" if capture_end-end>=suffix_check_seconds else "capture_ended_before_suffix_check"}
        if index+1<len(pulses):
            suffix=pulses[index+1]
            gap=(suffix["start_s"]-end)*1000
            width=suffix["width_ms"]
            if 15 <= gap <= 25:
                for nominal, (kind, command) in codes.items():
                    if abs(width - nominal) <= tolerance + 1e-6:
                        item.update(kind=kind, command=command, outcome="recognized",
                                    suffix_ms=width, gap_ms=gap)
                        index += 1
                        break
        decoded.append(item)
        index+=1
    return decoded


def analyze(path, sample_channel=0, event_channel=1, period_ms=20., tolerance_ms=5.,
            evidence="unverified", expected_wakes=None, expected_commands=None, command_channel=None,
            marker_layout=None):
    layout=marker_layout or ("process" if command_channel is not None else "legacy")
    channels=[sample_channel, event_channel] + ([] if command_channel is None else [command_channel])
    edges = read_edges(path, channels)
    samples, events = edges[sample_channel], edges[event_channel]
    periods = [(b-a)*1000 for a, b in zip(samples["rises"], samples["rises"][1:])]
    outliers = sum(abs(p-period_ms) > tolerance_ms + 1e-6 for p in periods)
    event_pulses = []
    for pulse in events["pulses"]:
        width = pulse["width_ms"]
        # Timing candidates only: blocking code may stretch a wake marker.
        kind = "wake_attempt" if command_channel is not None else "wake_candidate" if 30 <= width <= 75 else "command_candidate" if 80 <= width <= 140 else "unclassified"
        event_pulses.append({**pulse, "channel": event_channel, "kind": kind})
    if command_channel is not None:
        event_pulses += [{**p, "channel": command_channel, "kind": "command_attempt"}
                         for p in edges[command_channel]["pulses"]]
    event_pulses.sort(key=lambda p: p["start_s"])
    if layout in ("combined", "coded"):
        event_pulses=[{**p,"channel":event_channel} for p in
                      decode_combined(events["pulses"],edges[event_channel]["last_time_s"],layout)]
    wakes = sum(p["kind"] in ("wake_candidate", "wake_attempt", "wake_recognized") for p in event_pulses)
    commands = sum(p["kind"] in ("command_candidate", "command_attempt", "command_recognized") for p in event_pulses)
    checks = {"at_least_10_read_intervals": len(periods) >= 10,
              "read_intervals_within_selected_tolerance": bool(periods) and outliers == 0}
    if expected_wakes is not None:
        checks["expected_wake_candidate_count"] = wakes == expected_wakes
    if expected_commands is not None:
        checks["expected_command_candidate_count"] = commands == expected_commands
    warnings = []
    if not periods:
        warnings.append("No measurable D0 periods: check channel mapping, wiring, firmware and capture duration.")
    if any(edges[c]["clipped_start"] or edges[c]["clipped_end"] for c in edges):
        warnings.append("Capture-boundary pulses were clipped and excluded from complete widths/counts.")
    if evidence != "hardware":
        warnings.append("Not hardware-verified evidence; do not use this report as measured board performance.")
    return {"evidence": evidence, "source_csv": str(Path(path).resolve()),
            "layout": layout,
            "channels": {"sample": sample_channel, "event": event_channel, "command": command_channel},
            "timing_criteria": {"target_period_ms": period_ms, "tolerance_ms": tolerance_ms,
                                "note": "Configurable initial criterion, not a course-specified tolerance."},
            "sample_interval_ms": stats(periods),
            "sample_high_width_ms": stats([p["width_ms"] for p in samples["pulses"]]),
            "intervals_outside_tolerance": outliers,
            "wake_candidates": wakes, "command_candidates": commands,
            "recognized_commands": {name: sum(p.get("command") == name for p in event_pulses)
                                    for name in ("TAKE", "SLACK", "LOWER", "SAFE")},
            "event_pulses": event_pulses, "checks": checks, "warnings": warnings,
            "wake_process_ms": stats([p["width_ms"] for p in event_pulses if p["kind"] in ("wake_attempt","wake_recognized")]),
            "command_process_ms": stats([p["width_ms"] for p in event_pulses if p["kind"] in ("command_attempt","command_recognized")]),
            "attempts_without_confirmed_success": sum(p["kind"]=="attempt_unknown" for p in event_pulses),
            "limitations": ["D0 marks read attempts, including failures, not successful conversions or I2C correctness.",
                           "Process pulse durations include movements, dwell, return and pauses, not pure computation or physical onset latency.",
                           "Combined/coded layouts require a 20ms gap and a complete suffix for local success. Coded: wake10/TAKE20/SLACK30/LOWER40/SAFE50ms; combined: wake20/command40ms.",
                           "Process layout pulses include rejected/cancelled attempts; correlate TIMING END result with serial logs before calling them successful.",
                           "Only the coded layout identifies individual commands from GPIO; BLE delivery and human ACK require separate evidence. Legacy D1 uses width candidates only.",
                           "Physical angle, dwell accuracy and false recognition need independent stimuli/test labels."]}


def save_report(report, directory):
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "report.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    lines = ["# GPIO timing report", "", f"Evidence: **{report['evidence']}**", "",
             "| Metric | Value |", "|---|---|"]
    for label, key in [("Read interval (ms)", "sample_interval_ms"), ("Read high width (ms)", "sample_high_width_ms")]:
        lines.append(f"| {label} | {json.dumps(report[key])} |")
    lines += [f"| Out-of-tolerance intervals | {report['intervals_outside_tolerance']} |",
              f"| Wake candidates/attempts | {report['wake_candidates']} |",
              f"| Command candidates/attempts | {report['command_candidates']} |"]
    if report.get("layout") in ("process","combined","coded"):
        lines += [f"| Wake attempt duration (ms) | {json.dumps(report['wake_process_ms'])} |",
                  f"| Command attempt duration (ms) | {json.dumps(report['command_process_ms'])} |",
                  "", "Attempt counts and duration statistics include cancellations; inspect serial results."]
        if report["layout"] in ("combined", "coded"):
            lines[-1]="Combined duration statistics include only processes with confirmed success suffixes."
            lines += [f"Attempts without confirmed success: {report['attempts_without_confirmed_success']}"]
    if report.get("layout") == "coded":
        lines += ["", "## Recognized commands", "", "| Command | Count |", "|---|---|"]
        lines += [f"| {name} | {count} |" for name, count in report["recognized_commands"].items()]
        lines += ["", "| Start (s) | Result | Process (ms) | Suffix (ms) |",
                  "|---|---|---|---|"]
        for pulse in report["event_pulses"]:
            label = pulse.get("command") or pulse["kind"]
            suffix = pulse.get("suffix_ms")
            suffix_text = f"{suffix:.3f}" if suffix is not None else ""
            lines.append(f"| {pulse['start_s']:.6f} | {label} | {pulse['width_ms']:.3f} | {suffix_text} |")
    lines += ["", "## Selected checks", ""]
    lines += [f"- {key}: {'PASS' if value else 'FAIL'}" for key, value in report["checks"].items()]
    lines += ["", "## Warnings and limits", ""]
    lines += [f"- {value}" for value in report["warnings"] + report["limitations"]]
    (directory / "report.md").write_text("\n".join(lines)+"\n", encoding="utf-8")


class SerialLog:
    """Optional independent host-clock log; does not claim clock sync to Saleae."""
    def __init__(self, port, directory):
        self.port, self.directory = port, directory
        self.stop = threading.Event()
        self.failure = None
        self.lines = 0

    def __enter__(self):
        import serial
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=.1, write_timeout=1)
        self.serial.dtr = False
        self.serial.rts = False
        self.serial.port = self.port
        try:
            self.serial.open()
            self.serial.write(b"/imu stream off\n/status\n/imu diag\n/imu\n")
            self.file = (self.directory / "serial.jsonl").open("w", encoding="utf-8")
        except Exception:
            self.serial.close()
            raise
        self.origin = time.monotonic()
        self.worker = threading.Thread(target=self.read, daemon=True)
        self.worker.start()
        return self

    def read(self):
        try:
            while not self.stop.is_set():
                line = self.serial.readline()
                if line:
                    self.file.write(json.dumps({"host_elapsed_s": time.monotonic()-self.origin,
                                                "text": line.decode("utf-8", errors="replace")})+"\n")
                    self.file.flush()
                    self.lines += 1
        except Exception as exc:
            self.failure = str(exc)

    def __exit__(self, *_):
        self.stop.set()
        self.worker.join(timeout=2)
        self.serial.close()
        self.file.close()


def get_manager(args):
    try:
        from saleae import automation
    except ImportError as exc:
        raise RuntimeError("Install hil/requirements.txt into your HIL Python environment") from exc
    if args.launch:
        return automation.Manager.launch(application_path=args.logic_path, port=args.port, connect_timeout_seconds=30)
    return automation.Manager.connect(port=args.port, connect_timeout_seconds=5)


def collect(args):
    from contextlib import nullcontext
    from saleae import automation
    with get_manager(args) as manager:
        devices = manager.get_devices(include_simulation_devices=args.demo)
        if args.command == "probe":
            print(json.dumps({"app_version": manager.get_app_info().app_version,
                              "devices": [{"id": d.device_id, "type": d.device_type.name,
                                           "simulation": d.is_simulation} for d in devices]}, indent=2))
            return
        channels=[args.sample_channel, args.event_channel]
        if args.layout=="process":
            channels.append(args.command_channel)
        candidates = [d for d in devices if d.is_simulation == args.demo and
                      (args.device_id is None or d.device_id == args.device_id)]
        if len(candidates) != 1:
            raise ValueError(f"Expected exactly one {'simulation' if args.demo else 'real'} device; found {len(candidates)}. Use probe/--device-id. No real device: simulation is never selected implicitly.")
        device = candidates[0]
        output = Path(args.output).resolve()
        output.mkdir(parents=True, exist_ok=False)
        metadata = {"started_utc": datetime.now(timezone.utc).isoformat(),
                    "evidence": "simulation" if args.demo else "hardware", "device_id": device.device_id,
                    "device_type": device.device_type.name, "logic_version": manager.get_app_info().app_version,
                    "sample_channel": args.sample_channel, "event_channel": args.event_channel,
                    "command_channel": args.command_channel if args.layout=="process" else None,
                    "marker_layout": args.layout,
                    "digital_sample_rate": args.rate, "duration_s": args.seconds,
                    "serial_port": args.serial_port, "operator_note": args.note}
        metadata_path = output / "session.json"
        metadata_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")
        try:
            settings = dict(enabled_digital_channels=channels, digital_sample_rate=args.rate)
            if args.threshold is not None:
                settings["digital_threshold_volts"] = args.threshold
            logger = SerialLog(args.serial_port, output) if args.serial_port else nullcontext()
            with logger as serial_log:
                with manager.start_capture(device_id=device.device_id,
                        device_configuration=automation.LogicDeviceConfiguration(**settings),
                        capture_configuration=automation.CaptureConfiguration(
                            capture_mode=automation.TimedCaptureMode(duration_seconds=args.seconds))) as capture:
                    print(f"CAPTURING {metadata['evidence']}: {args.seconds}s; perform your labeled test now.", flush=True)
                    capture.wait()
                    capture.save_capture(str(output / "capture.sal"))
                    capture.export_raw_data_csv(str(output), digital_channels=channels)
            if serial_log:
                metadata["serial_lines"] = serial_log.lines
                if serial_log.failure or not serial_log.lines:
                    metadata["serial_error"] = serial_log.failure or "No serial data received"
                    raise RuntimeError(f"Capture saved but serial logging failed: {metadata['serial_error']}")
            report = analyze(output / "digital.csv", args.sample_channel, args.event_channel,
                             args.period_ms, args.tolerance_ms, metadata["evidence"],
                             args.expected_wakes, args.expected_commands,
                             args.command_channel if args.layout=="process" else None, args.layout)
            save_report(report, output)
            metadata["status"] = "capture_and_report_saved"
        except Exception as exc:
            metadata["status"] = "error"
            metadata["error"] = str(exc)
            raise
        finally:
            metadata_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")
        print(f"Saved {output}; review report.md (not an overall feature pass).")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("probe", "capture", "analyze"):
        p = sub.add_parser(name)
        if name != "analyze":
            p.add_argument("--launch", action="store_true", help="Launch Logic; this owned instance closes after the command")
            p.add_argument("--logic-path", default=r"C:\Program Files\Logic\Logic.exe")
            p.add_argument("--port", type=int, default=10430)
            p.add_argument("--demo", action="store_true", help="Explicit simulation only; never hardware evidence")
        if name != "probe":
            p.add_argument("--output", required=True, help="Capture requires a new directory")
            p.add_argument("--sample-channel", type=int, default=0)
            p.add_argument("--event-channel", type=int, default=1)
            p.add_argument("--command-channel", type=int, default=2)
            p.add_argument("--layout", choices=["coded", "combined", "process", "legacy"], default="coded",
                           help="coded=imu13 command-specific suffixes; combined=imu10-12; process=imu9 D1/D2; legacy=imu8 fixed pulses")
            p.add_argument("--period-ms", type=float, default=20.)
            p.add_argument("--tolerance-ms", type=float, default=5.)
            p.add_argument("--expected-wakes", type=int)
            p.add_argument("--expected-commands", type=int)
        if name == "capture":
            p.add_argument("--device-id")
            p.add_argument("--seconds", type=float, default=15.)
            p.add_argument("--rate", type=int, default=1_000_000)
            p.add_argument("--threshold", type=float, help="Only for hardware supporting selectable threshold")
            p.add_argument("--serial-port", help="Optional console; close VS Code Serial Monitor first")
            p.add_argument("--note", default="")
        if name == "analyze":
            p.add_argument("--csv", required=True)
            p.add_argument("--evidence", choices=["hardware", "simulation", "unverified"], default="unverified")
    args = parser.parse_args()
    if args.command != "probe":
        channels=[args.sample_channel,args.event_channel]+([args.command_channel] if args.layout=="process" else [])
        if len(set(channels))!=len(channels) or min(channels) < 0:
            parser.error("Use two distinct nonnegative digital channels")
        if not math.isfinite(args.period_ms) or args.period_ms <= 0 or not math.isfinite(args.tolerance_ms) or args.tolerance_ms < 0:
            parser.error("Use a positive target period and nonnegative tolerance")
        if any(v is not None and v < 0 for v in (args.expected_wakes, args.expected_commands)):
            parser.error("Expected event counts cannot be negative")
    if args.command == "capture" and (not math.isfinite(args.seconds) or not 0 < args.seconds <= 60 or args.rate <= 0):
        parser.error("Use duration 0<seconds<=60 and positive sample rate")
    try:
        if args.command == "analyze":
            report = analyze(args.csv, args.sample_channel, args.event_channel, args.period_ms,
                             args.tolerance_ms, args.evidence, args.expected_wakes, args.expected_commands,
                             args.command_channel if args.layout=="process" else None, args.layout)
            save_report(report, args.output)
            print(json.dumps(report, indent=2))
        else:
            collect(args)
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
