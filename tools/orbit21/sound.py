"""Synthesize Orbit flight and combat cues offline. Requires NumPy."""
from pathlib import Path
import wave
import numpy as np

OUT = Path(__file__).resolve().parents[2] / 'build/orbit21/foley'
OUT.mkdir(parents=True, exist_ok=True)
SR = 48000
rng = np.random.default_rng(219)


class Cue:
    def __init__(self, seconds):
        self.t = np.arange(round(seconds*SR))/SR
        self.samples = np.zeros((len(self.t), 2))

    def add(self, signal, pan=0., delay=0.):
        offset = round(delay*SR)
        level = np.sqrt(1 + np.asarray(pan)[..., None]*np.array([-1, 1]))
        self.samples[offset:] += (signal[:, None]*level)[:len(self.t)-offset]

    def tone(self, frequency):
        return np.sin(2*np.pi*np.cumsum(np.broadcast_to(frequency, self.t.shape))/SR)

    def env(self, decay, attack=.001):
        return (1-np.exp(-self.t/attack))*np.exp(-self.t/decay)

    def wash(self, low, high, level, delay=0, width=.92):
        f = np.fft.rfftfreq(len(self.t), 1/SR)
        band = np.exp(-(f/high)**4-(low/(f+.1))**4)
        for pan in [-width, width]:
            noise = np.fft.irfft(np.fft.rfft(rng.normal(size=len(self.t)))*band, n=len(self.t))
            self.add(noise/noise.std()*level, pan, delay)

    def save(self, name, reflections=.12):
        # Cross-channel reflections from the deck, side walls and distant gantry.
        for ms, gain in [(28, 1), (63, .73), (121, .48), (185, .29), (296, .17)]:
            n = ms*48
            self.samples[n:] += self.samples[:-n, ::-1].copy()*reflections*gain
        x = .91*np.tanh(self.samples*1.95/np.max(abs(self.samples)))
        x *= np.minimum(1, (self.t[-1]-self.t)/.065)[:, None]
        with wave.open(str(OUT/(name+'.wav')), 'wb') as w:
            w.setparams((2, 2, SR, 0, 'NONE', 'none'))
            w.writeframes(np.rint(x*32767).astype('<i2').tobytes())


# Unlock, pressure pulse and two nozzles spooling up in succession.
c = Cue(1.19)
t = c.t
c.wash(1100, 7200, .34*c.env(.016))
c.add(c.tone(52+205*np.exp(-t/.025))*c.env(.21)*1.45, delay=.029)
c.wash(54, 285, .56*c.env(.24, .012), .025, .51)
c.wash(300, 1750, .26*c.env(.29, .035), .046)
for side in [-1, 1]:
    pitch = (115+305*(1-np.exp(-t/.32)))*(1+side*.017)
    c.add((c.tone(pitch)+.29*c.tone(2*pitch))*.36*c.env(.32, .088), side*.83, .05+side*.023)
    c.wash(2200, 7600, .062*c.env(.32, .095), .05+side*.023)
c.save('booster', .18)

# Wing lock, wide turbulent slipstream and a pair of beating harmonics.
c = Cue(2.55)
t = c.t
hold = np.minimum(1, t/.21)*np.minimum(1, (t[-1]-t)/.31)
for side in [-1, 1]:
    c.add(c.tone(627+side*85)*c.env(.057)*.46, side*.86, .06+side*.045)
    f = (154+29*np.sin(4*t)+11*np.sin(9*t))*(1+side*.019)
    c.add((c.tone(f)+.46*c.tone(3*f))*.19*hold, .82*side)
c.wash(95, 620, .26*hold*(1+.2*np.sin(12*t)))
c.wash(1500, 4500, .055*hold)
c.add(c.tone(870-582*np.minimum(t, 1))*.18*c.env(.49, .1), np.sin(t*5)*.94)
c.save('slipstream')

c = Cue(.84)
t = c.t
c.wash(165, 1250, .4*c.env(.25, .15))
c.wash(1800, 7100, .13*c.env(.28, .2))
c.add(c.tone(466*np.exp(-t*3)+54)*.36*c.env(.26, .048), .7*np.cos(7*t))
c.save('brake')

# Carbine capacitor discharge and short ceramic strike.
c = Cue(.42)
t = c.t
c.add(c.tone(76+530*np.exp(-t/.015))*c.env(.074))
c.add(c.tone(352+2620*np.exp(-t/.042))*.45*c.env(.079), .64*np.sin(t*29))
c.wash(900, 6700, .26*c.env(.029))
c.save('lance', .18)

c = Cue(.47)
for freq, pan in [(816, -.79), (1673, .68), (2730, .08)]:
    c.add(c.tone(freq)*.42*c.env(.049), pan, .011*(pan+1))
c.wash(400, 5200, .49*c.env(.021))
c.save('spall')

# Moving energy band with an unpitched electrical fringe over a stable bass.
c = Cue(1.94)
t = c.t
hold = np.minimum(1, t/.018)*np.exp(-np.maximum(0, t-1.33)*8)
c.add(c.tone(48+152*np.exp(-t/.038))*c.env(.16)*1.42)
c.add(.48*c.tone(63+2*np.sin(24*t))*hold)
for side in [-1, 1]:
    f = (285+100*np.cos(t*3)+7*np.sin(t*40))*(1+.012*side)
    c.add((c.tone(f)+.38*c.tone(2.007*f))*.21*hold, .86*side)
c.wash(230, 1870, .137*hold*(1+.27*np.sin(103*t)))
c.wash(2500, 6000, .038*hold*(1+.5*np.sin(163*t)))
for i in range(16):
    c.add(c.tone(571+1590*np.exp(-t/.023))*.23*c.env(.043), (i-8)/9, i*.082)
c.save('discharge', .21)

# A second, low-frequency detonation follows the initial armor failure.
c = Cue(2.65)
t = c.t
c.add(c.tone(39+92*np.exp(-t/.065))*c.env(.48, .014), delay=.22)
c.wash(31, 170, .52*c.env(.52, .021), .24, .48)
c.wash(160, 1520, .21*c.env(.32, .028), .48)
for i in range(22):
    c.wash(730, 4600, .24*c.env(.025), rng.uniform(.38, 1.64))
c.save('aftershock', .23)
