# Makes deskbot/gallery.h: one picture sheet with every animation, then every face, in the order /api/shows lists them.
# Usage: python3 make_gallery.py PREVIEW_PROGRAM ../deskbot/gallery.h [SHEET.png]     (needs numpy and Pillow)
# Also writes thumbs.h beside it: the same pictures, smaller and zlib-packed one by one, for the menu on the robot's own screen.
import sys,os,zlib,subprocess,io,hashlib,numpy as np
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
prog,out=sys.argv[1:3]; COLS,W,H,PARTS=10,160,120,4; SZ=600*450*2
names=subprocess.run([prog,'names'],capture_output=True,text=True,check=True).stdout.split()
DETAIL={'Say','Pong','Burst','Search','Rocket','Butterfly','Fly','Ball','Hula','Snore'}   # best shown at their busiest moment
MOMENT={'Pacman':8}                                                               # or at this one (thirds of a second)
def best(raw,name):
    pick=None; ref=None; F=SZ+1; act=any(raw[i*F] for i in range(21))
    for i in ([MOMENT[name]] if name in MOMENT else range(21)):
        if act and not raw[i*F] or not act and not 5<=i<=17: continue
        a=np.frombuffer(raw,'<u2',600*450,i*F+1).reshape(450,600).astype(np.uint32)
        rgb=np.dstack([(a>>11&31)*255//31,(a>>5&63)*255//63,(a&31)*255//31]).astype('uint8'); lit=(rgb.max(2)>40).mean()
        im=Image.fromarray(rgb).resize((W,H),Image.LANCZOS); b=io.BytesIO(); im.save(b,'PNG'); x=np.asarray(im).astype(int)
        if ref is None: ref=x
        score=len(b.getvalue())/3000+(np.abs(x-ref).mean()/12 if act and name not in DETAIL else 0)     # detail, and for an animation how far it is from its first moment
        if lit>.75: score*=.1                                                     # not a white flash
        if pick is None or score>pick[0]: pick=(score,im)
    return pick[1]
def part(p):
    r=subprocess.Popen([prog,'stream',str(p),str(PARTS)],stdout=subprocess.PIPE); res={}
    for k in range(p,len(names),PARTS):
        raw=r.stdout.read((SZ+1)*21); assert len(raw)==(SZ+1)*21; res[k]=best(raw,names[k])
    assert r.wait()==0; return res
ims={}
with ThreadPoolExecutor(PARTS) as ex:
    for r in ex.map(part,range(PARTS)): ims.update(r)
rows=-(-len(names)//COLS); s=Image.new('RGB',(COLS*W,rows*H))
for k,im in ims.items(): s.paste(im,(k%COLS*W,k//COLS*H))
if len(sys.argv)>3: s.save(sys.argv[3])
b=io.BytesIO(); s.save(b,'WEBP',quality=72,method=6); d=b.getvalue()
with open(out,'w') as f:
    f.write(f'// Made by tests/make_gallery.py: {len(names)} pictures of {W} x {H}, {COLS} in a row.\n#pragma once\n#define GALLERY_COLS {COLS}\n#define GALLERY_COUNT {len(names)}\n#define GALLERY_TAG "{hashlib.sha256(d).hexdigest()[:8]}"\nstatic const uint8_t GALLERY_WEBP[] PROGMEM = {{\n')
    for i in range(0,len(d),32): f.write(','.join(map(str,d[i:i+32]))+',\n')
    f.write('};\n')
TW,TH=128,96; packed=[]
for k in range(len(names)):
    a=np.asarray(ims[k].resize((TW,TH),Image.LANCZOS)).astype(np.uint16)
    packed.append(zlib.compress(((a[...,0]>>3)<<11|(a[...,1]>>2)<<5|a[...,2]>>3).astype('<u2').tobytes(),9))
t=b''.join(packed); off=[0]
for x in packed: off.append(off[-1]+len(x))
with open(os.path.join(os.path.dirname(out),'thumbs.h'),'w') as f:
    f.write(f'// Made by tests/make_gallery.py: {len(names)} pictures of {TW} x {TH}, 16-bit colour, each packed with zlib.\n#pragma once\n#define THUMB_W {TW}\n#define THUMB_H {TH}\nstatic const uint32_t THUMB_AT[{len(off)}] = {{{",".join(map(str,off))}}};\nstatic const uint8_t THUMB_DATA[] PROGMEM = {{\n')
    for i in range(0,len(t),32): f.write(','.join(map(str,t[i:i+32]))+',\n')
    f.write('};\n')
print(len(names),'pictures,',len(d),'bytes for the page,',len(t),'bytes for the screen')
