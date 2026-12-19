"""Make a side by side inspection clip with the final stereo master."""
import re, subprocess, datetime
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
root=Path('build/motion20')
header=Image.new('RGB',(1920,70),'#091019')
draw=ImageDraw.Draw(header)
face=ImageFont.truetype('unreal/Content/Fonts/BarlowCondensed-SemiBold.ttf',34)
small=ImageFont.truetype('unreal/Content/Fonts/IBMPlexMono-Medium.ttf',19)
for i,(name,label,color) in enumerate([('baseline','BEFORE','#d6d9dc'),('final','AFTER','#47e1ff')]):
    x=i*960
    draw.rectangle((x+24,19,x+30,52),fill=color)
    draw.text((x+50,11),label,font=face,fill=color)
    draw.text((x+180,24),('FLIGHT 19' if i==0 else 'MOTION 20    +    LIVE GAME MIX'),font=small,fill='#adc0cd')
    stamps=[datetime.datetime.strptime(x,'%Y.%m.%d-%H.%M.%S:%f') for x in re.findall(r'\[([\d.:-]+)\].*MOTION t=',(root/name/'game.log').read_text())]
    assert len(stamps)==138
    # Use the original sampling instants rather than accelerating through hitches.
    with (root/(name+'.txt')).open('w') as stream:
        for j,(a,b) in enumerate(zip(stamps,stamps[1:])):
            stream.write(f"file '{name}/f{j:03d}.png'\nduration {(b-a).total_seconds()}\n")
        stream.write(f"file '{name}/f137.png'\n")
header.save(root/'title.png')
subprocess.run(['ffmpeg','-y','-loglevel','error','-f','concat','-i',str(root/'baseline.txt'),
    '-f','concat','-i',str(root/'final.txt'),'-i',str(root/'title.png'),'-i',str(root/'final/mix.wav'),
    '-filter_complex','[0:v]fps=25[l];[1:v]fps=25[r];[l][r]hstack=inputs=2[frames];[2:v][frames]vstack=inputs=2,format=yuv420p[out]',
    '-map','[out]','-map','3:a','-c:v','libx264','-crf','17','-c:a','aac','-b:a','192k','-movflags','faststart','qa/motion20/comparison.mp4'],check=True)
