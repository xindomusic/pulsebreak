"""Check the flight, camera, obstruction and firing samples in VisorReview."""
from pathlib import Path
import sys

root = Path(sys.argv[1])
log = (root / 'game.log').read_text()
assert 'Error:' not in log and 'Ensure condition failed' not in log
samples = {}
for line in log.splitlines():
    if 'VISOR_TEST ' not in line:
        continue
    name, *pairs = line.split('VISOR_TEST ')[-1].split()
    samples[name] = {k:float(v) for k,v in (pair.split('=') for pair in pairs)}
    assert (root / (name+'.png')).stat().st_size > 8192

normal, free, focus = (samples[k] for k in ['normal','free','focused'])
turn = normal['yaw'] - free['yaw']
fine = free['yaw'] - focus['yaw']
assert 14 < turn < 19 and 4 < fine < 9, (turn,fine)
assert 5 < normal['pitch']-free['pitch'] < 9
assert samples['slower']['speed']==3 and focus['speed']==4
assert abs(focus['fov']-59)<1 and abs(samples['far']['fov']-87)<1
previous = 0
for name in ('far','aim','near'):
    hit = samples[name]
    assert hit['lock'] and hit['damage']>previous, hit
    previous = hit['damage']
for name in ('side','cover'):
    assert not samples[name]['lock'] and not samples[name]['damage'], samples[name]
land = samples['land']
assert 420 < samples['inair']['z'] < 850 and samples['inair']['pitch'] < -10
assert land['relays']==1 and land['z']==0 and abs(land['y']+630)<190, land
assert abs(land['pitch']+5)<1
print(f"Turn {turn:.1f}°, focused {fine:.1f}°. Range, aim, cover, off-axis and relay checks passed.")
