"""Per-wearing enrollment, using the existing V1 features and decisions unchanged."""
import argparse
from datetime import datetime
import json
from pathlib import Path
import time
import tkinter as tk
from uuid import uuid4

import numpy as np

from waveform import Waveform
from ts14 import RATE
from whole_word import whole_words
from paired_features import event_vectors
from watch_me_live import FourCommandWaveform, PairModel, describe, spectrum, MAX_GAP, PAD

REPETITIONS = 6


def completed_parts(ticks, intervals, armed_tick, four=False):
    """Enrollment-only gate. Wait for silence; never change the live detector."""
    fresh = [(a, b) for a, b in intervals if a >= armed_tick]
    if not fresh:
        return None
    parts = [fresh[0]]
    if four and len(fresh) > 1 and fresh[1][0]-parts[0][1] <= MAX_GAP:
        parts.append(fresh[1])
    silence = round((.5 if four else .3)*RATE)
    if ticks[-1]-parts[-1][1] < silence:
        return None
    if parts[0][0]-ticks[0] < PAD:
        raise ValueError('发声开头已超出显示缓冲，请重录')
    if four and len(parts) != 2:
        raise ValueError('WATCH ME 需要两段相邻振动，间隔不超过 180 ms；请重录')
    return np.asarray(parts, dtype=np.int64)


def extract_example(ticks, raw, parts):
    """Same padding, interpolation and event_vectors as the live comparison."""
    start, end = int(parts[0][0])-PAD, int(parts[-1][1])+PAD
    mask = (ticks >= start) & (ticks <= end)
    t, r = ticks[mask], raw[mask]
    if len(t) < 2 or np.max(np.diff(t)) > RATE//50:
        raise ValueError('采样间断过大，请重录')
    if 1-len(t)/(int(t[-1]-t[0])+1) > .08:
        raise ValueError('缺样超过 8%，请检查 USB 后重录')
    if np.any((r <= 1) | (r >= 4094)):
        raise ValueError('ADC 饱和，请检查电路后重录')
    volts = raw*(3.6/4096)
    x = np.interp(np.arange(start, end), ticks, volts)
    local = parts-start
    vector = event_vectors(x, int(local[0][0]), int(local[-1][1]))['subtracted']
    return dict(vector=vector, duration=(parts[-1][1]-parts[0][0])/RATE,
                x=x, parts=local, tick=t, adc_raw=r)


def build_models(examples, four=False):
    """Same mean templates, median durations and WATCH ME reference descriptors."""
    bank = {w: np.mean([e['vector'] for e in examples[w]], axis=0)
            for w in examples if w != 'WATCH ME'}
    durations = {w: float(np.median([e['duration'] for e in examples[w]])) for w in bank}
    pair = None
    if four:
        pair = PairModel.__new__(PairModel)
        pair.bank = bank
        pair.whole = np.mean([spectrum(e['x'], e['parts'][0][0], e['parts'][-1][1])
                              for e in examples['WATCH ME']], axis=0)
        pair.refs = [describe(e['x'], e['parts']) for e in examples['WATCH ME']]
    return bank, durations, pair


