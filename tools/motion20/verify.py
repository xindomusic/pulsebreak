"""Fail if the recorded input route loses lift, tap/hold distinction, or its audio."""
import re,sys,wave
from pathlib import Path
import numpy as np
root=Path(sys.argv[1])
samples=[(float(t)-3.5,float(z),float(v),int(g)) for t,z,v,g in
         re.findall(r'MOTION t=([\d.]+) z=([-\d.]+) v=([-\d.]+) glide=(\d)', (root/'game.log').read_text())]
assert len(samples)==138
durations=[]
for low,high,glide in [(0,2.06,False),(2.06,4.18,True)]:
    segment=[x for x in samples if low<x[0]<high]
    air=[x for x in segment if x[1]>0]
    assert 205<max(x[1] for x in air)<245
    assert (sum(x[3] for x in air)>6) if glide else not any(x[3] for x in air)
    assert segment[-1][1]==0 and segment[-1][2]==0
    assert min(x[1] for x in segment)>=0
    assert len([1 for a,b in zip(air,air[1:]) if a[2]>0 and b[2]<=0])==1
    durations.append(air[-1][0]-air[0][0]+1/12)
    print('Glide' if glide else 'Tap', 'sampled peak', max(x[1] for x in air),'cm, airborne ~',round(durations[-1],2),'s')
assert durations[1]>durations[0]+.32
with wave.open(str(root/'mix.wav')) as f:
    assert f.getnchannels()==2 and f.getsampwidth()==2
    data=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').reshape(-1,2)/32768.
    assert abs(data).max()<.999 and np.std(data,axis=0).min()>.005
    assert not np.array_equal(data[:,0],data[:,1])
    print('Stereo bus', f.getframerate(),'Hz, peak',round(20*np.log10(abs(data).max()),2),'dBFS')
