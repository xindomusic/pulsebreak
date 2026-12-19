"""Deterministic stereo Foley for the Courier, rendered offline at 48 kHz."""
from pathlib import Path
import numpy as np
import wave

out=Path(__file__).resolve().parents[2]/'build/motion20/foley'
out.mkdir(parents=True,exist_ok=True)
sr=48000
rng=np.random.default_rng(215)
def start(length):
    global t,a
    t=np.arange(round(length*sr))/sr
    a=np.zeros((len(t),2))
def env(d,att=.001):
    return (1-np.exp(-t/att))*np.exp(-t/d)
def tone(f):
    return np.sin(2*np.pi*np.cumsum(np.broadcast_to(f,t.shape))/sr)
def noise(lo,hi):
    f=np.fft.rfftfreq(len(t),1/sr)
    x=np.fft.irfft(np.fft.rfft(rng.normal(size=len(t)))*np.exp(-(f/hi)**4-(lo/(f+.1))**4),n=len(t))
    return x/x.std()
def add(x,at=0,pan=0):
    k=int(at*sr)
    if k<len(t): a[k:]+=x[:len(t)-k,None]*np.sqrt([1-pan,1+pan])
def steel(freq,decay,level,at=0,pan=0):
    for i,h in enumerate((1,1.49,2.73,4.21,6.65)):
        add(level/(1+i)*tone(freq*h)*env(decay/(1+.28*i)),at,pan)
def air(lo,hi,d,attack,level,at=0):
    for pan in [-.8,.8]: add(noise(lo,hi)*env(d,attack)*level,at,pan)
def save(name,peak=.82):
    # Sparse, short early reflections from the metal deck.
    for ms,g in [(23,.117),(47,.072),(86,.045),(133,.027)]:
        n=ms*48
        a[n:]+=a[:-n,::-1].copy()*g
    a[:]*=np.minimum(1,(t[-1]-t)/.06)[:,None]
    x=np.tanh(a*1.55/np.max(abs(a)))*peak
    with wave.open(str(out/(name+'.wav')),'wb') as w:
        w.setparams((2,2,sr,0,'NONE','none'))
        w.writeframes(np.rint(x*32767).astype('<i2').tobytes())
    print(name,round(20*np.log10(np.mean(x*x)**.5),1))
start(.85)
steel(365,.038,.36)
add(tone(72+136*np.exp(-t/.025))*env(.085)*1.2,.052)
air(100,510,.14,.012,.45,.049)
air(1100,5800,.078,.004,.15,.04)
add(tone(200+490*(1-np.exp(-t/.18)))*env(.105,.05)*.58,.06)
save('liftoff')
start(1.1)
air(160,910,.41,.116,.30)
air(1600,3200,.21,.10,.038)
for i in [1,1.016]: add(tone(i*(164+62*np.exp(-t/.21)+4*np.sin(41*t)))*env(.42,.13)*.24,0,(i-1)*80-.64)
steel(740,.18,.12,.05)
save('sail',.53)
start(.84)
add(tone(46+119*np.exp(-t/.021))*env(.125)*1.25)
air(45,267,.081,.001,.55)
air(430,4200,.018,.001,.28)
for at,pan in [(0,-.35),(.037,.37),(.147,0)]:
    steel(146+at*234,.089,.50 if at<.1 else .14,at,pan)
    add(noise(770,4700)*env(.017)*.17,at,pan)
save('touchdown',.92)

# Continuous energy: winding glass harmonics, doppler sweep, stereo arc texture.
start(1.10)
f=124+355*t**2
for i in [1,2.004,3.013]:
    add(tone(f*i)*(.045+.23*t**2)/i)
air(540,2000,.54,.34,.15)
for k in [.02,.32,.57,.76,.89]: steel(456+300*k,.043,.15,k)
save('focus',.66)
start(1.83)
hold=np.minimum(1,t/.022)*np.exp(-np.maximum(0,t-1.36)*10)
freq=85+91*np.exp(-t*6)+24*np.sin(2.12*t+.62)+4*np.sin(24*t)
add(tone(55+245*np.exp(-t/.039))*env(.136)*1.15)
air(90,480,.115,.008,.45)
for i in [1,2.01,3.02,4.019,7.1]:
    add(.48/i**.8*tone(freq*i)*hold*(.84+.16*np.sin(92*t)))
for pan in [-.87,.87]:
    add(noise(310,1850)*hold*(.08+.045*np.sin(43*t+pan)),0,pan)
    add(noise(1600,5100)*hold*.028*(1+.73*np.sin(135*t+pan)),0,pan)
for k in range(20):
    add(noise(800,4400)*env(.012)*.12,rng.uniform(.01,1.35),rng.uniform(-1,1))
save('corona',.93)
start(.39)
add(tone(84+265*np.exp(-t/.013))*env(.051))
steel(354,.054,.34)
air(200,2200,.026,.0007,.27)
add(noise(2000,5250)*env(.014)*.124,.044)
save('arc',.72)
start(1.51)
for i in [1,1.012,2.01]:
    add(tone(i*(123+73*np.exp(-t/.162)+7*np.sin(15*t)))*.21/i,0, -.53 if i==1 else .53)
for pan in [-.8,.8]:
    add((noise(90,520)*.19+noise(1200,3100)*.05)*(1+.24*np.sin(41*t+pan)),0,pan)
a[:]*=(np.minimum(1,t/.1)*np.minimum(1,(1.51-t)/.29))[:,None]
save('turbine',.62)

# Rupture: short pressure wave, bent plate and asynchronous falling fragments.
for boss in [False,True]:
    start(2.42 if boss else 1.08)
    size=1.0 if boss else .61
    add(tone(46/size+149*np.exp(-t/.022))*env(.235*size)*1.23)
    air(52,370,.21*size,.004,.54)
    air(300,2170,.078,.002,.32)
    air(2200,5800,.039,.001,.14)
    steel(126/size,.15*size,.39,.023)
    if boss:
        air(44,232,.38,.017,.36,.26)
        air(380,3500,.19,.005,.12,.31)
        add(tone(41+164*np.exp(-t/.16))*env(.42)*.89,.29)
        add(tone(78+418*np.exp(-t/.47))*env(.6,.07)*.21,.14)
        steel(93,.43,.42,.29)
    for k in range(29 if boss else 10):
        at=.1+rng.exponential(.41)*size
        pan=rng.uniform(-.85,.85)
        steel(rng.uniform(328,1790),rng.uniform(.031,.134),.24*np.exp(-at*.85),at,pan)
        add(noise(1300,6400)*env(.016)*.13,at,pan)
    save('collapse' if boss else 'rupture',.95)
