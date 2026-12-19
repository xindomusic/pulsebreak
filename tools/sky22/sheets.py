"""Verify the fixed review capture and preserve the stereo master."""
import sys, wave, subprocess
from pathlib import Path
import numpy as np
from PIL import Image, ImageOps
src=Path(sys.argv[1])
out=Path('qa/sky22')/src.name
out.mkdir(exist_ok=True,parents=True)
check=Image.new('L',(1120,700))
for i in range(4):
    sheet=Image.new('RGB',(1680,1050))
    for j in range(4):
        k=i*4+j
        with Image.open(src/f's{k:02}.png') as im:
            assert im.size==(1120,700)
            sheet.paste(im.resize((840,525)),(j%2*840,j//2*525))
            check.paste(ImageOps.grayscale(im).resize((280,175)),(j*280,i*175))
    sheet.save(out/f'{i}.jpg',quality=94)
check.save(out/'check.jpg',quality=92)
with wave.open(str(src/'mix.wav')) as w:
    assert w.getnchannels()==2 and w.getsampwidth()==2
    dur=w.getnframes()/w.getframerate()
    x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2)/32768
    assert 23<dur<31 and x.std(axis=0).min()>.003 and not np.array_equal(x[:,0],x[:,1])
    print(w.getframerate(),dur,'seconds, peak',20*np.log10(abs(x).max()),'dBFS')
subprocess.run(['ffmpeg','-v','error','-y','-i',str(src/'mix.wav'),'-b:a','224k',str(out/'mix.mp3')],check=True)