class CalibratedWaveform(Waveform):
    def __init__(self, root, four=False):
        # WATCH ME is temporarily disabled in this enrollment workflow.
        four = False
        self.four = four
        self.word_spans = []
        self.display_spans = []
        self.words = ('LOWER', 'STOP', 'TAKE', 'BEGIN')
        self.examples = {word: [] for word in self.words}
        self.word_index = 0
        self.armed_tick = None
        self.cooldown = 0
        self.calibrating = True
        self.started = False
        self.stream_tick = None
        self.session = Path(__file__).resolve().parent/'sessions'/'calibration'/(
            datetime.now().strftime('%Y%m%d-%H%M%S')+'-'+uuid4().hex[:8])
        super().__init__(root, bank={}, durations={})
        root.title('ClimbLink · 每词六次校准 → 四口令识别（含 BEGIN）')
        self.note.config(text='最近 5 秒 · 原始电压 · 绿色为整词范围（前留 250 ms、后留 100 ms）')
        self.cal_label = tk.Label(root, text=f'LOWER · 1 / {REPETITIONS}', font=('Microsoft YaHei', 27, 'bold'))
        self.cal_label.pack(before=self.plot, pady=8)
        self.controls = tk.Frame(root)
        self.controls.pack(pady=8)
        tk.Button(self.controls, text='开始校准 / 继续', command=self.begin).pack(side='left', padx=6)
        tk.Button(self.controls, text='暂停', command=self.pause).pack(side='left', padx=6)
        tk.Button(self.controls, text='全部重新校准', command=self.restart).pack(side='left', padx=6)
        self.result.set('先保持安静，点击开始校准')
        self.detail.set(f'每词 {REPETITIONS} 次；提示「现在说」后只读一次，检测到静音后自动保存。')

    def detect_intervals(self, ticks, volts):
        self.word_spans, self.display_spans = whole_words(ticks, volts)
        return [(a,b) for a,b,_ in self.word_spans]

    def draw(self, ticks, volts, intervals):
        # Green means the actual word span, including pre-roll and tail.
        return super().draw(ticks, volts, self.display_spans)

    def begin(self):
        if self.calibrating:
            self.started = True
            self.armed_tick = None
            self.cooldown = time.monotonic()+.8
            self.result.set('准备中，请保持安静…')

    def pause(self):
        if self.calibrating:
            self.started = False
            self.armed_tick = None
            self.result.set('已暂停；点击继续，不会丢失已采样本')

    def restart(self):
        self.examples = {word: [] for word in self.words}
        self.word_index = 0
        self.bank = {}
        self.model = None
        self.last_end = None
        self.event_count = 0
        self.calibrating = True
        self.started = False
        self.armed_tick = None
        self.session = self.session.parent/(datetime.now().strftime('%Y%m%d-%H%M%S')+'-'+uuid4().hex[:8])
        self.cal_label.config(text=f'LOWER · 1 / {REPETITIONS}')
        self.result.set('先保持安静，点击开始校准')
        self.detail.set('之前采集仍保留在磁盘；本轮重新采集所有词。')

    def update_result(self, ticks, volts, intervals):
        if not self.calibrating:
            if self.four:
                return FourCommandWaveform.update_result(self, ticks, volts, intervals)
            return Waveform.update_result(self, ticks, volts, intervals)
        if self.stream_tick is not None and ticks[-1] < self.stream_tick:
            self.pause()
            self.result.set('开发板重启：请重新检查佩戴，建议全部重新校准')
        self.stream_tick = ticks[-1]
        if not self.started:
            return
        word = self.words[self.word_index]
        number = len(self.examples[word])+1
        self.cal_label.config(text=f'{word} · {number} / {REPETITIONS}')
        if self.armed_tick is None:
            if time.monotonic() < self.cooldown:
                return
            # Wait for 0.7 seconds of quiet before showing the next prompt.
            if self.display_spans and ticks[-1]-self.display_spans[-1][1] < .7*RATE:
                self.result.set('请保持安静，等待下一次提示…')
                return
            self.armed_tick = int(ticks[-1])
            self.result.set(f'现在说一次：{word}')
            self.detail.set('正在等待发声；说完后保持安静，自动结束本次。')
            return
        try:
            eligible = [(a,b) for a,b,core_start in self.word_spans if core_start >= self.armed_tick]
            parts = np.asarray(eligible[:1], dtype=np.int64) if eligible else None
            if parts is None:
                if ticks[-1]-self.armed_tick > 8*RATE:
                    raise ValueError('8 秒内没有完整发声，请等待新提示后重录')
                return
            raw = self.snapshot[1]
            example = extract_example(ticks, raw, parts)
            self.session.mkdir(parents=True, exist_ok=True)
            path = self.session/f'{word.replace(" ", "_")}-{number:02d}.npz'
            np.savez_compressed(path, label=word, tick=example['tick'], adc_raw=example['adc_raw'],
                                candidate_tick_intervals=parts, vector=example['vector'], rate_hz=RATE,
                                segmentation='whole-word-v2-pre250-quiet350-post100')
            self.examples[word].append(example)
            self.armed_tick = None
            self.cooldown = time.monotonic()+1.2
            self.result.set(f'{word} · 第 {number} 次已保存')
            self.detail.set('请先安静，等待下一次「现在说」提示。')
            if number == REPETITIONS:
                self.word_index += 1
            if self.word_index == len(self.words):
                self.bank, self.durations, self.model = build_models(self.examples, self.four)
                np.savez_compressed(self.session/'models.npz',
                                    **{w: v for w,v in self.bank.items()})
                (self.session/'manifest.json').write_text(json.dumps(dict(
                    words=self.words, repetitions=REPETITIONS, durations=self.durations,
                    features='unchanged paired_features.event_vectors subtracted',
                    segmentation=dict(pre_ms=250,quiet_ms=350,post_ms=100),
                    comparison='unchanged waveform.classify / PairModel.decide'), indent=2), encoding='utf-8')
                self.calibrating = False
                self.last_end = int(ticks[-1])
                self.last_tick = int(ticks[-1])
                self.cal_label.config(text='校准完成 · 开始实时识别')
                self.result.set('上一次识别：等待发声')
                self.detail.set(f'使用本轮 {REPETITIONS} 次均值模板；原特征、比较公式和阈值保持不变。')
        except (ValueError, OSError) as exc:
            self.armed_tick = None
            self.cooldown = time.monotonic()+1.2
            self.result.set(f'本次未计数：{exc}')
            self.detail.set('请保持安静，等待再次提示；次数不会增加。')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--four', action='store_true', help='Reserved compatibility option; WATCH ME is currently disabled')
    args = parser.parse_args()
    root = tk.Tk()
    CalibratedWaveform(root, four=args.four)
    root.mainloop()
