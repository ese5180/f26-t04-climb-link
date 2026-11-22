"""Tentative voiced intervals on the waveform viewer's five-second window."""
import numpy as np
from scipy import signal

from ts14 import RATE

FILTER = signal.butter(4, [90, 1500], fs=RATE, btype="bandpass", output="sos")
FRAME = RATE // 20  # 50 ms


def voiced_intervals(ticks, volts):
    """Return pairs of device ticks; suppress unreliable windows with long gaps."""
    if len(ticks) < RATE // 2 or np.max(np.diff(ticks)) > RATE // 50:
        return []
    grid = np.arange(ticks[0], ticks[-1] + 1)
    filtered = signal.sosfiltfilt(FILTER, np.interp(grid, ticks, volts))
    blocks = filtered[:len(grid) // FRAME * FRAME].reshape(-1, FRAME)
    rms = np.sqrt(np.mean(blocks ** 2, axis=1))
    threshold = max(.008, 2 * np.percentile(rms, 25))
    edges = np.diff(np.r_[False, rms > threshold, False].astype(int))
    return [(int(grid[0] + start * FRAME), int(grid[0] + end * FRAME))
            for start, end in zip(np.flatnonzero(edges == 1), np.flatnonzero(edges == -1))
            if end - start >= 3]


def live_intervals(ticks, volts, *, short_speech=False, weak_speech=False):
    """Short-event overlay, on a fixed device clock independent of pan/refresh."""
    if len(ticks) < RATE // 2 or np.max(np.diff(ticks)) > RATE // 50:
        return []
    hop = RATE // 100  # 10 ms
    first = ((int(ticks[0]) + hop - 1) // hop) * hop
    grid = np.arange(first, ticks[-1] + 1)
    filtered = signal.sosfiltfilt(FILTER, np.interp(grid, ticks, volts))
    windows = np.lib.stride_tricks.sliding_window_view(filtered, FRAME)[::hop]
    rms = np.sqrt(np.mean(windows**2, axis=1))
    if short_speech or weak_speech:
        background = np.percentile(rms, 25)
        high = max(background + .0025, 1.65 * background)
        low = max(background + .0015, 1.35 * background)
        if weak_speech:
            high = max(background + .0019, 1.45 * background)
            low = max(background + .0012, 1.25 * background)
        # Bridge brief dips within a syllable without extending either edge.
        active = rms > low
        edges = np.diff(np.r_[False, active, False].astype(int))
        starts, ends = np.flatnonzero(edges == 1), np.flatnonzero(edges == -1)
        for end, start in zip(ends[:-1], starts[1:]):
            if start - end <= 6:
                active[end:start] = True
        edges = np.diff(np.r_[False, active, False].astype(int))
        return [(first + a*hop + FRAME//2, first + b*hop + FRAME//2)
                for a, b in zip(np.flatnonzero(edges == 1), np.flatnonzero(edges == -1))
                if b-a >= 5 and np.count_nonzero(rms[a:b] > high) >= 2]
    active = rms > max(.008, 2 * np.percentile(rms, 25))
    edges = np.diff(np.r_[False, active, False].astype(int))
    intervals = []
    for start, end in zip(np.flatnonzero(edges == 1), np.flatnonzero(edges == -1)):
        # Require 100 ms of elevated overlapping-window estimates.
        if end - start >= 10:
            intervals.append((first + start*hop + FRAME//2, first + end*hop + FRAME//2))
    return intervals
