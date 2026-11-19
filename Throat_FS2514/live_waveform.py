#!/usr/bin/env python3
"""Live TS14 sensor waveform. USB only: does not flash or change firmware."""
import argparse, csv, datetime, json, pathlib, queue, struct, threading, time
from collections import deque
import numpy as np
import serial
from serial.tools import list_ports
from scipy import signal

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
        self.commands=queue.Queue(); self.blocks=deque(maxlen=4200)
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
    a=p.parse_args()
    if not 5 <= a.cutoff <= 1500 or not 1 <= a.window <= 30:p.error('cutoff must be 5–1500 Hz, window 1–30 s')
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
    plt.rcParams.update({'font.size':10,'axes.spines.top':False,'axes.spines.right':False})
    fig,ax=plt.subplots(figsize=(12,7))
    fig.subplots_adjust(left=.09,right=.97,bottom=.36,top=.84)
    fig.canvas.manager.set_window_title('ClimbLink · Live throat sensor')
    fig.suptitle('Throat sensor · live voltage',fontsize=17,y=.98)
    status=fig.text(.09,.9,'Connecting…',fontsize=10)
    line,=ax.plot([],[],lw=.8,color='#356e9b')
    ax.set_ylabel('Sensor voltage (V)');ax.grid(alpha=.2)
    ax.axhline(1.65,ls='--',lw=.8,color='#b07853');ax.set_ylim(1.4,1.9)
    ax.set_xlabel('Seconds relative to latest sample');ax.set_xlim(-10,0)
    text=TextBox(fig.add_axes([.17,.245,.30,.045]),'Label ',initial='test')
    start=Button(fig.add_axes([.51,.245,.17,.045]),'Start recording')
    end=Button(fig.add_axes([.70,.245,.17,.045]),'Stop & save')
    lowpass=CheckButtons(fig.add_axes([.09,.07,.18,.13]),['Low-pass'],[True])
    window=Slider(fig.add_axes([.45,.165,.40,.03]),'Time window (s)',1,30,valinit=a.window,valstep=1)
    cutoff=Slider(fig.add_axes([.45,.095,.40,.03]),'Low-pass (Hz)',5,1500,valinit=a.cutoff,valstep=5)
    def resize_time(value):
        ax.set_xlim(-value,0);fig.canvas.draw_idle()
    window.on_changed(resize_time)
    note=fig.text(.09,.015,'Low-pass changes display only; CSV always saves original samples. Uncheck Low-pass to see raw voltage.',fontsize=9)
    start.on_clicked(lambda event:cap.commands.put(('start',text.text)))
    end.on_clicked(lambda event:cap.commands.put(('stop','')))
    def update(_):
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
        else:status.set_text(cap.status)
        if cap.saved:note.set_text('Saved raw data: '+pathlib.Path(cap.saved).name)
        return [line]
    def close(_):cap.stop.set();cap.thread.join(timeout=3)
    fig.canvas.mpl_connect('close_event',close)
    if a.snapshot:
        time.sleep(4);update(0);fig.savefig(a.snapshot,dpi=140);close(None)
        if cap.samples==0:raise RuntimeError(cap.status)
        print(json.dumps(dict(samples=cap.samples,missing=cap.missed,status=cap.status,snapshot=str(a.snapshot))))
    else:
        animation=FuncAnimation(fig,update,interval=100,cache_frame_data=False)
        plt.show();close(None)
if __name__=='__main__':main()
