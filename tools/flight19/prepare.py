"""Rotate a bar-length overlap into each loop. The file seam is contiguous audio."""
import subprocess, wave
from pathlib import Path
import numpy as np

base = Path(__file__).resolve().parents[2]/'build/flight19-audio'
for name, seconds, overlap, gain in [('cloud_racer',80,1.5,-6.6),('first_light',40,3,-6.6)]:
    samples = subprocess.check_output(['ffmpeg','-v','error','-i',str(base/(name+'.mp3')),'-ar','48000','-ac','2','-f','f32le','-'])
    x = np.frombuffer(samples,dtype='<f4').reshape(-1,2)[:seconds*48000]
    n = round(48000*overlap)
    phase = np.linspace(0,np.pi/2,n)[:,None]
    mix = x[-n:]*np.cos(phase) + x[:n]*np.sin(phase)
    y = np.concatenate((x[n:-n],mix)) * (10**(gain/20))
    assert np.abs(y).max()<0.98 and np.isfinite(y).all()
    with wave.open(str(base/(name+'.wav')), 'wb') as stream:
        stream.setparams((2,2,48000,0,'NONE','none'))
        stream.writeframes(np.rint(y*32767).astype('<i2').tobytes())
    print(name, len(y)/48000,'s, peak',20*np.log10(abs(y).max()),'dBFS, seam delta',abs(y[0]-y[-1]).max())
