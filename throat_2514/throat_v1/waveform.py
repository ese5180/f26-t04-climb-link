"""Live five-second raw ADC view. The acquisition thread never touches Tk."""
from collections import deque
from datetime import datetime
from pathlib import Path
import threading
import tkinter as tk

import numpy as np
from serial.tools import list_ports

from ts14 import RATE, frames
from activity import live_intervals
from paired_features import FOLDER, REFERENCES, event_vectors, features


def reference_bank(*, durations=None):
    bank = {}
    for name in REFERENCES:
        word, examples = features(FOLDER / name)
        if len(examples) != 5:
            raise ValueError(f"{word} 模板数量异常")
        bank[word] = np.mean([v["subtracted"] for _, _, v in examples], axis=0)
        if durations is not None:
            durations[word] = float(np.median([end-start for start, end, _ in examples]))
    return bank


def classify(scores, duration, durations):
    best, runner_up = sorted(scores, key=scores.get, reverse=True)[:2]
    if scores[best] < .75:
        return "其他 / 不确定", False
    if scores[best] - scores[runner_up] >= .02:
        return best, False
    # Use duration only to confirm a close spectral leader.
    combined = {}
    for word, score in scores.items():
        distance = np.log(duration / durations[word]) / .5
        combined[word] = .85 * score + .15 * np.exp(-.5 * distance**2)
    first, second = sorted(combined, key=combined.get, reverse=True)[:2]
    if first == best and combined[first] >= .75 and combined[first]-combined[second] >= .02:
        return first, True
    return "其他 / 不确定", False


