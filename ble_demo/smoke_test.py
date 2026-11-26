#!/usr/bin/env python3
"""Exercise real BLE via two USB serial consoles; requires pyserial.
Usage: python3 smoke_test.py CENTRAL_PORT PERIPHERAL_PORT
"""
import sys
import time
import serial
import codecs

if len(sys.argv) != 3:
    raise SystemExit("Usage: smoke_test.py CENTRAL_PORT PERIPHERAL_PORT")
ports = []
try:
    for name in sys.argv[1:]:
        # Set modem lines before opening; testing must not request a reset.
        port = serial.Serial(port=None, baudrate=115200, timeout=0.05, write_timeout=2)
        port.dtr = False
        port.rts = False
        port.port = name
        port.open()
        ports.append(port)
except Exception:
    for port in ports:
        port.close()
    raise
logs = ["", ""]
decoders = [codecs.getincrementaldecoder("utf-8")(errors="replace") for _ in ports]

def pump(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        for i, p in enumerate(ports):
            data = decoders[i].decode(p.read(p.in_waiting or 1))
            if data:
                logs[i] += data
                print(f"[{i}] {data}", end="", flush=True)

def send(i, line):
    # Bound USB writes so a disconnected/stalled console fails instead of
    # hanging the test. A successful serial write is not a BLE delivery ACK.
    ports[i].write((line + "\n").encode())

def require(i, text, start=0):
    assert text in logs[i][start:], f"Port {i}: missing {text!r}"

def require_receipt(sender, starts):
    # Current transport exposes pending, not an ACK event. Require a successful
    # send AND peer reception in the caller, then reject all ways pending can
    # clear without an ACK. This is device receipt, never a human confirmation.
    send(sender, "/status")
    pump(.3)
    require(sender, "pending=0", starts[sender])
    for i in range(2):
        recent = logs[i][starts[i]:]
        for failure in ("DELIVERY_UNKNOWN", "DELIVERY_REPLY failed", "send failed", "DISCONNECTED", "REJECTED"):
            assert failure not in recent, f"Port {i}: {failure} during delivery"

try:
    pump(3)
    for i in range(2):
        start = len(logs[i])
        send(i, "/status")
        pump(.5)
        require(i, "role=" + ("central" if i == 0 else "peripheral"), start)
        require(i, "link=READY", start)
        require(i, "current device id: " + ("CLIMBER" if i == 0 else "BELAYER"), start)
        require(i, "self=" + ("CLIMBER" if i == 0 else "BELAYER"), start)
        require(i, "partner=" + ("BELAYER" if i == 0 else "CLIMBER"), start)
    for sender in range(2):
        for text in ("1234", "hello world!", "status", "disconnect", "C,1,STOP", "中文测试", "x"*14, "y"*15, "Z"*160):
            starts = [len(s) for s in logs]
            send(sender, text)
            pump(1.2)
            require(sender, f"ID:{'CLIMBER' if sender == 0 else 'BELAYER'} data {text} sent", starts[sender])
            require(1-sender, f"received data {text} from={'CLIMBER' if sender == 0 else 'BELAYER'}\r\n", starts[1-sender])
            require_receipt(sender, starts)
    for sender in range(2):
        for number, command in enumerate(("TAKE", "SLACK", "STOP", "LOWER", "SAFE", "BEGIN"), 1):
            starts = [len(s) for s in logs]
            send(sender, str(number))
            pump(.7)
            require(sender, f"ID:{'CLIMBER' if sender == 0 else 'BELAYER'} command {command} sent input={number}", starts[sender])
            require(1-sender, f"ID:{'BELAYER' if sender == 0 else 'CLIMBER'} received command {command} input={number} from={'CLIMBER' if sender == 0 else 'BELAYER'}", starts[1-sender])
            assert "received data" not in logs[1-sender][starts[1-sender]:]
            require_receipt(sender, starts)
        for line, expected in (("/send 1", "1"), ("TAKE", "TAKE"), ("7", "7"), ("/send 6", "6"), ("/send /status", "/status")):
            starts = [len(s) for s in logs]
            send(sender, line)
            pump(.7)
            require(sender, f"data {expected} sent", starts[sender])
            require(1-sender, f"received data {expected} from={'CLIMBER' if sender == 0 else 'BELAYER'}\r\n", starts[1-sender])
            assert "received command" not in logs[1-sender][starts[1-sender]:]
            require_receipt(sender, starts)
    starts = [len(s) for s in logs]
    send(0, "x"*161)
    pump(.5)
    require(0, "INPUT rejected", starts[0])
    assert "received data" not in logs[1][starts[1]:], "Oversized line was transmitted"
    starts = [len(s) for s in logs]
    send(0, "/disconnect")
    pump(8)
    for i in range(2):
        require(i, "DISCONNECTED", starts[i])
        require(i, "pair device confirmed", starts[i])
        require(i, "LINK READY", starts[i])
        assert logs[i][starts[i]:].index("pair device confirmed") < logs[i][starts[i]:].index("LINK READY")
    starts = [len(s) for s in logs]
    send(0, "3")
    pump(1)
    require(0, "command STOP sent input=3", starts[0])
    require(1, "received command STOP input=3", starts[1])
    require_receipt(0, starts)
    print("\nPASS: generic text, five typed commands both directions, raw escape, UTF-8, fragmentation, receipts, limits, reconnect")
finally:
    for p in ports:
        p.close()
