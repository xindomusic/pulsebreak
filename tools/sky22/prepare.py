"""Deterministic 48 kHz stereo masters from archived source takes."""
from pathlib import Path
import numpy as np
import subprocess as sp
import wave
root=Path(__file__).resolve().parents[2]
rate=48000

def load(name, filters='highpass=f=27'):
    src=root/'docs/audio/sky22'/(name+'.mp3')
    data=sp.check_output(['ffmpeg','-v','error','-i',str(src),'-af',filters,'-ar',str(rate),'-ac','2','-f','f32le','-'])
    return np.frombuffer(data,'<f4').reshape(-1,2).copy()

def save(bank,name,x):
    folder=root/'build/sky22'/bank
    folder.mkdir(exist_ok=True,parents=True)
    assert np.isfinite(x).all() and np.max(abs(x))<.98
    with wave.open(str(folder/(name+'.wav')),'wb') as out:
        out.setparams((2,2,rate,0,'NONE','NONE'))
        out.writeframes((x*32767).round().astype('<i2').tobytes())
    print(name,round(len(x)/rate,2),round(20*np.log10(x.std()),1),round(abs(x).max(),2))

def music(name,seconds,bar,start):
    x=load(name,'highpass=f=29,acompressor=threshold=0.15:ratio=2:attack=15:release=180')
    # Overlap one bar, ending before encoder padding and the final cadence.
    end=int((seconds-bar)*rate)
    span=int((bar-.08)*rate)
    f=np.linspace(0,np.pi/2,span)[:,None]
    x[:span]=x[:span]*np.sin(f)+x[end:end+span]*np.cos(f)
    x=np.roll(x[:end],-int(start*rate),axis=0)
    x=.91*np.tanh(x*(.186/x.std()))
    assert abs(x[0]-x[-1]).max()<.09
    save('SkyMusic',name,x)

music('ascendant',72,2,49)
music('singularity',48,1.5,0)
music('aphelion',36,3,17)

# Cut at source transients. Each cue has a low-frequency envelope and
# asymmetric early reflections. Limit the sum, keeping left/right linked.
from functools import lru_cache
@lru_cache(None)
def source(name,cut):
    return load(name,'highpass=f=42,lowpass=f='+str(cut))