class Waveform:
    def __init__(self, root, *, bank=None, durations=None):
        self.root = root
        root.title("ClimbLink · 实时原始波形")
        self.blocks = deque(maxlen=640)
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.status = "正在连接 USB…"
        self.port = ""
        self.snapshot = None
        self.last_end = None
        self.last_tick = None
        self.event_count = 0
        self.result = tk.StringVar(value="上一次识别：等待发声")
        self.detail = tk.StringVar()
        try:
            self.durations = {} if durations is None else durations
            self.bank = reference_bank(durations=self.durations) if bank is None else bank
        except (OSError, ValueError, KeyError) as exc:
            self.bank = {}
            self.result.set("识别模板不可用")
            self.detail.set(str(exc))
        self.info = tk.Label(root, text=self.status, font=("Microsoft YaHei", 13))
        self.info.pack(anchor="w", padx=18, pady=8)
        tk.Label(root, textvariable=self.result, font=("Microsoft YaHei", 21, "bold")).pack(anchor="w", padx=18)
        tk.Label(root, textvariable=self.detail, font=("Microsoft YaHei", 10)).pack(anchor="w", padx=18)
        self.plot = tk.Canvas(root, width=860, height=320, background="white")
        self.plot.pack(fill="both", expand=True)
        self.button = tk.Button(root, text="保存屏幕上这段原始数据", command=self.save, state="disabled")
        self.button.pack(pady=8)
        self.note = tk.Label(root, text="最近 5 秒 · 原始电压（V） · 绿色区间表示疑似发声")
        self.note.pack()
        root.protocol("WM_DELETE_WINDOW", self.close)
        threading.Thread(target=self.read, daemon=True).start()
        root.after(100, self.update)

    def read(self):
        try:
            ports = [p.device for p in list_ports.comports() if p.vid == 0x2fe3]
            if len(ports) != 1:
                raise ValueError(f"找到 {len(ports)} 块候选板，请连接一块 TS14 板后重新打开")
            self.port = ports[0]
            for ticks, raw in frames(self.port, self.stop):
                with self.lock:
                    if self.blocks and ticks[0] <= self.blocks[-1][0][-1]:
                        self.blocks.clear()
                    self.blocks.append((ticks, raw))
        except (ValueError, OSError) as exc:
            self.status = str(exc)
            self.stop.set()

    def update(self):
        with self.lock:
            blocks = list(self.blocks)
        if blocks:
            ticks, raw = (np.concatenate(parts) for parts in zip(*blocks))
            first = np.searchsorted(ticks, ticks[-1] - 5*RATE)
            ticks, raw = ticks[first:], raw[first:]
            self.snapshot = ticks, raw
            volts = raw * (3.6 / 4096)
            span = ticks[-1] - ticks[0] + 1
            loss = 100 * (1 - len(raw) / span)
            intervals = self.detect_intervals(ticks, volts)
            self.update_result(ticks, volts, intervals)
            self.draw(ticks, volts, intervals)
            self.info.config(text=f"{self.port}   8000 Hz   均值 {volts.mean():.3f} V   缺样 {loss:.2f}%")
            self.button.config(state="normal")
        if self.stop.is_set():
            self.info.config(text=f"采集已停止：{self.status}")
        else:
            self.root.after(125, self.update)

    def detect_intervals(self, ticks, volts):
        return live_intervals(ticks, volts, short_speech=True)

    def update_result(self, ticks, volts, intervals):
        if not self.bank:
            return
        if self.last_tick is not None and ticks[-1] < self.last_tick:
            self.last_end = None
            self.event_count = 0
            self.result.set("上一次识别：等待发声")
            self.detail.set("")
        self.last_tick = ticks[-1]
        for start, end in intervals:
            # Wait for the trailing background and skip previously finalized events.
            if self.last_end is not None and start <= self.last_end:
                continue
            if start - ticks[0] < RATE//10 or ticks[-1] - end < RATE//5:
                continue
            grid = np.arange(start-RATE//10, end+RATE//10)
            sample = np.interp(grid, ticks, volts)
            vector = event_vectors(sample, RATE//10, end-start+RATE//10)["subtracted"]
            scores = {word: float(template @ vector) for word, template in self.bank.items()}
            result, duration_used = classify(scores, (end-start)/RATE, self.durations)
            self.event_count += 1
            self.result.set(f"上一次识别：{result}   ·   第 {self.event_count} 声")
            detail = "模板相似度   " + "     ".join(f"{w} {s:.3f}" for w,s in scores.items())
            self.detail.set(detail + ("   · 时长辅助判定" if duration_used else ""))
            self.last_end = end

    def draw(self, ticks, volts, intervals):
        c = self.plot
        c.delete("all")
        width, height = max(80, c.winfo_width()-75), max(60, c.winfo_height()-46)
        lo, hi = 1.4, 1.9  # Fixed voltage axis, matching the original live viewer.
        def y(v):
            return 10 + height * (hi - v) / (hi - lo)
        for start, end in intervals:
            left = 56 + width * (1 + (start - ticks[-1]) / (5 * RATE))
            right = 56 + width * (1 + (end - ticks[-1]) / (5 * RATE))
            c.create_rectangle(left, 10, right, 10 + height, fill="#c7ead5", outline="")
        for v in np.linspace(lo, hi, 6):
            c.create_line(56, y(v), 56+width, y(v), fill="#dddddd")
            c.create_text(30, y(v), text=f"{v:.2f}")
        for sec in range(6):
            c.create_text(56+width*sec/5, height+27, text=f"{sec-5} s")
        # Preserve short peaks: each pixel column shows the samples' min and max.
        columns = ((ticks - ticks[-1] + 5*RATE) * width // (5*RATE)).astype(int)
        starts = np.r_[0, np.flatnonzero(np.diff(columns)) + 1]
        for x, low, high in zip(columns[starts], np.minimum.reduceat(volts, starts),
                                np.maximum.reduceat(volts, starts)):
            c.create_line(56+x, y(high), 56+x, y(low)+1, fill="#236a98", tags="adc")

    def save(self):
        ticks, raw = self.snapshot
        folder = Path(__file__).resolve().parent / "sessions"
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / datetime.now().strftime("waveform-%Y%m%d-%H%M%S-%f.csv")
        np.savetxt(path, np.column_stack((ticks, (ticks-ticks[0])/RATE, raw, raw*(3.6/4096))),
                   delimiter=",", header="tick,time_s,adc_raw,voltage_V", comments="",
                   fmt=("%d", "%.6f", "%d", "%.7f"))
        self.note.config(text=f"已保存：{path.name}")
        return path

    def close(self):
        self.stop.set()
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    Waveform(window)
    window.mainloop()
