"""Original LOWER matching on an internal copy; raw enrollment remains untouched."""
import numpy as np
from scipy import ndimage
from lower_detector import Matcher,features,preprocess

ALGORITHM='lower_v1_dtw160_spectral_65_35'

def build_matcher(t,v):
    t=np.asarray(t);v=np.asarray(v)
    u,x=preprocess(t,v)
    if len(x)<320:raise ValueError('Too short for a complete LOWER.')
    energy=np.sqrt(np.maximum(0,ndimage.uniform_filter1d(x*x,size=160)))
    noise=max(.0005,float(np.percentile(energy,20)));peak=float(energy.max())
    if peak<max(.006,noise*2.5):raise ValueError('No clear LOWER found. Record one word, then finish.')
    active=energy>max(noise*2,peak*.16)
    active=ndimage.binary_closing(active,structure=np.ones(320))
    labels,count=ndimage.label(active);regions=[]
    for i in range(1,count+1):
        ix=np.flatnonzero(labels==i)
        if len(ix)/8000>=.16:regions.append((float(np.sum(energy[ix]**2)),int(ix[0]),int(ix[-1])))
    if not regions:raise ValueError('Only short spikes found; please record LOWER again.')
    regions.sort(reverse=True);_,a,b=regions[0]
    if len(regions)>1 and regions[1][0]>.35*regions[0][0]:raise ValueError('Several strong events found. Record LOWER once.')
    start=max(u[0],u[a]-.04);end=min(u[-1],u[b]+.06)
    mask=(t>=start)&(t<=end);mt=t[mask]-t[mask][0];mv=v[mask]
    if not .25<=mt[-1]<=1.4:raise ValueError('Detected word duration outside 0.25–1.4 s.')
    # Exactly the v1 feature functions and weights from lower_detector.py.
    matcher=Matcher.__new__(Matcher);matcher.wave,matcher.spec=features(mt,mv)
    matcher.limit=.16;matcher.enrollment_scores=[]
    matcher.algorithm=ALGORITHM
    return matcher,noise,dict(start_s=float(start-t[0]),end_s=float(end-t[0]),duration_s=float(mt[-1]))
