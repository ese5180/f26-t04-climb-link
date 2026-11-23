"""Replay labeled sessions and predict a new clip with the frozen reference bank."""
import argparse
import json
from pathlib import Path

import numpy as np
from scipy import signal

from activity import FILTER, FRAME, RATE, voiced_intervals
from recognizer import predict

SESSIONS = Path(__file__).parent / "sessions"
TRIAL = SESSIONS / "waveform-20261119-183236-944368.multi-blind.json"
MODES = ("original", "padded", "spectral")


def analyze(path):
    ticks, v = np.loadtxt(path, delimiter=",", skiprows=1, usecols=(0, 3)).T
    ticks = ticks.astype(np.int64)
    grid = np.arange(ticks[0], ticks[-1] + 1)
    x = np.interp(grid, ticks, v)
    filtered = signal.sosfiltfilt(FILTER, x)
    rms = np.sqrt(np.mean(filtered[:len(x)//FRAME*FRAME].reshape(-1, FRAME)**2, axis=1))
    rows = []
    for start, end in voiced_intervals(ticks, v):
        a, b = start-grid[0], end-grid[0]
        features = {}
        for mode in MODES:
            pad = RATE//10 if mode == "padded" else 0
            sample = x[max(0, a-pad):b+pad]
            f, _, z = signal.stft(sample-np.median(sample), RATE, nperseg=256, noverlap=176)
            power = abs(z[(f >= 90) & (f <= 1800)])**2
            bands = np.array([s.sum(axis=0) for s in np.array_split(power, 12)])
            levels = np.log1p(100 * bands / max(bands.max(), 1e-12))
            if mode == "spectral":
                # Reduce dominance of the strongest band, retain relative spectral shape.
                levels = np.log(np.maximum(bands, bands.max()*1e-4 + 1e-15))
                levels -= levels.mean(axis=0)
            vector = np.concatenate([np.interp(np.linspace(0, 1, 32),
                                      np.linspace(0, 1, len(row)), row) for row in levels])
            features[mode] = vector / max(np.linalg.norm(vector), 1e-12)
        rows.append((features, dict(start_s=a/RATE, end_s=b/RATE,
                     before_mV=(1000*rms[max(0,a//FRAME-2):a//FRAME]).tolist(),
                     after_mV=(1000*rms[b//FRAME:b//FRAME+2]).tolist(),
                     peak_mV=float(1000*rms[a//FRAME:b//FRAME].max()),
                     background_mV=float(1000*np.percentile(rms,25)))))
    return rows


def score(records, bank):
    output = []
    for features, detail in records:
        row = dict(detail)
        for mode in MODES:
            templates = {w: [f[mode] for f, label in bank if label == w] for w in ("LOWER","STOP")}
            decision, scores = predict(features[mode], templates)
            row[mode] = dict(decision=decision, top=max(scores,key=scores.get), scores=scores)
        output.append(row)
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("clip", type=Path, nargs="?")
    args = parser.parse_args()
    trial = json.loads(TRIAL.read_text(encoding="utf-8"))
    refs = trial["references"]
    records = {name: analyze(SESSIONS/name) for name in refs}
    def bank(exclude=None):
        return [(f, word) for name, labels in refs.items() if name != exclude
                for (f, _), word in zip(records[name], labels, strict=True)]
    if args.clip:
        if args.clip.name in refs:
            parser.error("Choose a recording outside the reference bank")
        report = score(analyze(args.clip), bank())
    else:
        report = {name: score(records[name], bank(name)) for name in refs}
        report[trial["clip"]] = score(analyze(SESSIONS/trial["clip"]), bank())
    print(json.dumps(report, ensure_ascii=False, indent=2))
