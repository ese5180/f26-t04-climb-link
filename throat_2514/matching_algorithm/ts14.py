"""Read the existing board's USB ADC frames without configuring the board."""
import struct
import time

import numpy as np
import serial


RATE = 8000
FRAME = 392
SAMPLES = np.dtype([("tick", "<u4"), ("raw", "<i2")])


def frames(port, stop):
    with serial.Serial(port, 115200, timeout=.05) as usb:
        usb.dtr = True
        warm_until = time.monotonic() + 1
        while time.monotonic() < warm_until and not stop.is_set():
            usb.read(max(1, usb.in_waiting))
        usb.reset_input_buffer()
        buffer = bytearray()
        deadline = time.monotonic() + 3
        while not stop.is_set():
            if time.monotonic() > deadline:
                raise ValueError("连续 3 秒没有有效采样，请检查 USB 和板上固件")
            buffer.extend(usb.read(max(1, usb.in_waiting)))
            while len(buffer) >= FRAME + 8:
                index = buffer.find(b"TS14")
                if index < 0:
                    del buffer[:-3]
                    break
                del buffer[:index]
                if len(buffer) < FRAME + 8:
                    break
                if buffer[FRAME:FRAME+4] != b"TS14":
                    del buffer[0]
                    continue
                if struct.unpack_from("<I", buffer, 4)[0] != RATE:
                    raise ValueError("需要 8000 Hz TS14 固件")
                samples = np.frombuffer(bytes(buffer[8:FRAME]), dtype=SAMPLES)
                del buffer[:FRAME]
                ticks = samples["tick"].astype(np.int64)
                raw = samples["raw"]
                if np.any(np.diff(ticks) <= 0) or np.any((raw < 0) | (raw > 4095)):
                    continue
                deadline = time.monotonic() + 3
                yield ticks, raw
