"""Build Jump Rift's custom font resources from a TTF/OTF. Requires Pillow and fonttools."""
import json,sys,math
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
from fontTools.ttLib import TTFont
base=Path(__file__).parent
source=Path(sys.argv[1]) if len(sys.argv)>1 else base/'RiftSpecimen.ttf'
out=Path(sys.argv[2]) if len(sys.argv)>2 else base/'Duel'
art=out/'Art'; digits=art/'battle-hud';digits.mkdir(exist_ok=True,parents=True)
must=set(range(32,127))|{215,225,233,243,333,363,8211,8212,8230}
cmap=TTFont(source).getBestCmap()
if not must.issubset(cmap): raise ValueError('Missing required characters '+repr(sorted(must-set(cmap))))
keys=sorted(must|{k for k in cmap if k<=383 or 8192<=k<=8740})
meta=dict(size=1024,em=52,faces={})
for role,pixel,tracking in [('type_title',50,2),('type_body',52,1)]:
 font=ImageFont.truetype(str(base/'RiftSpecimen-Text.ttf' if role=='type_body' and len(sys.argv)==1 else source),pixel)
 # Use baseline-relative font metrics. Runtime subtracts 7 from bearingY.
 atlas=Image.new('RGBA',(1024,1024),(255,255,255,0));d=ImageDraw.Draw(atlas)
 info=meta['faces'][role]={};x=y=4;row=0
 for key in keys:
  ch=chr(key);l,t,r,b=font.getbbox(ch,anchor='ls')
  w=r-l;h=b-t
  if x+w+4>1024:x=4;y+=row+6;row=0
  assert y+h+4<=1024
  d.text((x-l,y-t),ch,anchor='ls',font=font,fill='white')
  info[str(key)]=[x,y,w,h,l,(51 if role=='type_body' else 49)+t,round(font.getlength(ch)+tracking,3)]
  x+=w+6;row=max(row,h)
 atlas.save(art/(role+'.png'))
for i in range(10):
 font=ImageFont.truetype(str(source),136)
 bitmap=Image.new('RGBA',(81,128),(255,255,255,0));d=ImageDraw.Draw(bitmap)
 l,t,r,b=font.getbbox(str(i))
 if r-l>79 or b-t>126:raise ValueError('Digit exceeds LP tile')
 d.text(((81-r-l)/2,(128-b-t)/2),str(i),font=font,fill='white',stroke_width=3,stroke_fill='#120f0d')
 bitmap.save(digits/(str(i)+'.png'))
(out/'Type.json').write_text(json.dumps(meta,separators=(',',':')),encoding='utf-8')
print(source.name,len(keys),'characters per atlas')
