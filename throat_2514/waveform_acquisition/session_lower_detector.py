"""Per-wearing LOWER calibration; original voltage viewer is not modified."""
import csv,json,time,threading,queue,pathlib
import numpy as np
from scipy import signal,ndimage
from lower_detector import ROOT,preprocess
from legacy_lower_matching import build_matcher,ALGORITHM

def calibrate_trace(t,v,rate=8000):
    t=np.asarray(t,dtype=float);v=np.asarray(v,dtype=float)
    if len(t)<100:raise ValueError('Not enough samples. Record LOWER, then finish.')
    if t[-1]-t[0]>20:raise ValueError('Calibration exceeded 20 seconds. Please retry.')
    # Exact full manual interval. Only change the time origin to zero.
    st=t-t[0];sv=v.copy();matcher,noise,internal_segment=build_matcher(st,sv)
    folder=ROOT/'templates'/'sessions'/(time.strftime('%Y%m%d-%H%M%S')+'-'+str(time.time_ns()%1000000000))
    folder.mkdir(parents=True,exist_ok=False)
    for name in ['calibration_full_raw.csv','lower_template_raw.csv']:
        with (folder/name).open('w',newline='') as f:
            writer=csv.writer(f);writer.writerow(['time_s','voltage_V']);writer.writerows(zip(st,sv))
    np.savez(folder/'lower_template.npz',time_s=st,raw_voltage_V=sv,display_time_s=st,display_voltage_V=sv)
    meta=dict(command='LOWER',sample_rate_Hz=rate,duration_s=float(st[-1]),baseline_V=float(np.median(sv)),matching_distance_limit=matcher.limit,noise_rms_V=noise,
              format='full_manual_raw_v1',matching_algorithm=ALGORITHM,internal_matching_segment=internal_segment,note='Saved/displayed raw samples unchanged. Internal copy uses original v1 bandpass/amplitude-duration normalization/DTW + spectral matching.')
    (folder/'template.json').write_text(json.dumps(meta,indent=2))
    return matcher,dict(time_s=st,voltage_V=sv,duration_s=float(st[-1]),folder=str(folder),noise_V=noise)

