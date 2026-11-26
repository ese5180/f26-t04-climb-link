"""Compare the actual firmware DSP against the unchanged desktop calibration code."""
import argparse
import subprocess
import struct
import sys
from pathlib import Path

import numpy as np

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "matching_algorithm"))
from calibrated_live import extract_example
from paired_features import event_vectors
from waveform import classify
from whole_word import whole_words

words = ("LOWER", "STOP", "TAKE", "BEGIN")
parser = argparse.ArgumentParser()
parser.add_argument("runner", type=Path)
parser.add_argument("session", type=Path)
args = parser.parse_args()
def run(mode, wire, bank=b""):
    return subprocess.check_output([str(args.runner.resolve()), mode], input=bank+wire)

def check(condition, detail):
    if not condition:
        raise RuntimeError(detail)

for sparse in (False, True):
    rows = []
    max_vector = 0.
    for path in sorted(args.session.glob("*-??.npz")):
        with np.load(path) as saved:
            t = saved["tick"].astype(np.int64)
            raw = saved["adc_raw"]
        grid = np.arange(t[-1]-t[0]+1)
        dense = np.interp(grid, t-t[0], raw)
        pre = np.pad(dense[:512], (6144,0), mode="reflect")[:6144]
        post = np.pad(dense[-512:], (0,4608), mode="reflect")[-4608:]
        ticks = np.r_[np.arange(len(pre)), len(pre)+(t-t[0] if sparse else grid),
                      len(pre)+len(grid)+np.arange(len(post))]
        samples = np.r_[pre, raw if sparse else dense, post].astype(np.int16)
        data = np.empty(len(ticks), dtype=[("t","<u4"),("v","<i2")])
        data["t"],data["v"] = ticks,samples
        wire = data.tobytes()
        spans,_ = whole_words(ticks,samples*(3.6/4096))
        check(len(spans)==1,(path.name,"desktop spans",spans))
        a,b,_ = spans[0]
        features = []
        for mode in ("e","f"):
            result = run(mode,wire)
            check(len(result)==8+384*4,(path.name,mode,"result bytes",len(result)))
            bounds=struct.unpack_from("<ii",result)
            check(bounds==(a,b),(path.name,mode,"bounds",bounds,(a,b)))
            board=np.frombuffer(result[8:],"<f4")
            if mode=="e":
                py=extract_example(ticks,samples,np.array([[a,b]]))["vector"]
            else:
                clip=np.interp(np.arange(a-800,b+800),ticks,samples*(3.6/4096))
                py=event_vectors(clip,800,b-a+800)["subtracted"]
            diff=float(np.max(np.abs(board-py)))
            max_vector=max(max_vector,diff)
            check(diff<1e-4,(path.name,mode,"vector error",diff))
            features.extend((py,board))
        rows.append((path.stem.split("-")[0],wire,(b-a)/8000,*features))
    check(len(rows)==24,("expected 24 samples",len(rows)))
    correct={w:0 for w in words}
    max_score=0.
    for i,(label,wire,d,_,_,py,board) in enumerate(rows):
        groups=[[r for j,r in enumerate(rows) if i!=j and r[0]==w] for w in words]
        # mean and median template rules from the calibration app
        pbank=np.array([np.mean([r[3] for r in g],axis=0) for g in groups])
        cbank=np.array([np.mean([r[4] for r in g],axis=0) for g in groups],dtype="<f4")
        duration=np.array([np.median([r[2] for r in g]) for g in groups])
        scores=pbank@py
        max_score=max(max_score,float(np.max(np.abs(scores-cbank@board))))
        decision,_=classify(dict(zip(words,scores)),d,dict(zip(words,duration)))
        model=struct.pack("<I",0x54430002)+cbank.tobytes()+duration.astype("<f4").tobytes()
        idx=struct.unpack("<iii",run("match",wire,model))[2]
        winner=words[idx] if idx>=0 else "其他 / 不确定"
        check(winner==decision,(i,label,decision,winner))
        correct[label]+=winner==label
    print("sparse" if sparse else "dense", "24/24 boundaries and decisions match;",
          correct, "max component error",max_vector,"max score error",max_score)