def cue(name,duration,layers,sub=None,pan=False):
    n=round(duration*rate)
    x=np.zeros((n,2))
    for take,level,start,speed,delay,cut in layers:
        a=source(take,cut)[round(start*rate):]
        off=round(delay*rate)
        ix=np.arange(n-off)*speed
        ix=ix[ix<len(a)-1]
        j=ix.astype(int)
        b=a[j]+(a[j+1]-a[j])*(ix-j)[:,None]
        blocks=b[:len(b)//960*960].reshape(-1,1920)
        x[off:off+len(b)]+=b*level/max(.002,blocks.std(axis=1).max())
    t=np.arange(n)/rate
    if sub:
        lo,hi,fall,tail,level=sub
        phase=2*np.pi*(t*lo+(hi-lo)*fall*(1-np.exp(-t/fall)))
        x+=(level*np.sin(phase)*np.exp(-t/tail))[:,None]
    if name in ('upgrade','core'):
        # Two soft tuned returns, biased to opposite sides of the cockpit.
        notes=(293.665,440.,659.255) if name=='upgrade' else (440.,587.33)
        for j,f in enumerate(notes):
            age=np.maximum(0,t-.116*j-.023)
            env=(1-np.exp(-age*95))*np.exp(-age*3.7)
            for ch in (0,1):
                phase=age*2*np.pi*f*(1.001 if ch else .999)
                x[:,ch]+=.19*env*(np.sin(phase)+.35*np.sin(2.001*phase)+.17*np.sin(3.01*phase))
    dry=x.copy()
    for channel in (0,1):
        for ms,g in [(13+channel*6,.12),(59-channel*18,.095),(97+channel*28,.058),(159-channel*9,.04)]:
            k=ms*48
            x[k:,channel]+=g*dry[:-k,1-channel]
    x*=np.minimum(1,t/.001)[:,None]*np.minimum(1,(duration-t)/min(.31,duration*.34))[:,None]**2
    x=.88*np.tanh(x)
    save('SkyFX',name,x)
    if pan:
        for sign,suffix in [(-1,'_L'),(1,'_R')]:
            y=x.copy()
            side=1 if sign<0 else 0
            y[14:,side]=x[:-14,side]*.45
            y[:14,side]=0
            save('SkyFX',name+suffix,y)

# take, gain, in-point, playback rate, delay, low-pass frequency
cue('lance',.36,[('slug',.28,0,.84,0,7300),('armor',.08,.171,1.4,.06,5400)],(70,311,.036,.078,.51))
cue('second',.41,[('railshot',.21,.253,1.21,0,5100),('slug',.14,0,.89,0,6400)],(65,243,.035,.088,.43))
cue('kinetic_fire',.53,[('railshot',.27,.237,.74,0,4600),('feet',.13,0,.81,.012,6500)],(63,245,.023,.088,.38),True)
cue('spall',.38,[('armor',.17,.145,1.04,0,6900),('wreck',.1,.12,1.3,0,4900)],None,True)
cue('rupture',1.37,[('wreck',.32,.087,.82,0,4800),('reactor',.29,.05,1.47,.039,950),('armor',.17,.15,.71,.17,6800)],(44,168,.047,.17,.31),True)
cue('booster',1.18,[('feet',.28,0,.81,0,4200),('ignition',.36,0,1.14,.04,1200),('transit',.18,.17,1.68,.02,5200)],(54,230,.043,.19,.29))
cue('slipstream',3.15,[('cruise',.19,.02,1.,0,950),('transit',.105,.12,.68,.09,2400)])
cue('brake',.52,[('phase',.17,.48,1.18,0,3700),('armor',.13,.145,.83,.02,4700)])
cue('touchdown',.82,[('feet',.29,0,.72,0,6500),('armor',.16,.154,.93,.07,4400)],(47,157,.048,.144,.41))
cue('dash',.79,[('phase',.22,.032,1.23,0,4700),('ignition',.29,0,1.65,0,2100)],(64,345,.049,.12,.35))
cue('focus',1.04,[('charge',.091,0,.79,0,2100),('cruise',.19,.1,1.,0,1350),('transit',.14,.05,.91,.01,3100)])
cue('discharge',1.93,[('beam',.24,0,.81,0,3700),('ignition',.31,0,.84,0,1700),('phase',.11,.14,.62,.27,2600)],(63,126,.13,.65,.28))
cue('pulse',2.24,[('detonate',.32,0,1.31,0,3600),('slug',.3,0,.55,0,5600),('beam',.15,0,1.03,.074,4000)],(49,148,.066,.27,.42))
cue('collapse',4.03,[('reactor',.37,0,.95,0,1900),('wreck',.29,.1,.66,0,5700),('transit',.16,.016,1.57,.15,5400),('armor',.13,.146,.6,.58,4800)],(46,214,.058,.39,.45))
cue('core',1.08,[('acquire',.054,0,.73,0,4100),('phase',.08,.18,.96,0,2500),('shield',.075,0,.82,.02,5100)])
cue('absorb',.67,[('shield',.25,0,1.12,0,4600),('slug',.13,0,.84,.02,4400)])
cue('upgrade',1.7,[('transit',.14,.28,1.14,0,2900),('acquire',.027,0,.52,.08,3300),('armor',.044,.15,.79,0,5200)])
cue('hit',.24,[('armor',.23,.216,1.12,0,5800)])
cue('ready',.6,[('armor',.09,.145,.94,0,5100),('acquire',.085,0,1.11,0,5200)])
