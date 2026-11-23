"""Personal, prompted keyword recognition for an 8 kHz contact sensor."""
import numpy as np
from scipy import ndimage, signal

RATE = 8000
WORDS = ("LOWER", "STOP")


def extract(ticks, raw):
    ticks = np.asarray(ticks, dtype=np.int64)
    raw = np.asarray(raw)
    steps = np.diff(ticks)
    if len(raw) < 16000 or len(ticks) != len(raw) or np.any(steps <= 0):
        raise ValueError("采样不完整，请重试")
    span = int(ticks[-1] - ticks[0] + 1)
    if span > 4 * RATE or 1 - len(raw) / span > .08 or steps.max() > 160:
        raise ValueError("采样间断太大，请检查 USB")
    if np.any((raw <= 1) | (raw >= 4094)):
        raise ValueError("ADC 触及量程边缘，请检查电路")
    volts = np.interp(np.arange(span), ticks - ticks[0], raw) * (3.6 / 4096)
    if not 1.4 <= np.median(volts) <= 1.9:
        raise ValueError("直流基线异常，请检查接线")
    freq, times, spec = signal.stft(volts - np.median(volts), RATE,
                                     nperseg=256, noverlap=176, boundary=None, padded=False)
    keep = (freq >= 90) & (freq <= 1800)
    power = abs(spec[keep]) ** 2
    floor = np.median(power[:, times < .60], axis=1, keepdims=True)
    excess = np.maximum(power - floor, 0)
    energy = excess.sum(axis=0)
    quiet = energy[times < .60]
    active = (times >= .65) & (energy > max(4 * np.percentile(quiet, 95), 2e-6))
    active = ndimage.binary_closing(active, structure=np.ones(9))
    labels, _ = ndimage.label(active)
    runs = [s[0] for s in ndimage.find_objects(labels) if s and s[0].stop-s[0].start >= 15]
    if len(runs) != 1:
        raise ValueError("没有分出一个清晰的词。先安静，看到提示后只说一次")
    run = runs[0]
    if run.stop-run.start > 150:
        raise ValueError("振动持续过久，请固定导线后重试")
    bins = np.array_split(excess[:, run], 12, axis=0)
    bands = np.array([band.sum(axis=0) for band in bins])
    bands = np.log1p(100 * bands / max(bands.max(), 1e-12))
    axis = np.linspace(0, 1, bands.shape[1])
    vector = np.concatenate([np.interp(np.linspace(0, 1, 32), axis, row) for row in bands])
    return vector / max(np.linalg.norm(vector), 1e-12)


def predict(vector, bank):
    scores = {word: float(np.mean([vector @ item for item in bank[word]])) for word in WORDS}
    best, other = sorted(scores, key=scores.get, reverse=True)
    accepted = scores[best] >= .75 and scores[best] - scores[other] >= .04
    return best if accepted else "不确定", scores
