import json
import queue
import threading
import time
import uuid
from pathlib import Path
import tkinter as tk

import numpy as np
from ts14 import frames
from serial.tools import list_ports

from recognizer import RATE, WORDS, extract, predict

ROOT = Path(__file__).resolve().parent
ENROLL = ("LOWER", "LOWER", "STOP", "STOP")


def acquire(port, messages, stop):
    ticks, raw = [], []
    prompted = False
    for block_ticks, block_raw in frames(port, stop):
        ticks.extend(block_ticks)
        raw.extend(block_raw)
        if not prompted and ticks[-1] - ticks[0] >= .75 * RATE:
            messages.put(("speak", None))
            prompted = True
        if ticks[-1] - ticks[0] >= 3 * RATE:
            return np.asarray(ticks), np.asarray(raw)
    raise ValueError("未收到完整的三秒采样，请检查 USB")


class App:
    def __init__(self, root):
        self.root = root
        root.title("ClimbLink · 喉部关键词 V1")
        self.bank = {word: [] for word in WORDS}
        self.session = ROOT / "sessions" / uuid.uuid4().hex
        self.session.mkdir(parents=True)
        self.messages = queue.Queue()
        self.stop = threading.Event()
        self.step = 0
        self.status = tk.StringVar(value="点下方按钮，然后等屏幕提示再说话。")
        tk.Label(root, textvariable=self.status, font=("Microsoft YaHei", 15),
                 wraplength=540, padx=24, pady=28).pack()
        self.button = tk.Button(root, command=self.start, font=("Microsoft YaHei", 14))
        self.button.pack(padx=24, pady=(0, 24))
        self.refresh()
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(30, self.poll)

    def refresh(self):
        label = (f"录入 {ENROLL[self.step]}（{self.step+1}/4）"
                 if self.step < len(ENROLL) else "测试一个词")
        self.button.config(text=label, state="normal")

    def start(self):
        self.button.config(state="disabled")
        self.status.set("请保持安静，正在读取传感器…")
        threading.Thread(target=self.record, daemon=True).start()

    def record(self):
        try:
            ports = [p.device for p in list_ports.comports() if p.vid == 0x2FE3]
            if len(ports) != 1:
                raise ValueError(f"需要连接一块 TS14 板，找到 {ports}")
            ticks, raw = acquire(ports[0], self.messages, self.stop)
            path = self.session / f"{time.time_ns()}.npz"
            np.savez_compressed(path, tick=ticks, raw=raw)
            self.messages.put(("clip", (ticks, raw, path)))
        except (OSError, ValueError) as exc:
            self.messages.put(("error", str(exc)))

    def log(self, data):
        with (self.session / "events.jsonl").open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(data, ensure_ascii=False) + "\n")

    def finish(self, ticks, raw, path):
        word = ENROLL[self.step] if self.step < len(ENROLL) else None
        entry = dict(file=path.name, enrollment=word, samples=len(raw),
                     missing=int(ticks[-1]-ticks[0]+1-len(raw)))
        try:
            vector = extract(ticks, raw)
        except ValueError as exc:
            self.log(dict(entry, error=str(exc)))
            self.status.set(str(exc))
            return
        if word:
            self.log(dict(entry, result="enrolled"))
            self.bank[word].append(vector)
            self.step += 1
            self.status.set(f"已录入 {word}。请点下方按钮继续。")
        else:
            result, scores = predict(vector, self.bank)
            self.log(dict(entry, result=result, scores=scores))
            self.status.set(f"本次结果：{result}")

    def poll(self):
        while not self.messages.empty():
            kind, value = self.messages.get_nowait()
            if kind == "speak":
                word = ENROLL[self.step] if self.step < len(ENROLL) else "LOWER 或 STOP"
                self.status.set(f"现在说一次：{word}")
            else:
                try:
                    if kind == "clip":
                        self.finish(*value)
                    else:
                        self.status.set(f"采集失败：{value}")
                        self.log(dict(error=value))
                except OSError as exc:
                    self.status.set(f"保存失败：{exc}")
                self.refresh()
        self.root.after(30, self.poll)

    def close(self):
        self.stop.set()
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    App(window)
    window.mainloop()
