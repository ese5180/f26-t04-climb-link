"""Replay recorded WATCH ME pairs and the existing 130 ms stress test."""
import json
from pathlib import Path

import numpy as np
from watch_me_live import FOLDER, PAD, RATE, PairModel, WORD
from waveform import reference_bank


def load(path):
    path = Path(path)
    if path.suffix == ".csv":
        ticks, raw = np.loadtxt(path, delimiter=",", skiprows=1, usecols=(0, 2),
                                dtype=int, unpack=True)
    else:
        with np.load(path) as recording:
            ticks, raw = recording["tick"], recording["adc_raw"]
    return np.interp(np.arange(ticks[0], ticks[-1]+1), ticks, raw*3.6/4096)


def run():
    folder = FOLDER.parent / "mixed-blind"
    model = PairModel(reference_bank())
    mixed = json.loads(next(folder.glob("*f2eec742.watch-me-predictions.json")).read_text())
    x = load(folder / mixed["file"])
    positive = []
    for row in mixed["events"]:
        parts = np.rint(np.array(row["parts"])*RATE).astype(int)
        if len(parts) == 2:
            start = parts[0,0]-PAD
            positive.append(model.decide(x[start:parts[-1,1]+PAD], parts-start))

    controls = json.loads((folder / "watch-me-gap-pair-replay.json").read_text())
    negatives = []
    for clip in controls["results"]["standard"]["controls"]:
        windows = clip["groups"]
        if len(windows) != len(clip["truth"]):
            continue
        x = load(Path(__file__).resolve().parent.parent / clip["file"])
        for i, (one, two) in enumerate(zip(windows, windows[1:])):
            a,b = np.rint(np.array(one["parts"][0])*RATE).astype(int)
            u,v = np.rint(np.array(two["parts"][0])*RATE).astype(int)
            gap = round(.13*RATE)
            if a < PAD or v+PAD > len(x):
                continue
            left, right = x[b:b+gap], x[u-gap:u]
            shift = left.mean()-right.mean()
            fade = np.linspace(0, 1, gap)
            joined = np.r_[x[a-PAD:b], left*(1-fade)+(right+shift)*fade, x[u:v+PAD]+shift]
            parts = np.array([[PAD,PAD+b-a], [PAD+b-a+gap,PAD+b-a+gap+v-u]])
            negatives.append(dict(file=clip["file"], words=clip["truth"][i:i+2],
                                  result=model.decide(joined, parts)))
    print("Recognized", sum(r[0]==WORD for r in positive), "/", len(positive),
          "false positives", sum(r["result"][0]==WORD for r in negatives), "/",len(negatives))
    (folder / "four-command-live-replay.json").write_text(json.dumps(
        dict(mixed_pairs=positive, fixed_window_stress=negatives), indent=2))


if __name__ == "__main__":
    run()
