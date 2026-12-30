#!/usr/bin/env python3
"""Build the one static native background from the user's pinned v3.8.0 art.
Development-only script; no Python or renderer is used by the plugin."""
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import numpy as np,random,sys,hashlib
from pathlib import Path
src=Path(sys.argv[1]); out=Path(sys.argv[2]); srcbytes=src.read_bytes()
assert hashlib.sha1(f'blob {len(srcbytes)}\0'.encode()+srcbytes).hexdigest()=='2aabb34ac60b402fb738ff450dd1cab211a57ac3', 'unexpected source artwork'
im=Image.open(src).convert('RGB').resize((1280,720),Image.Resampling.LANCZOS)
a=np.asarray(im).astype(np.float32)
# Retain purple paint, chrome, slime and logo; tame bright baked purple light
# to read as unanimated purple material instead of an electrical bloom.
r,g,b=a[:,:,0],a[:,:,1],a[:,:,2]
purple=np.clip((np.minimum(r,b)-g-5)/105,0,1)
bright=np.clip((np.maximum(r,b)-58)/150,0,1)
strength=.44*purple*bright
# preserve bright neutral metallic branding; reduce baked purple effects only
a=a*(1-strength[:,:,None])
im=Image.fromarray(np.uint8(np.clip(a,0,255))); d=ImageDraw.Draw(im)
rng=np.random.default_rng(8)
def metal_panel(box,base,top,vignette=4):
 x0,y0,x1,y1=box; w=x1-x0;h=y1-y0
 y=np.linspace(0,1,h)[:,None];x=np.linspace(-1,1,w)[None,:]
 val=(1-y)*top+y*base-vignette*x*x+rng.normal(0,1.1,(h,w))
 val=np.uint8(np.clip(val,0,255))
 patch=Image.fromarray(np.stack([val,np.uint8(val*.965),np.uint8(np.clip(val*1.055,0,255))],axis=-1))
 im.paste(patch,(x0,y0))
 d.rounded_rectangle((x0,y0,x1-1,y1-1),radius=3,outline=(72,65,77),width=1)
 d.line((x0+5,y0+2,x1-6,y0+2),fill=(68,64,72))
 d.line((x0+5,y1-2,x1-6,y1-2),fill=(9,8,13))
# The disabled tuner is replaced with a static engraved Lite badge inside the
# original metallic bezel. No scale, needle, pitch display or label remains.
metal_panel((119,125,286,206),18,36,3)
metal_panel((150,210,263,235),31,40,2)
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf',24)
d.text((203,166),'LITE',font=font,anchor='mm',fill=(6,5,9),stroke_width=1,stroke_fill=(6,5,9))
d.text((203,164),'LITE',font=font,anchor='mm',fill=(211,203,218))
d.line((155,184,251,184),fill=(88,69,99),width=1)
# Former meter apertures become symmetrical static grille plates inside the
# original housings. Remove all meter bars, scales, clip/signal and dB labels.
for box in [(100,305,174,623),(1108,305,1182,623)]:
 x0,y0,x1,y1=box;metal_panel(box,19,33,5)
 for y in range(y0+18,y1-13,13):
  d.rounded_rectangle((x0+10,y,x1-11,y+6),radius=3,fill=(11,9,15),outline=(51,46,57),width=1)
  d.line((x0+15,y+1,x1-16,y+1),fill=(49,45,55))
# Blank only the baked preset title, keeping the frame and native SAVE/DELETE
# artwork. The actual name is painted by native control when changed.
d.rounded_rectangle((990,145,1159,175),radius=2,fill=(14,10,20))
out.parent.mkdir(parents=True,exist_ok=True);im.save(out,format='JPEG',quality=94,subsampling=0,optimize=True)
print('Static background:',out,im.size,out.stat().st_size)
