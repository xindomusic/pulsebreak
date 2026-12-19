"""Check the two overhead input events and the recorded stereo master."""
from pathlib import Path
import re
import sys
import wave

import numpy as np

root = Path(sys.argv[1])
samples = [(float(t), float(z), float(v), int(g)) for t, z, v, g in re.findall(
    r'MOTION t=([\d.]+) z=([-\d.]+) v=([-\d.]+) glide=(\d)', (root/'game.log').read_text())]
assert len(samples) == 138
assert all(a[0] < b[0] for a, b in zip(samples, samples[1:]))
assert all((root/f'f{i:03d}.png').exists() for i in range(138))

durations = []
for action, start, end, low, high in [('tap', 4, 5.6, 950, 1100), ('hold', 5.6, 8.1, 1300, 1550)]:
    event = [s for s in samples if start <= s[0] < end]
    air = [s for s in event if s[1] > 0]
    peak = max(s[1] for s in air)
    assert low < peak < high, (action, peak)
    assert all(s[1] >= 0 for s in event)
    assert event[-1][1:] == (0, 0, 0), (action, event[-1])
    assert sum(a[2] > 0 >= b[2] for a, b in zip(air, air[1:])) == 1
    glide = sum(s[3] for s in air)
    assert glide >= 9 if action == 'hold' else glide == 0
    durations.append(air[-1][0] - air[0][0] + 1/12)
    print(f'{action} peak {peak/100:.2f} m, airborne ~{durations[-1]:.2f} s, {glide} glide frames')
assert durations[1] > durations[0] + .6

with wave.open(str(root/'mix.wav')) as f:
    assert f.getnchannels() == 2 and f.getsampwidth() == 2
    assert 10 < f.getnframes()/f.getframerate() < 14
    data = np.frombuffer(f.readframes(f.getnframes()), dtype='<i2').reshape(-1, 2)/32768.
    assert abs(data).max() < .999 and np.std(data, axis=0).min() > .005
    assert not np.array_equal(data[:, 0], data[:, 1])
    print(f'Stereo {f.getframerate()} Hz, sample peak {20*np.log10(abs(data).max()):.2f} dBFS')