class SessionLiveDetector:
    def __init__(self,capture):
        self.capture=capture;self.matcher=None;self.ready=False;self.calibrating=False
        self.templates=[None];self.matchers=[None];self.active_slot=None;self.next_slot=0;self.version=0;self.commands=queue.Queue();self.stop=threading.Event()
        self.latest={'result':'CALIBRATION REQUIRED','reason':'Record one template: say LOWER once, then Finish calibration.'}
        self.activity='Waiting for calibration';self.count=0;self.error=None
        self.thread=threading.Thread(target=self.run,daemon=True)
        self.log_path=ROOT/'data'/(time.strftime('%Y%m%d-%H%M%S')+'_session_lower_events.jsonl')
    def restore_bank(self,path):
        manifest=json.loads(path.read_text());folders=manifest.get('template_folders',[])
        if len(folders)!=1:raise ValueError('Bank must have one template')
        for i,folder in enumerate(folders):
            if folder is None:continue
            folder=ROOT/pathlib.Path(folder) if not pathlib.Path(folder).is_absolute() else pathlib.Path(folder)
            d=np.load(folder/'lower_template.npz');meta=json.loads((folder/'template.json').read_text())
            self.matchers[i],new_noise,_=build_matcher(d['time_s'],d['raw_voltage_V'])
            self.templates[i]=dict(time_s=d['time_s'],voltage_V=d['raw_voltage_V'],duration_s=meta['duration_s'],folder=str(folder),noise_V=new_noise)
        self.ready=all(z is not None for z in self.templates)
        if self.ready:self.matcher=self.matchers[0]
        self.next_slot=next((i for i,z in enumerate(self.templates) if z is None),0)
        self.version+=1
        self.latest={'result':'READY' if self.ready else 'CALIBRATION REQUIRED','reason':'Original v1 DTW matcher restored; raw templates unchanged.'}
    def start_calibration(self,slot=None):self.commands.put(('start',slot))
    def finish_calibration(self):self.commands.put(('finish',None))
    def run(self):
        processed=-1;initial=None;onset=None;last_active=None;last_end=-1;noise=.004;cal_start=None;last_stream=None
        try:
            with self.log_path.open('a') as log:
                while not self.stop.wait(.08):
                    data=self.capture.view()
                    if data is None:
                        while not self.commands.empty():self.commands.get_nowait()
                        continue
                    t,v,_=data
                    if last_stream is not None and t[-1]<last_stream:
                        self.ready=False;self.calibrating=False;cal_start=None;onset=None;processed=-1
                        self.templates=[None];self.matchers=[None];self.next_slot=0;self.version+=1
                        self.latest={'result':'CALIBRATION REQUIRED','reason':'Device restarted. Calibrate again.'}
                    last_stream=t[-1]
                    while not self.commands.empty():
                        action,slot=self.commands.get_nowait()
                        if action=='start':
                            if self.calibrating:
                                self.latest={'result':'CALIBRATING','reason':'Already recording. Click Finish calibration first.'}
                                continue
                            self.active_slot=slot if slot is not None else self.next_slot
                            cal_start=float(t[-1]);self.calibrating=True;self.ready=False;onset=None
                            self.latest={'result':'CALIBRATING','reason':f'Template {self.active_slot+1}/1: say LOWER ONCE, then Finish calibration.'}
                        elif action=='finish' and self.calibrating:
                            self.calibrating=False;mask=(t>=cal_start)
                            try:
                                if t[0]>cal_start+.02:raise ValueError('Calibration buffer expired. Try a shorter recording.')
                                new_matcher,new_template=calibrate_trace(t[mask],v[mask],self.capture.rate)
                                self.templates[self.active_slot]=new_template
                                self.matchers[self.active_slot]=new_matcher
                                self.next_slot=next((i for i,z in enumerate(self.templates) if z is None),0)
                                self.version+=1;self.ready=all(z is not None for z in self.templates)
                                if self.ready:self.matcher=self.matchers[0]
                                noise=float(np.median([z['noise_V'] for z in self.templates if z is not None]))
                                onset=None;processed=float(t[-1]);initial=t[-1]-.8;last_end=t[-1]
                                done=sum(z is not None for z in self.templates)
                                self.latest={'result':'READY' if self.ready else 'CALIBRATION REQUIRED',
                                             'reason':('Template ready. Matching resumed.' if self.ready else 'Record one template to start.')}
                                manifest=dict(matching_algorithm=ALGORITHM,template_folders=[None if z is None else z['folder'] for z in self.templates],aggregation='single original v1 matcher',ready=self.ready)
                                path=ROOT/'templates'/'sessions'/'current_bank.json'
                                path.write_text(json.dumps(manifest,indent=2))
                                log.write(json.dumps(dict(type='calibration',slot=self.active_slot+1,**manifest))+'\n');log.flush()
                            except ValueError as exc:
                                self.ready=all(z is not None for z in self.templates)
                                onset=None;processed=float(t[-1]);last_end=t[-1]
                                self.latest={'result':'CALIBRATION FAILED','reason':str(exc)+(' Previous template retained; matching resumed.' if self.ready else ' Existing templates retained.')}
                    if self.calibrating:
                        elapsed=float(t[-1]-cal_start);self.activity=f'Template {self.active_slot+1}/1 · recording {elapsed:.1f}s'
                        if elapsed>20:
                            self.calibrating=False;self.ready=all(z is not None for z in self.templates);processed=float(t[-1]);last_end=t[-1];self.latest={'result':'CALIBRATION FAILED','reason':'Over 20 seconds. Previous templates retained; try one word again.'}
                        continue
                    if not self.ready:continue
                    if initial is None:initial=t[-1]
                    # Skip stale samples after USB disconnect. No classification without fresh data.
                    if time.monotonic()-self.capture.last_data>2:
                        self.latest={'result':'UNCERTAIN','reason':'No recent USB data'};continue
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
                                    result=self.matcher.classify(t[mask],v[mask]);self.count+=1
                                    result.update(event=self.count,start_s=float(onset),end_s=float(finish),threshold=self.matcher.limit,template_folders=[z['folder'] for z in self.templates])
                                    self.latest=result;log.write(json.dumps(result)+'\n');log.flush()
                                onset=None;last_end=c
                    self.activity='Receiving word…' if onset is not None else 'Listening'
        except Exception as exc:self.latest={'result':'ERROR','reason':str(exc)};self.error=str(exc)
