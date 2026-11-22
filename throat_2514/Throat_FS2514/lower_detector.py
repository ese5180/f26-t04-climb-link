"""Experimental personal LOWER waveform matching. No command transmission."""
import csv,json,time,threading,pathlib
import numpy as np
from scipy import signal
ROOT=pathlib.Path(__file__).resolve().parent
TEMPLATE=ROOT/'templates/lower_personal_v1'

def preprocess(t,v):
    # Matching settings are fixed; GUI slider never changes classification.
    u=np.arange(t[0],t[-1],1/8000);x=np.interp(u,t,v)
    sos=signal.butter(4,[20,1000],fs=8000,btype='bandpass',output='sos')
    return u,signal.sosfiltfilt(sos,x) if len(x)>64 else x-x.mean()

def features(t,v):
    u,x=preprocess(t,v);scale=np.sqrt(np.mean(x*x))+1e-12
    wave=signal.resample(x/scale,160)
    f,p=signal.welch(x/scale,8000,nperseg=min(1024,len(x)))
    edges=[20,70,130,220,350,500,700,1000]
    spectrum=np.array([p[(f>=a)&(f<b)].sum() for a,b in zip(edges,edges[1:])]);spectrum/=np.sum(spectrum)+1e-12
    return wave,spectrum

def distance(a,b):
    n=len(a);cost=np.full((n+1,n+1),np.inf);cost[0,0]=0
    for i in range(1,n+1):
        for j in range(max(1,i-24),min(n,i+24)+1):
            cost[i,j]=abs(a[i-1]-b[j-1])+min(cost[i-1,j],cost[i,j-1],cost[i-1,j-1])
    return float(cost[n,n]/(2*n))

class Matcher:
    def __init__(self):
        d=np.load(TEMPLATE/'lower_blue_template.npz');self.wave,self.spec=features(d['time_s'],d['normalized_waveform'])
        scores=[]
        for p in sorted(TEMPLATE.glob('trial_*_raw.csv')):
            r=list(csv.DictReader(p.open()));t=np.array([float(z['time_original_s']) for z in r]);v=np.array([float(z['voltage_V']) for z in r]);a,b=features(t,v);scores.append(self.metric(a,b))
        # Positive-only enrollment tolerance; NOT calibrated against other words.
        self.limit=float(np.clip(np.percentile(scores,90)*1.3,.08,.65))
        self.enrollment_scores=scores
    def metric(self,w,s):
        wd=distance(self.wave,w)
        sd=float(np.sqrt(np.sum((np.sqrt(self.spec)-np.sqrt(s))**2))/np.sqrt(2))
        return .65*wd+.35*sd
    def classify(self,t,v):
        duration=float(t[-1]-t[0]);steps=np.diff(t);loss=max(0,1-len(t)/max(1,duration*8000))
        if not 1.4 <= float(np.median(v)) <= 1.9:
            return dict(result='UNCERTAIN',distance=None,score=None,duration_s=duration,reason='Baseline outside 1.4–1.9 V; check sensor contact')
        if len(t)<100 or duration<.25 or duration>1.4 or loss>.08 or max(steps)>.02 or min(v)<.15 or max(v)>3.15:
            return dict(result='UNCERTAIN',distance=None,score=None,duration_s=duration,reason='Signal duration, gaps or clipping outside limits')
        w,s=features(t,v);dist=self.metric(w,s)
        result='LOWER candidate' if dist<=self.limit else 'NO MATCH'
        return dict(result=result,distance=dist,score=float(np.clip(100*(1-dist),0,100)),duration_s=duration,reason='Positive-only experimental template threshold')

class LiveDetector:
    def __init__(self,capture):
        self.capture=capture;self.matcher=Matcher();self.stop=threading.Event();self.latest={'result':'WAITING','reason':'Keep quiet briefly, then say one word'}
        self.thread=threading.Thread(target=self.run,daemon=True);self.count=0;self.error=None
        folder=ROOT/'data';folder.mkdir(exist_ok=True)
        self.log_path=folder/(time.strftime('%Y%m%d-%H%M%S')+'_lower_live_events.jsonl')
    def run(self):
        processed=-1;noise=.004;onset=None;last_active=None;last_end=-1;initial=None
        try:
            with self.log_path.open('a') as log:
                while not self.stop.wait(.08):
                    data=self.capture.view()
                    if data is None:continue
                    t,v,_=data
                    if initial is None:initial=t[-1]
                    if t[-1]<processed:processed=-1;onset=None;initial=t[-1]
                    # Three-second rolling window; process each 20 ms cell only once.
                    m=t>=t[-1]-3;tt=t[m];vv=v[m]
                    if len(tt)<100:continue
                    u,x=preprocess(tt,vv);w=160;n=len(x)//w
                    if not n:continue
                    centers=u[:n*w].reshape(n,w).mean(1);rms=np.sqrt(np.mean(x[:n*w].reshape(n,w)**2,axis=1))
                    for c,e in zip(centers,rms):
                        if c<=processed:continue
                        processed=c
                        if c-initial<.8:
                            noise=.9*noise+.1*min(float(e),.02);continue
                        start=max(.008,noise*2.5);end=max(.005,noise*1.5)
                        if onset is None:
                            if e>start and c-last_end>.25:onset=c-.05;last_active=c
                            else:noise=.995*noise+.005*min(float(e),noise*1.5)
                        else:
                            if e>end:last_active=c
                            if c-last_active>=.15 or c-onset>1.5:
                                finish=last_active+.04;mask=(t>=onset)&(t<=finish)
                                if mask.sum()>100:
                                    r=self.matcher.classify(t[mask],v[mask]);self.count+=1
                                    r.update(event=self.count,start_s=float(onset),end_s=float(finish),threshold=self.matcher.limit)
                                    self.latest=r;log.write(json.dumps(r)+'\n');log.flush()
                                onset=None;last_end=c
                    if onset is not None:self.activity='Receiving word…'
                    else:self.activity='Listening'
        except Exception as exc:self.latest={'result':'ERROR','reason':str(exc)};self.error=str(exc)
