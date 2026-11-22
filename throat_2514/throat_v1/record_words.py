"""Record a whole labeled TS14 take, independently of the rolling waveform view."""
import argparse
import os
import queue
import threading
import tkinter as tk
from datetime import datetime
from pathlib import Path
from tkinter import ttk
from uuid import uuid4

import numpy as np
from serial.tools import list_ports

from activity import live_intervals
from ts14 import RATE, frames

OUTPUT = Path(__file__).resolve().parent / "sessions" / "labeled"
WORDS = ("WATCH ME", "CLIMBING", "TAKE", "LOWER", "STOP")


def capture(word, stop, messages, folder, repetitions=5):
    ticks, raw = [], []
    problem = ""
    try:
        ports = [p.device for p in list_ports.comports() if p.vid == 0x2FE3]
        if len(ports) != 1:
            raise ValueError(f"需要一块 TS14 开发板，找到 {ports}")
        for t, r in frames(ports[0], stop):
            if ticks and t[0] <= ticks[-1][-1]:
                raise ValueError("开发板时间戳重置")
            ticks.append(t)
            raw.append(r)
            if len(ticks) == 1 or len(ticks) % 25 == 0:
                messages.put(("progress", (t[-1] - ticks[0][0]) / RATE))
    except (OSError, ValueError) as exc:
        problem = str(exc)
    if not ticks:
        messages.put(("done", f"没有采到数据：{problem or '录制已停止'}"))
        return

    t, r = np.concatenate(ticks), np.concatenate(raw)
    duration = (t[-1] - t[0]) / RATE
    volts = r * (3.6 / 4096)
    intervals = live_intervals(t, volts, short_speech=True)
    name = datetime.now().strftime("%Y%m%d-%H%M%S") + f"-{word}-{uuid4().hex[:8]}"
    path = folder / (name + ".npz")
    temp = path.with_suffix(".tmp")
    try:
        folder.mkdir(parents=True, exist_ok=True)
        with temp.open("xb") as f:
            np.savez_compressed(f, label=word, tick=t, adc_raw=r, rate_hz=RATE,
                                expected_repetitions=repetitions, capture_error=problem, detector="short-speech-v1",
                                candidate_tick_intervals=np.asarray(intervals, dtype=np.int64).reshape(-1, 2))
        os.replace(temp, path)
    except OSError as exc:
        messages.put(("done", f"保存失败：{exc}"))
        return
    prefix = f"录制中断（{problem}），已保存已采部分" if problem else "已保存整段"
    messages.put(("done", f"{prefix}：{word}，{duration:.1f} 秒，检测到 {len(intervals)} 段振动。\n{path.name}"))


class Recorder:
    def __init__(self, root, folder=OUTPUT, *, short_pair=False, blind=False):
        self.root = root
        self.folder = folder
        self.messages = queue.Queue()
        self.stop = None
        self.closing = False
        words = ("STOP", "TAKE") if short_pair else WORDS
        self.repetitions = 10 if short_pair else 5
        if blind:
            words = ("MIXED",)
            self.repetitions = 6
        root.title("ClimbLink · STOP / TAKE 十次录制" if short_pair else "ClimbLink · 五次单词录制（短音节）")
        panel = ttk.Frame(root, padding=22)
        panel.pack(fill="both", expand=True)
        self.word = tk.StringVar(value=words[0])
        self.selector = ttk.Combobox(panel, values=words, textvariable=self.word, state="readonly")
        self.selector.pack(fill="x")
        self.status = tk.StringVar(value=f"选择单词，点开始。看到「录制中」后说 {self.repetitions} 遍。")
        ttk.Label(panel, textvariable=self.status, wraplength=510, width=62).pack(pady=16)
        self.start_button = ttk.Button(panel, text="开始录制", command=self.start)
        self.start_button.pack(side="left")
        self.end_button = ttk.Button(panel, text="停止并保存", command=self.finish, state="disabled")
        self.end_button.pack(side="right")
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(50, self.poll)

    def start(self):
        self.stop = threading.Event()
        self.selector.config(state="disabled")
        self.start_button.config(state="disabled")
        self.end_button.config(state="normal")
        self.status.set("正在连接 USB，请稍候…")
        threading.Thread(target=capture, args=(self.word.get(), self.stop, self.messages, self.folder, self.repetitions),
                         daemon=True).start()

    def finish(self):
        self.stop.set()
        self.end_button.config(state="disabled")
        self.status.set("正在保存…")

    def close(self):
        if self.stop is None:
            self.root.destroy()
        else:
            self.closing = True
            self.finish()

    def poll(self):
        while not self.messages.empty():
            kind, value = self.messages.get_nowait()
            if kind == "progress":
                if not self.stop.is_set():
                    self.status.set(f"录制中 · {self.word.get()} · {value:.1f} 秒\n自然说 {self.repetitions} 遍，词间停约一秒。")
            else:
                self.stop = None
                self.status.set(value)
                self.selector.config(state="readonly")
                self.start_button.config(state="normal")
                self.end_button.config(state="disabled")
                if self.closing:
                    self.root.destroy()
                    return
        self.root.after(50, self.poll)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--short-pair", action="store_true")
    parser.add_argument("--blind", action="store_true")
    parser.add_argument("--fresh-pair", action="store_true",
                        help="Collect a new, separate STOP/TAKE training set")
    args = parser.parse_args()
    window = tk.Tk()
    folder = OUTPUT.parent / "stop-take-rebuild" if args.short_pair else OUTPUT
    if args.fresh_pair:
        folder = OUTPUT.parent / "fresh-stop-take"
    if args.blind:
        folder = OUTPUT.parent / "mixed-blind"
    Recorder(window, folder, short_pair=args.short_pair or args.fresh_pair, blind=args.blind)
    if args.fresh_pair:
        window.title("ClimbLink · 新一轮 TAKE / STOP 十次录制")
    if args.blind:
        window.title("ClimbLink · CLIMBING / LOWER 混合盲测")
    window.mainloop()
