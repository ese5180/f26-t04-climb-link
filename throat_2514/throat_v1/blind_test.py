"""Score each detected event independently against the first labeled STOP/LOWER pair."""
import argparse
import json
from pathlib import Path

import numpy as np
from scipy import signal

from activity import RATE, voiced_intervals
from recognizer import predict

REFERENCE = Path(__file__).parent / "sessions" / "waveform-20261119-182750-117496.csv"


def events(path):
    ticks, volts = np.loadtxt(path, delimiter=",", skiprows=1, usecols=(0, 3)).T
    ticks = ticks.astype(np.int64)
    for start, end in voiced_intervals(ticks, volts):
        x = np.interp(np.arange(start, end), ticks, volts)
        f, _, z = signal.stft(x - np.median(x), RATE, nperseg=256, noverlap=176)
        power = abs(z[(f >= 90) & (f <= 1800)]) ** 2
        bands = np.array([band.sum(axis=0) for band in np.array_split(power, 12)])
        levels = np.log1p(100 * bands / max(bands.max(), 1e-12))
        vector = np.concatenate([np.interp(np.linspace(0, 1, 32),
                                           np.linspace(0, 1, len(row)), row) for row in levels])
        yield (start-ticks[0])/RATE, (end-ticks[0])/RATE, vector/max(np.linalg.norm(vector), 1e-12)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("clip", type=Path)
    args = parser.parse_args()
    if args.clip.resolve() == REFERENCE.resolve():
        parser.error("Choose a separate recording for the blind test.")
    stop, lower = events(REFERENCE)
    bank = {"STOP": [stop[2]], "LOWER": [lower[2]]}
    results = []
    for a, b, vector in events(args.clip):
        label, scores = predict(vector, bank)
        results.append(dict(start_s=a, end_s=b, prediction=label, similarity=scores))
    print(json.dumps(dict(reference=REFERENCE.name, clip=args.clip.name, events=results),
                     ensure_ascii=False, indent=2))
