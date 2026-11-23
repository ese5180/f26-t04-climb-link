"""Four-command live pilot. Single events use the existing three-command classifier."""
import tkinter as tk

import numpy as np
from scipy.signal import sosfiltfilt

from activity import FILTER
from waveform import FOLDER, RATE, Waveform, event_vectors

WORD = "WATCH ME"
UNKNOWN = "其他 / 不确定"
# Calibrated on the 25 fixed-window two-command stress examples.
PAIR_SCORE_FLOOR = .836
MAX_GAP = round(.18 * RATE)
PAD = RATE // 10
TRAINING = FOLDER / "20261121-220450-WATCH ME-d3b9bc66.npz"


def groups(intervals):
    i = 0
    while i < len(intervals):
        pair = list(intervals[i:i+1])
        i += 1
        if i < len(intervals) and intervals[i][0] - pair[0][1] <= MAX_GAP:
            pair.append(intervals[i])
            i += 1
        yield pair


def spectrum(x, a, b):
    return event_vectors(x, a, b)["subtracted"]


def describe(x, parts):
    filtered = sosfiltfilt(FILTER, x)
    envelopes, levels = [], []
    for a, b in parts:
        y = filtered[a:b]
        env = np.array([np.sqrt(np.mean(z*z)) for z in np.array_split(y, 16)])
        envelopes.append(env / max(np.linalg.norm(env), 1e-12))
        levels.append(max(np.sqrt(np.mean(y*y)), 1e-12))
    return (np.array(envelopes), np.log(levels[1]/levels[0]),
            (parts[1][0]-parts[0][1])/RATE)


class PairModel:
    def __init__(self, bank):
        self.bank = bank
        with np.load(TRAINING) as data:
            ticks = data["tick"]
            x = np.interp(np.arange(ticks[0], ticks[-1]+1), ticks,
                          data["adc_raw"] * (3.6/4096))
            intervals = data["candidate_tick_intervals"] - ticks[0]
        whole = []
        self.refs = []
        for parts in groups(intervals):
            whole.append(spectrum(x, parts[0][0], parts[-1][1]))
            if len(parts) == 2:
                self.refs.append(describe(x, parts))
        self.whole = np.mean(whole, axis=0)

    def decide(self, x, parts):
        env, ratio, gap = describe(x, parts)
        vec = spectrum(x, parts[0][0], parts[-1][1])
        scores = {word: float(t @ vec) for word, t in self.bank.items()}
        terms = [(.3*np.sum(env*e)/2 + .1*np.exp(-.5*((ratio-r)/np.log(2))**2)
                  + .1*np.exp(-.5*((gap-g)/.04)**2)) for e,r,g in self.refs]
        score = float(.5*(self.whole @ vec) + np.mean(terms))
        advantage = score - max(scores.values())
        accepted = score >= PAIR_SCORE_FLOOR and advantage >= .02
        return WORD if accepted else UNKNOWN, score, advantage


class FourCommandWaveform(Waveform):
    def __init__(self, root):
        super().__init__(root)
        self.model = PairModel(self.bank)
        root.title("ClimbLink · 四口令实时识别 · WATCH ME")

    def update_result(self, ticks, volts, intervals):
        if self.last_tick is not None and ticks[-1] < self.last_tick:
            self.last_end = None
            self.event_count = 0
        self.last_tick = ticks[-1]
        fresh = [(a,b) for a,b in intervals if self.last_end is None or a > self.last_end]
        for parts in groups(fresh):
            a,b = parts[0][0],parts[-1][1]
            # Wait through the pairing gap plus the detector's frame/confirmation delay.
            if a-ticks[0] < PAD or ticks[-1]-b < MAX_GAP + PAD:
                continue
            if len(parts) == 1:
                super().update_result(ticks, volts, parts)
                continue
            offset = a-PAD
            x = np.interp(np.arange(offset,b+PAD),ticks,volts)
            result, score, advantage = self.model.decide(x,np.asarray(parts)-offset)
            self.event_count += 1
            self.last_end = b
            self.result.set(f"上一次识别：{result}   ·   第 {self.event_count} 声")
            self.detail.set(f"双窗口 · WATCH ME {score:.3f} · 领先其他词 {advantage:+.3f}")


if __name__ == "__main__":
    root = tk.Tk()
    FourCommandWaveform(root)
    root.mainloop()
