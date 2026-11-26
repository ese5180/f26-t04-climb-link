"""Read-only THM2 viewer. Detection, calibration and decisions run on the XIAO."""
import argparse
from collections import deque
import struct
import time
import tkinter as tk
import zlib

import numpy as np
import serial
from serial.tools import list_ports

SYNC = b"THM2"
WORDS = ("LOWER", "STOP", "TAKE", "BEGIN")
def status_text(phase, total, reason, last):
    if reason == 5:
        return "Storage error."
    if reason == 6:
        return "ADC error."
    if phase == 0:
        return "Not calibrated. Send START on your phone."
    if phase == 1:
        word = WORDS[last] if last < len(WORDS) else ("UNKNOWN" if last == 254 else "none")
        return f"Ready. Last Command: {word}."
    if phase in (2, 3, 4) and total < 24:
        word = WORDS[total // 6]
        step = f"{word} ({total % 6 + 1}/6)"
        if phase == 3:
            return "Stay quiet."
        if phase == 4:
            return f"SAY {word} once now ({total % 6 + 1}/6)"
        progress = f"Saved {total}/24."
        if reason == 1 and total and total % 6 == 0:
            progress = f"{WORDS[total // 6 - 1]} complete."
        prefix = {2: "Sample not counted. ", 3: "No word detected. "}.get(reason, "")
        return f"{prefix}{progress} Next: {step}."
    return "Device fault." if phase == 5 else "Waiting for board status."


def packets(buffer):
    while len(buffer) >= 18:
        start = buffer.find(SYNC)
        if start < 0:
            del buffer[:-3]
            return
        del buffer[:start]
        if len(buffer) < 18:
            return
        kind, length, tick = struct.unpack_from("<BxHq", buffer, 4)
        if {1: 256, 2: 20, 3: 16}.get(kind) != length:
            del buffer[:1]
            continue
        end = 18+length
        if len(buffer) < end+4:
            return
        if zlib.crc32(buffer[:end]) != struct.unpack_from("<I", buffer, end)[0]:
            del buffer[:1]
            continue
        payload = bytes(buffer[18:end])
        del buffer[:end+4]
        yield kind, tick, payload


def open_waveform_port():
    ports = [p for p in list_ports.comports() if p.vid == 0x2fe3]
    # The integrated board registers the THM2 CDC interface after its console.
    preferred = [p for p in ports if (p.location or "").endswith(".2")]
    paired = {p.serial_number for p in preferred if p.serial_number}
    candidates = preferred + [p for p in ports if p not in preferred and p.serial_number not in paired]
    for port in candidates:
        link = None
        try:
            link = serial.Serial(port.device, 115200, timeout=0.05)
            data = bytearray()
            deadline = time.monotonic() + 0.6
            while time.monotonic() < deadline:
                data.extend(link.read(512))
                if any(kind == 1 for kind, _, _ in packets(data)):
                    link.timeout = 0
                    result, link = link, None  # Transfer the verified open handle to the viewer.
                    return result
        except OSError:
            pass  # A busy or disconnected candidate must not hide the next device.
        finally:
            if link is not None:
                link.close()
    raise ValueError("Waiting for a free THM2 waveform port...")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port")
    args = parser.parse_args()
    root = tk.Tk()
    root.title("ClimbLink · Live Waveform")
    status = tk.StringVar(value="Connecting...")
    tk.Label(root, textvariable=status, anchor="w", font=("Microsoft YaHei", 14)).pack(fill="x")
    canvas = tk.Canvas(root, width=850, height=330, bg="white")
    canvas.pack(fill="both", expand=True)
    info = tk.StringVar()
    tk.Label(root, textvariable=info, anchor="w").pack(fill="x")
    link = None
    buf = bytearray()
    blocks, markers = deque(maxlen=330), deque(maxlen=48)
    preview = None
    retry = 0.
    last_data = 0.
    def update():
        nonlocal link, preview, retry, last_data
        now = time.monotonic()
        if link is None and now >= retry:
            try:
                link = serial.Serial(args.port,115200,timeout=0) if args.port else open_waveform_port()
                root.title(f"ClimbLink · Live Waveform ({link.port})")
                buf.clear(); blocks.clear(); markers.clear(); preview = None
                status.set("Waiting for board data...")
                last_data = now
            except (OSError, ValueError) as exc:
                status.set(str(exc)); retry = now+1
        if link:
            try:
                buf.extend(link.read(link.in_waiting))
                for kind,tick,payload in packets(buf):
                    last_data = now
                    if kind == 1:
                        if blocks and tick <= blocks[-1][0]:
                            blocks.clear(); markers.clear(); preview = None
                        blocks.append((tick,np.frombuffer(payload,"<i2")))
                    elif kind == 3:
                        a,b = struct.unpack("<qq",payload)
                        preview = (a,b) if a>=0 and b>a else None
                    else:
                        ph,total,reason,last,a,b = struct.unpack("<BBBBqq",payload)
                        status.set(status_text(ph, total, reason, last))
                        if a>=0 and b>a and (not markers or markers[-1]!=(a,b)):
                            markers.append((a,b))
                if now-last_data>2:
                    status.set("No board data. Check the USB port and firmware.")
            except (OSError,serial.SerialException) as exc:
                link.close(); link=None; retry=now+1; status.set(str(exc))
        if blocks:
            right = blocks[-1][0]+128
            left = right-40000
            w,h = max(100,canvas.winfo_width()),max(80,canvas.winfo_height())
            grid = np.full(40000,np.nan)
            for start,raw in blocks:
                lo,hi=max(left,start),min(right,start+128)
                if hi>lo: grid[lo-left:hi-left]=raw[lo-start:hi-start]*3.6/4096
            center = float(np.nanmedian(grid))
            radius = max(.08,float(np.nanmax(np.abs(grid-center)))*1.05)
            canvas.delete("all")
            for a,b in list(markers)+([preview] if preview else []):
                if b>left and a<right:
                    canvas.create_rectangle((max(left,a)-left)*w/40000,0,(min(right,b)-left)*w/40000,h,fill="#c6e8cd",outline="")
            # Per-pixel peak envelope retains brief events; skip missing bins.
            bins=min(w,1000)
            count=(len(grid)//bins)*bins
            arr=grid[-count:].reshape(bins,-1)
            valid=np.isfinite(arr).any(axis=1)
            xs=np.flatnonzero(valid)
            if len(xs):
                ymin=(1-(np.nanmax(arr[valid],axis=1)-center)/radius)*h/2
                ymax=(1-(np.nanmin(arr[valid],axis=1)-center)/radius)*h/2
                for x,top,bottom in zip(xs,ymin,ymax):
                    canvas.create_line(x*w/bins,top,x*w/bins,bottom+1,fill="#226c9f")
            info.set(f"Last 5 s · Median {center:.3f} V · Range {center-radius:.2f} to {center+radius:.2f} V · Green: board-detected window")
        root.after(100,update)
    def close():
        if link: link.close()
        root.destroy()
    root.protocol("WM_DELETE_WINDOW",close)
    update()
    root.mainloop()

if __name__ == "__main__":
    main()
