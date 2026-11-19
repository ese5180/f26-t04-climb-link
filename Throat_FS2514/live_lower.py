#!/usr/bin/env python3
"""Live TS14 sensor waveform. USB only: does not flash or change firmware."""
import argparse, csv, datetime, json, pathlib, queue, struct, threading, time
from collections import deque
import numpy as np
import serial
from serial.tools import list_ports
from scipy import signal
from session_lower_detector import SessionLiveDetector

ROOT = pathlib.Path(__file__).resolve().parent
FRAME = 392

class Decoder:
    def __init__(self): self.buffer = bytearray()
    def feed(self, data):
        self.buffer.extend(data)
        while len(self.buffer) >= FRAME + 8:
            pos = self.buffer.find(b'TS14')
            if pos < 0:
                self.buffer[:] = self.buffer[-3:]; return
            del self.buffer[:pos]
            if len(self.buffer) < FRAME + 8: return
            rate, = struct.unpack_from('<I', self.buffer, 4)
            a = np.frombuffer(bytes(self.buffer[8:FRAME]), dtype=[('tick','<u4'),('raw','<i2')])
            valid = (rate in (4096,8000,8192) and self.buffer[FRAME:FRAME+4] == b'TS14'
                     and np.all((a['raw'] >= 0) & (a['raw'] <= 4095))
                     and np.all((np.diff(a['tick'].astype(np.int64)) > 0)
                                & (np.diff(a['tick'].astype(np.int64)) < 4096)))
            if not valid:
                del self.buffer[0]; continue
            del self.buffer[:FRAME]
            yield rate, a['tick'].astype(np.int64), a['raw'].astype(np.int16)

