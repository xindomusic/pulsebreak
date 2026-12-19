"""Build grayscale thumbnail evidence from unaltered native captures."""
from pathlib import Path
import sys
from PIL import Image, ImageOps
root=Path(sys.argv[1]); files=sorted(root.glob('[0-9][0-9]_*.png'))
assert len(files)==12, f'Expected12 captures got{len(files)}'
canvas=Image.new('RGB',(1080,900))
for i,p in enumerate(files):
 im=Image.open(p); assert im.size==(1440,900)
 im=ImageOps.grayscale(im); im.thumbnail((360,225)); canvas.paste(im,((i%3)*360,(i//3)*225))
canvas.save(root/'grayscale-sheet.jpg')
print('12 native captures; grayscale sheet generated. Requires visual inspection, not automated quality claim.')
