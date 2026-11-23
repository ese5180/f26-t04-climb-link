"""Offline regression tests: no serial port and no files written."""
import ast
from pathlib import Path
import subprocess
import unittest
import tempfile
from unittest.mock import patch
from types import SimpleNamespace

import numpy as np
from calibrated_live import completed_parts, extract_example, build_models, CalibratedWaveform
from paired_features import FOLDER, REFERENCES, features
from waveform import reference_bank, classify
from whole_word import whole_words, PRE, POST, QUIET
from watch_me_live import PairModel, TRAINING, groups, PAD, RATE, spectrum, describe


class EnrollmentTests(unittest.TestCase):
    def test_waits_for_silence_and_pairs_watch_me(self):
        ticks=np.arange(0, 20000)
        self.assertIsNone(completed_parts(ticks, [(17000,19000)], 16000))
        self.assertIsNone(completed_parts(ticks, [(1000,2000)], 16000))
        np.testing.assert_array_equal(completed_parts(ticks, [(9000,10000)], 8000), [[9000,10000]])
        np.testing.assert_array_equal(completed_parts(ticks, [(9000,10000),(11000,12000)],8000,True), [[9000,10000],[11000,12000]])
        with self.assertRaises(ValueError):
            completed_parts(ticks, [(9000,10000)],8000,True)

    def test_reference_features_and_model_formula_identical(self):
        examples={}
        for name in REFERENCES:
            word, events=features(FOLDER/name)
            with np.load(FOLDER/name) as d:
                ticks=d['tick'];raw=d['adc_raw']
            items=[]
            for start,end,vectors in events:
                parts=np.rint([[start*RATE+ticks[0],end*RATE+ticks[0]]]).astype(np.int64)
                item=extract_example(ticks,raw,parts)
                np.testing.assert_allclose(item['vector'],vectors['subtracted'],atol=1e-12)
                items.append(item)
            examples[word]=items*2  # Ten samples, same mean as original five.
        with np.load(TRAINING) as d:
            ticks=d['tick'];raw=d['adc_raw'];intervals=d['candidate_tick_intervals']
        pairs=[extract_example(ticks,raw,np.asarray(parts)) for parts in groups(intervals) if len(parts)==2]
        self.assertTrue(pairs)
        examples['WATCH ME']=(pairs*10)[:10]
        bank,durations,pair=build_models(examples,True)
        original=reference_bank()
        for word in original:np.testing.assert_allclose(bank[word],original[word],atol=1e-12)
        # Apply the original construction operations to the same enrolled clips.
        original_pair=PairModel.__new__(PairModel)
        original_pair.bank=bank
        original_pair.whole=np.mean([spectrum(e['x'],e['parts'][0][0],e['parts'][-1][1]) for e in pairs],axis=0)
        original_pair.refs=[describe(e['x'],e['parts']) for e in pairs]
        same={w:examples[w] for w in ('LOWER','STOP','TAKE')}
        same['WATCH ME']=pairs
        _,_,recreated=build_models(same,True)
        np.testing.assert_allclose(recreated.whole,original_pair.whole,atol=1e-12)
        for item in pairs:
            a=recreated.decide(item['x'],item['parts']);b=original_pair.decide(item['x'],item['parts'])
            self.assertEqual(a[0],b[0]);np.testing.assert_allclose(a[1:],b[1:],atol=1e-12)

    def test_all_twenty_four_enrollments_switch_to_live(self):
        class Display:
            def set(self, value):self.value=value
            def config(self, **kwargs):self.value=kwargs
        with tempfile.TemporaryDirectory() as folder:
            app=CalibratedWaveform.__new__(CalibratedWaveform)
            app.words=('LOWER','STOP','TAKE','BEGIN');app.four=False
            app.examples={w:[] for w in app.words};app.word_index=0
            app.calibrating=True;app.started=True;app.stream_tick=None
            app.cooldown=0;app.session=Path(folder)
            app.cal_label=Display();app.result=Display();app.detail=Display()
            def example(t,r,parts):
                x=np.sin(np.arange(6400)*.1)*.02+1.65
                return dict(vector=np.ones(384)/np.sqrt(384),duration=.6,x=x,
                            parts=np.array([[800,2400],[3200,4800]]),tick=t,adc_raw=r)
            for word in app.words:
                for number in range(6):
                    ticks=np.arange(16000);raw=np.full(16000,1877)
                    app.snapshot=(ticks,raw);app.armed_tick=1000
                    app.word_spans=[(2000,5000,2500)]
                    intervals=[(2000,3000),(4000,5000)] if word=='WATCH ME' else [(2000,5000)]
                    with patch('calibrated_live.extract_example',side_effect=example):
                        app.update_result(ticks,raw*3.6/4096,intervals)
                    self.assertEqual(len(app.examples[word]),number+1)
            self.assertFalse(app.calibrating)
            self.assertEqual(set(app.bank),{'LOWER','STOP','TAKE','BEGIN'})
            self.assertIsNone(app.model)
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
        for file, targets in [('waveform.py',{'classify','update_result'}),('watch_me_live.py',{'describe','spectrum','decide','update_result'})]:
            try:
                baseline=subprocess.check_output(['git','show',f'HEAD:throat_2514/matching_algorithm/{file}'],text=True,stderr=subprocess.DEVNULL)
            except subprocess.CalledProcessError:
                baseline=subprocess.check_output(['git','show',f'HEAD:throat_2514/throat_v1/{file}'],text=True)
            # Only generalize top-two selection to an arbitrary class count.
            if file=='waveform.py':
                baseline=baseline.replace('best, runner_up, _ = sorted(scores, key=scores.get, reverse=True)',
                    'best, runner_up = sorted(scores, key=scores.get, reverse=True)[:2]').replace(
                    'first, second, _ = sorted(combined, key=combined.get, reverse=True)',
                    'first, second = sorted(combined, key=combined.get, reverse=True)[:2]')
            current=(Path(__file__).resolve().parent/file).read_text()
            def functions(s):
                return {n.name:ast.dump(n,include_attributes=False) for n in ast.walk(ast.parse(s)) if isinstance(n,ast.FunctionDef) and n.name in targets}
            self.assertEqual(functions(baseline),functions(current))


if __name__=='__main__':unittest.main()
