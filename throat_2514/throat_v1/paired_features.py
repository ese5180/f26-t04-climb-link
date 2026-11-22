"""Fixed first-round, three-class comparison on newly recorded labeled trials."""
import argparse
import json
from pathlib import Path

import numpy as np
from scipy import signal

from activity import RATE, live_intervals

FOLDER = Path(__file__).resolve().parent / "sessions" / "labeled"
REFERENCES = (
    "20261119-191045-TAKE-eb977dd1.npz",
    "20261119-191059-LOWER-e2f5b51b.npz",
    "20261119-191114-STOP-c9630c46.npz",
)
LAST_BEFORE_TRIAL = "20261119-191330-TAKE-053f0a08.npz"


def event_vectors(x, a, b):
    left = max(0, a-800)
    sample = x[left:b+800]
    f, t, z = signal.stft(sample-np.median(sample), RATE, nperseg=256, noverlap=176)
    t = t-(a-left)/RATE
    duration = (b-a)/RATE
    quiet = ((t >= -.084) & (t < -.035)) | ((t > duration+.035) & (t < duration+.084))
    if not quiet.any():
        raise ValueError(f"No background frames at {a/RATE}s")
    power = abs(z[(f >= 90) & (f <= 1800)])**2
    floor = np.median(power[:, quiet], axis=1, keepdims=True)
    vectors = {}
    for method, spectrum in (("original", power), ("subtracted", np.maximum(power-floor, 0))):
        bands = np.array([p.sum(0) for p in np.array_split(spectrum, 12)])
        levels = np.log1p(100*bands/max(bands.max(), 1e-12))
        v = np.concatenate([np.interp(np.linspace(0,1,32), np.linspace(0,1,len(r)),r)
                            for r in levels])
        vectors[method] = v/max(np.linalg.norm(v), 1e-12)
    return vectors


def features(path):
    with np.load(path) as d:
        ticks = d["tick"]
        volts = d["adc_raw"] * (3.6 / 4096)
        label = str(d["label"])
        if str(d["capture_error"]):
            raise ValueError(f"Interrupted capture: {path}")
    x = np.interp(np.arange(ticks[0], ticks[-1]+1), ticks, volts)
    events = []
    for start, end in live_intervals(ticks, volts):
        a, b = start-ticks[0], end-ticks[0]
        vectors = event_vectors(x, a, b)
        events.append((a/RATE, b/RATE, vectors))
    return label, events


def evaluate(paths):
    bank = {}
    for name in REFERENCES:
        word, examples = features(FOLDER/name)
        assert len(examples) == 5
        bank[word] = [v for _, _, v in examples]
    clips = []
    for path in paths:
        if path.name in REFERENCES:
            raise ValueError("Reference recording supplied as a test clip")
        label, events = features(path)
        rows = []
        for start, end, vectors in events:
            row = dict(start_s=start, end_s=end)
            for method, v in vectors.items():
                scores = {w: float(np.mean([v@ex[method] for ex in examples]))
                          for w, examples in bank.items()}
                row[method] = dict(prediction=max(scores,key=scores.get), scores=scores)
            rows.append(row)
        clips.append(dict(file=path.name, label=label, events=rows))
    return clips


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("paths", nargs="*", type=Path)
    args = parser.parse_args()
    paths = args.paths or sorted(p for p in FOLDER.glob("*.npz") if p.name > LAST_BEFORE_TRIAL)
    print(json.dumps(evaluate(paths), indent=2))
