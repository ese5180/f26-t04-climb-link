#!/usr/bin/env python3
"""Exercise real BLE via two USB serial consoles; requires pyserial.
Usage: python3 smoke_test.py CENTRAL_PORT PERIPHERAL_PORT
"""
import sys
import time
import serial
import codecs

ports = [serial.Serial(p, 115200, timeout=0.05) for p in sys.argv[1:]]
if len(ports) != 2:
    raise SystemExit("Usage: smoke_test.py CENTRAL_PORT PERIPHERAL_PORT")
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
    ports[i].write((line + "\n").encode())
    ports[i].flush()

def require(i, text, start=0):
    assert text in logs[i][start:], f"Port {i}: missing {text!r}"

try:
    for p in ports:
        p.dtr = True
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
            require(sender, f"ID：{'CLIMBER' if sender == 0 else 'BELAYER'} data {text} sent", starts[sender])
            require(1-sender, f"received data {text} from={'CLIMBER' if sender == 0 else 'BELAYER'}\r\n", starts[1-sender])
            send(sender, "/status")
            pump(.3)
            require(sender, "pending=0", starts[sender])
    for sender in range(2):
        for number, command in enumerate(("TAKE", "SLACK", "STOP", "LOWER", "SAFE"), 1):
            starts = [len(s) for s in logs]
            send(sender, str(number))
            pump(.7)
            require(sender, f"ID：{'CLIMBER' if sender == 0 else 'BELAYER'} command {command} sent input={number}", starts[sender])
            require(1-sender, f"ID：{'BELAYER' if sender == 0 else 'CLIMBER'} received command {command} input={number} from={'CLIMBER' if sender == 0 else 'BELAYER'}", starts[1-sender])
            assert "received data" not in logs[1-sender][starts[1-sender]:]
            send(sender, "/status")
            pump(.3)
            require(sender, "pending=0", starts[sender])
        for line, expected in (("/send 1", "1"), ("TAKE", "TAKE"), ("6", "6"), ("/send /status", "/status")):
            starts = [len(s) for s in logs]
            send(sender, line)
            pump(.7)
            require(sender, f"data {expected} sent", starts[sender])
            require(1-sender, f"received data {expected} from={'CLIMBER' if sender == 0 else 'BELAYER'}\r\n", starts[1-sender])
            assert "received command" not in logs[1-sender][starts[1-sender]:]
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
    send(0, "STOP")
    pump(1)
    require(0, "data STOP sent", starts[0])
    send(0, "/status")
    pump(.3)
    require(0, "pending=0", starts[0])
    require(1, "received data STOP", starts[1])
    print("\nPASS: generic text, five typed commands both directions, raw escape, UTF-8, fragmentation, receipts, limits, reconnect")
finally:
    for p in ports:
        p.close()
