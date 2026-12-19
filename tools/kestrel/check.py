"""Validate the KestrelReview controller replay in editor or packaged logs."""
from pathlib import Path
import re
import sys

root=Path(sys.argv[1])
log=(root/'game.log').read_text()
assert 'Error:' not in log and 'Ensure condition failed' not in log
assert log.count('KESTREL sections=20 finish=1')==1, 'Lost the model or reloaded the run after R'
assert log.count('SKY_ENTER sector=1 ')==1
assert 'SKY_ENTER sector=4 ' in log
game=log.split('SKY_ENTER sector=1 ')[1]
assert 'KESTREL_VIEW pilot=0 hero=1 tactical=0' in game
pilot=game.split('KESTREL_VIEW pilot=1 hero=0 tactical=0')[1]
assert 'KESTREL_VIEW pilot=0 hero=0 tactical=1' in pilot
m=re.search(r'KESTREL_INPUT pilot=1 zoom=([\d.]+) yaw=([-\d.]+) pitch=([-\d.]+)',pilot)
assert m, 'No first-person input'
zoom,yaw,pitch=map(float,m.groups())
assert zoom>.95 and 71<yaw<75 and -9<pitch<-4,(zoom,yaw,pitch)
for shot in ['portrait']+[f's{k:02}' for k in range(16)]:
    assert (root/(shot+'.png')).stat().st_size>8192
print(f'R left the run intact. C zoom {zoom}, V heading {yaw}, pitch {pitch}, V returned to tactical.')
