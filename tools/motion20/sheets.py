"""Convert the fixed Unreal temporal samples and the master bus into review evidence."""
import re, sys, wave, subprocess
from pathlib import Path
from PIL import Image, ImageOps
src=Path(sys.argv[1])
out=Path('qa/motion20')/src.name
out.mkdir(exist_ok=True)
ts=[float(x) for x in re.findall(r'MOTION t=([\d.]+)',(src/'game.log').read_text())]
assert len(ts)==138 and len(list(src.glob('f???.png')))==138
with wave.open(str(src/'mix.wav')) as w:
    duration=w.getnframes()/w.getframerate()
    assert 10<duration<14
print('Frames',len(ts),'max gap',round(max(b-a for a,b in zip(ts,ts[1:])),3),'audio',round(duration,2))
gray=Image.new('L',(960,750))
for i,(name,start,step) in enumerate([('jump',4,1),('glide',24,1),('break',59,1),('ray',80,2),('finale',114,1)]):
    sheet=Image.new('RGB',(4*352,5*220))
    for j in range(20):
        k=start+j*step
        with Image.open(src/f'f{k:03d}.png') as im:
            assert im.size==(960,600)
            if j in (1,5,9,14): gray.paste(ImageOps.grayscale(im).resize((240,150)),((1,5,9,14).index(j)*240,i*150))
            sheet.paste(im.resize((352,220)),(j%4*352,j//4*220))
    sheet.save(out/(name+'.jpg'),quality=93)
gray.save(out/'check.jpg',quality=93)
subprocess.run(['ffmpeg','-v','error','-y','-framerate','12','-i',str(src/'f%03d.png'),'-i',str(src/'mix.wav'),'-c:v','libx264','-pix_fmt','yuv420p','-crf','16','-c:a','aac','-b:a','192k','-movflags','faststart',str(out/'review.mp4')],check=True)
