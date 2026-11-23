"""Offline regression tests using temporary recordings."""
import ast
from pathlib import Path
import subprocess
import unittest
import tempfile
from unittest.mock import patch

import numpy as np
from calibrated_live import extract_example, build_models, CalibratedWaveform
from paired_features import REFERENCES, features
from waveform import reference_bank, classify
from whole_word import whole_words, PRE, POST, QUIET
from ts14 import RATE


class EnrollmentTests(unittest.TestCase):
    def test_reference_features_and_model_formula_identical(self):
        # Exercise the same file format on a clean checkout without personal recordings.
        ticks = np.arange(5 * RATE)
        raw = np.full(ticks.size, 1877)
        for second in range(5):
            start = second * RATE + RATE // 4
            tone = np.arange(RATE // 3)
            raw[start:start + tone.size] += (100 * np.sin(2 * np.pi * 250 * tone / RATE)).astype(int)
        with tempfile.TemporaryDirectory() as folder, patch('waveform.FOLDER', Path(folder)):
            examples = {}
            for name, label in zip(REFERENCES, ('TAKE', 'LOWER', 'STOP')):
                path = Path(folder) / name
                np.savez(path, tick=ticks, adc_raw=raw, label=label, capture_error='')
                word, events = features(path)
                self.assertEqual(len(events), 5)
                items = []
                for start, end, vectors in events:
                    parts = np.rint([[start * RATE, end * RATE]]).astype(np.int64)
                    item = extract_example(ticks, raw, parts)
                    np.testing.assert_allclose(item['vector'], vectors['subtracted'], atol=1e-12)
                    items.append(item)
                examples[word] = items
            bank, durations = build_models(examples)
            original_durations = {}
            for word, vector in reference_bank(durations=original_durations).items():
                np.testing.assert_allclose(bank[word], vector, atol=1e-12)
                self.assertAlmostEqual(durations[word], original_durations[word])

    def test_all_twenty_four_enrollments_switch_to_live(self):
        class Display:
            def set(self, value):self.value=value
            def config(self, **kwargs):self.value=kwargs
        with tempfile.TemporaryDirectory() as folder:
            app=CalibratedWaveform.__new__(CalibratedWaveform)
            app.words=('LOWER','STOP','TAKE','BEGIN')
            app.examples={w:[] for w in app.words};app.word_index=0
            app.calibrating=True;app.started=True;app.stream_tick=None
            app.cooldown=0;app.session=Path(folder)
            app.cal_label=Display();app.result=Display();app.detail=Display()
            def example(t,r,parts):
                return dict(vector=np.ones(384)/np.sqrt(384), duration=.6, tick=t, adc_raw=r)
            for word in app.words:
                for number in range(6):
                    ticks=np.arange(16000);raw=np.full(16000,1877)
                    app.snapshot=(ticks,raw);app.armed_tick=1000
                    app.word_spans=[(2000,5000,2500)]
                    intervals=[(2000,5000)]
                    with patch('calibrated_live.extract_example',side_effect=example):
                        app.update_result(ticks,raw*3.6/4096,intervals)
                    self.assertEqual(len(app.examples[word]),number+1)
            self.assertFalse(app.calibrating)
            self.assertEqual(set(app.bank),{'LOWER','STOP','TAKE','BEGIN'})
            self.assertEqual(len(list(Path(folder).glob('*-??.npz'))),24)
            self.assertTrue((Path(folder)/'manifest.json').exists())

    def test_whole_word_merges_syllables_and_waits_for_real_silence(self):
        cores=[(4000,4800),(6000,7600)]  # 150 ms interior dip: one word.
        ticks=np.arange(7600+QUIET-1)
        complete,display=whole_words(ticks,np.zeros(len(ticks)),cores=cores)
        self.assertEqual(complete,[])
        self.assertEqual(display,[(4000-PRE,7600+POST)])
        ticks=np.arange(7600+QUIET+1)
        complete,display=whole_words(ticks,np.zeros(len(ticks)),cores=cores)
        self.assertEqual(complete,[(4000-PRE,7600+POST,4000)])
        # More than 350 ms quiet really separates the next word.
        ticks=np.arange(24000)
        complete,_=whole_words(ticks,np.zeros(len(ticks)),cores=cores+[(16000,17600)])
        self.assertEqual(len(complete),2)
        # Never enroll a partial word at the left edge of the rolling buffer.
        complete,_=whole_words(ticks,np.zeros(len(ticks)),cores=[(500,1500)])
        self.assertEqual(complete,[])

    def test_begin_and_four_class_close_score_decisions(self):
        durations={w:.6 for w in ('LOWER','STOP','TAKE','BEGIN')}
        result,_=classify(dict(LOWER=.3,STOP=.4,TAKE=.5,BEGIN=.9),.6,durations)
        self.assertEqual(result,'BEGIN')
        # Exercise the duration-assisted path with four classes, not just clear winners.
        result,_=classify(dict(LOWER=.3,STOP=.4,TAKE=.81,BEGIN=.82),.6,durations)
        self.assertEqual(result,'其他 / 不确定')

    def test_original_decision_functions_unchanged(self):
        baseline = subprocess.check_output(
            ['git', 'show', 'HEAD:throat_2514/matching_algorithm/waveform.py'],
            cwd=Path(__file__).resolve().parent, encoding='utf-8')
        current = Path(__file__).with_name('waveform.py').read_text(encoding='utf-8')

        def decisions(source):
            return {node.name: ast.dump(node) for node in ast.walk(ast.parse(source))
                    if isinstance(node, ast.FunctionDef) and node.name in {'classify', 'update_result'}}

        self.assertEqual(decisions(baseline), decisions(current))


if __name__=='__main__':unittest.main()