class Capture:
    def __init__(self, port):
        self.port=port; self.stop=threading.Event(); self.lock=threading.Lock()
        self.commands=queue.Queue(); self.blocks=deque(maxlen=9000)
        self.status='Connecting…'; self.recording=None; self.saved=None
        self.samples=0; self.missed=0; self.rate=8000; self.last_data=0
        self.thread=threading.Thread(target=self.run,daemon=True)
    def run(self):
        f=None; writer=None; path=None; count=0; rec_first=None; rec_last=None; rec_missed=0
        def finish():
            nonlocal f,writer,path,count,rec_first,rec_last,rec_missed
            if f is not None:
                f.close()
                meta=dict(samples=count, nominal_rate_Hz=self.rate, missed_samples=rec_missed,
                          duration_s=0 if rec_first is None else (rec_last-rec_first)/self.rate,
                          signal='MCP6002 output via XIAO D0/A0',
                          voltage_scale='nominal 3.6 V / 4096 counts; CSV contains unfiltered samples')
                path.with_suffix('.json').write_text(json.dumps(meta,indent=2))
                self.saved=str(path); self.recording=None; f=None;writer=None
        try:
            with serial.Serial(self.port,115200,timeout=.05) as port:
                port.dtr=True
                until=time.monotonic()+1
                while time.monotonic()<until:port.read(max(1,port.in_waiting))
                port.reset_input_buffer(); decoder=Decoder(); previous=None; first=None
                self.status='Live'
                while not self.stop.is_set():
                    while not self.commands.empty():
                        action,label=self.commands.get_nowait()
                        if action=='start' and f is None:
                            safe=''.join(c if c.isalnum() or c in '-_' else '_' for c in label) or 'capture'
                            folder=ROOT/'data';folder.mkdir(exist_ok=True)
                            path=folder/(datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')+'_'+safe+'.csv')
                            f=path.open('w',newline='');writer=csv.writer(f)
                            writer.writerow(['sample_tick','time_s','adc_raw','voltage_V'])
                            count=0;rec_first=None;rec_last=None;rec_missed=0;self.recording=str(path)
                        elif action=='stop':finish()
                    for rate,ticks,raw in decoder.feed(port.read(max(1,port.in_waiting))):
                        volts=raw.astype(float)*3.6/4096
                        reset=previous is not None and (ticks[0]<=previous or rate!=self.rate)
                        if reset:
                            finish();self.blocks.clear();first=None;previous=None
                            self.status='Device restart detected; recording stopped'
                        if first is None:first=int(ticks[0])
                        gaps=np.diff(ticks)-1;lost=int(gaps.sum())
                        if previous is not None:lost+=max(0,int(ticks[0])-previous-1)
                        times=(ticks-first)/rate
                        breaks=np.r_[previous is not None and ticks[0]-previous>1,np.diff(ticks)>1]
                        if writer is not None:
                            for tick,value,voltage in zip(ticks,raw,volts):
                                if rec_first is None:rec_first=int(tick)
                                if rec_last is not None:rec_missed+=max(0,int(tick)-rec_last-1)
                                writer.writerow([int(tick),(int(tick)-rec_first)/rate,int(value),float(voltage)])
                                rec_last=int(tick);count+=1
                        with self.lock:
                            self.rate=rate;self.samples+=len(raw);self.missed+=lost
                            self.blocks.append((times,volts,breaks))
                            self.last_data=time.monotonic()
                        previous=int(ticks[-1])
        except Exception as exc:self.status=f'ERROR: {exc}'
        finally:
            finish()
            if not self.status.startswith('ERROR'):self.status='Disconnected'
    def view(self):
        with self.lock: blocks=list(self.blocks)
        if not blocks:return None
        return tuple(np.concatenate([b[i] for b in blocks]) for i in range(3))

def main():
    p=argparse.ArgumentParser();p.add_argument('--port');p.add_argument('--snapshot',type=pathlib.Path)
    p.add_argument('--cutoff',type=float,default=300);p.add_argument('--window',type=float,default=10)
    p.add_argument('--restore-bank',type=pathlib.Path)
    a=p.parse_args()
    if not 5 <= a.cutoff <= 1500 or not 1 <= a.window <= 60:p.error('cutoff must be 5–1500 Hz, window 1–60 s')
    if not a.port:
        ports=[x.device for x in list_ports.comports() if x.vid==0x2fe3]
        if len(ports)!=1:p.error('Specify --port; found: '+', '.join(x.device for x in list_ports.comports()))
        a.port=ports[0]
    import matplotlib
    matplotlib.use('Agg' if a.snapshot else 'MacOSX')
    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation
    from matplotlib.widgets import Button,TextBox,CheckButtons,Slider
    cap=Capture(a.port);cap.thread.start()
    detector=SessionLiveDetector(cap)
    if a.restore_bank:detector.restore_bank(a.restore_bank)
    detector.thread.start()
    plt.rcParams.update({'font.size':10,'axes.spines.top':False,'axes.spines.right':False})
    fig,ax=plt.subplots(figsize=(14,8))
    fig.subplots_adjust(left=.09,right=.68,bottom=.43,top=.77)
    fig.canvas.manager.set_window_title('ClimbLink · LOWER live matching')
    fig.suptitle('Throat sensor · live voltage + LOWER matching',fontsize=17,y=.98)
    status=fig.text(.09,.91,'Connecting…',fontsize=10)
    decision=fig.text(.09,.85,'CALIBRATION REQUIRED',fontsize=16,weight='bold')
    detail=fig.text(.09,.80,'Experimental waveform matching · no command is transmitted',fontsize=9)
    line,=ax.plot([],[],lw=.8,color='#356e9b')
    ax.set_ylabel('Sensor voltage (V)');ax.grid(alpha=.2)
    ax.axhline(1.65,ls='--',lw=.8,color='#b07853');ax.set_ylim(1.4,1.9)
    ax.set_xlabel('Seconds relative to latest sample');ax.set_xlim(-a.window,0)
    template_axes=[];template_lines=[];template_empty=[];redo_buttons=[]
    for i,ypos in enumerate([.485]):
        small=fig.add_axes([.76,ypos,.21,.105])
        tl,=small.plot([],[],color='#356e9b',lw=.7)
        small.set(ylim=(1.4,1.9),xlim=(0,5))
        small.set_xticks([0,1,2,3,4,5])
        small.set_title(f'Template {i+1} · empty',loc='left',fontsize=8)
        small.set_yticks([1.4,1.65,1.9]);small.tick_params(labelsize=8)
        small.title.set_fontsize(9);small.grid(alpha=.2)
        small.tick_params(axis='x',labelbottom=True,labelsize=7,pad=1)
        small.axhline(1.65,ls='--',color='#b07853',lw=.6)
        empty=small.text(.5,.5,'Not collected',ha='center',va='center',transform=small.transAxes,fontsize=9)
        redo=Button(fig.add_axes([.875,ypos+.125,.095,.025]),f'Re-record {i+1}')
        redo.on_clicked(lambda event,slot=i:detector.start_calibration(slot))
        template_axes.append(small);template_lines.append(tl);template_empty.append(empty);redo_buttons.append(redo)
    template_caption=fig.text(.76,.215,'One raw template',fontsize=9)
    cal_start=Button(fig.add_axes([.09,.325,.19,.045]),'Start calibration')
    cal_finish=Button(fig.add_axes([.30,.325,.19,.045]),'Finish calibration')
    fig.text(.09,.30,'Say LOWER once per capture. Matching starts after the template is saved.',fontsize=9)
    cal_start.on_clicked(lambda event:detector.start_calibration())
    cal_finish.on_clicked(lambda event:detector.finish_calibration())
    drawn_template_version=[-1]
    text=TextBox(fig.add_axes([.15,.245,.18,.045]),'Label ',initial='test')
    start=Button(fig.add_axes([.36,.245,.14,.045]),'Start recording')
    end=Button(fig.add_axes([.52,.245,.14,.045]),'Stop & save')
    lowpass=CheckButtons(fig.add_axes([.09,.07,.18,.13]),['Low-pass'],[False])
    window=Slider(fig.add_axes([.45,.165,.40,.03]),'Time window (s)',1,60,valinit=a.window,valstep=1)
    cutoff=Slider(fig.add_axes([.45,.095,.40,.03]),'Low-pass (Hz)',5,1500,valinit=a.cutoff,valstep=5)
    def resize_time(value):
        ax.set_xlim(-value,0);fig.canvas.draw_idle()
    window.on_changed(resize_time)
    note=fig.text(.09,.015,'Raw templates are exact start-to-finish captures. Low-pass is off by default; it never changes stored templates.',fontsize=9)
    start.on_clicked(lambda event:cap.commands.put(('start',text.text)))
    end.on_clicked(lambda event:cap.commands.put(('stop','')))
    def update(_):
        result=detector.latest
        label=result.get('result','WAITING')
        decision.set_text(label + (' · '+getattr(detector,'activity','') if label not in ('CALIBRATION REQUIRED','CALIBRATION FAILED') else ''))
        decision.set_color('#287343' if label=='LOWER candidate' else '#a44e35' if label=='NO MATCH' else '#6a6378')
        if result.get('distance') is not None:
            detail.set_text(f"Event {result['event']} | similarity index {result['score']:.0f}/100 (not probability) | distance {result['distance']:.3f} / limit {result['threshold']:.3f} | {result['duration_s']:.2f}s")
            if result.get('template_distances'):
                detail.set_text(detail.get_text()+' | templates: '+', '.join(f'{x:.3f}' for x in result['template_distances']))
        else:detail.set_text(result.get('reason','Experimental waveform matching · no command transmission'))
        if detector.version != drawn_template_version[0]:
            for i,current in enumerate(detector.templates):
                if current is None:
                    template_lines[i].set_data([],[]);template_empty[i].set_visible(True)
                    template_axes[i].set_title(f'Template {i+1} · empty',loc='left',fontsize=8)
                else:
                    template_lines[i].set_data(current['time_s'],current['voltage_V'])
                    template_axes[i].set_xlim(0,5)
                    template_empty[i].set_visible(False)
                    template_axes[i].set_title(f"Template {i+1} · {current['duration_s']:.2f} s",loc='left',fontsize=8)
            count=sum(z is not None for z in detector.templates)
            template_caption.set_text('Template ready · full raw capture' if count else 'Record one template to start')
            drawn_template_version[0]=detector.version
        cal_start.label.set_text('Recording — click Finish' if detector.calibrating else f'Record template {detector.next_slot+1}')
        cal_finish.ax.set_facecolor('#cce4d4' if detector.calibrating else '#eeeeee')
        data=cap.view()
        if data:
            t,v,breaks=data;sel=t>=t[-1]-window.val
            shown=v
            enabled=lowpass.get_status()[0]
            if enabled:
                # Reconstruct the time grid for display only, so gaps do not
                # compress time in the digital filter. CSV is untouched.
                grid=np.arange(t[0],t[-1]+.1/cap.rate,1/cap.rate)
                regular=np.interp(grid,t,v)
                sos=signal.butter(4,min(cutoff.val,.45*cap.rate),fs=cap.rate,output='sos')
                smooth,_=signal.sosfilt(sos,regular,zi=signal.sosfilt_zi(sos)*regular[0])
                shown=np.interp(t,grid,smooth)
            tx=t[sel]-t[-1];vv=shown[sel].copy();vv[breaks[sel]]=np.nan
            line.set_data(tx,vv);ax.set_xlim(-window.val,0)
            ax.set_title(f'Low-pass display · {cutoff.val:.0f} Hz' if enabled else 'Raw data · low-pass bypassed',fontsize=11)
            ax.set_ylim(1.4,1.9)
            loss=100*cap.missed/max(1,cap.samples+cap.missed)
            state='RECORDING' if cap.recording else 'Live — not saving'
            if cap.status!='Live':state=cap.status
            if time.monotonic()-cap.last_data>2:state+=' | No recent data'
            status.set_text(f'{state}   |   {cap.rate} Hz   |   DC {np.mean(v[sel]):.3f} V   |   gaps {loss:.1f}%')
            recent=v[t>=t[-1]-1]
            if detector.ready and len(recent) and not 1.4 <= float(np.median(recent)) <= 1.9:
                decision.set_text('UNCERTAIN · baseline outside display range')
                decision.set_color('#a44e35')
                detail.set_text('Check sensor contact; wait for resting voltage near 1.65 V')
        else:status.set_text(cap.status)
        if cap.saved:note.set_text('Saved raw data: '+pathlib.Path(cap.saved).name)
        return [line]
    def close(_):
        detector.stop.set();detector.thread.join(timeout=3)
        cap.stop.set();cap.thread.join(timeout=3)
    fig.canvas.mpl_connect('close_event',close)
    if a.snapshot:
        time.sleep(4);update(0);fig.savefig(a.snapshot,dpi=140);close(None)
        if cap.samples==0:raise RuntimeError(cap.status)
        print(json.dumps(dict(samples=cap.samples,missing=cap.missed,status=cap.status,snapshot=str(a.snapshot))))
    else:
        animation=FuncAnimation(fig,update,interval=100,cache_frame_data=False)
        try:plt.show()
        finally:close(None)
if __name__=='__main__':main()
