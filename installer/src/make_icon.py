from pathlib import Path
import math,struct,zlib
root=Path(__file__).resolve().parent
def rounded(x,y,cx,cy,w,h,r):
 dx=abs(x-cx)-(w/2-r);dy=abs(y-cy)-(h/2-r)
 return math.hypot(max(dx,0),max(dy,0))+min(max(dx,dy),0)<=r
def rgbmix(a,b,t):return tuple(int(max(0,min(255,x+(y-x)*t))) for x,y in zip(a,b))
def pixel(x,y):
 if not rounded(x,y,.5,.5,.92,.92,.19):return (0,0,0,0)
 bg=rgbmix((13,25,32),(30,55,61),max(0,min(1,(x+y)/2)))
 if not rounded(x,y,.5,.5,.89,.89,.18):return (75,142,146,255)
 color=bg;dx=x-.5;dy=y-.48;d=math.hypot(dx,dy)
 if d<.335:
  color=rgbmix((16,38,43),(30,65,68),max(0,min(1,(dx-dy+.5))))
  if .31<d<.335:color=(83,166,156)
  elif any(abs(d-r)<.007 for r in (.24,.275)):color=(52,103,103)
  if d<.16:color=(21,43,46)
  # Original rounded waveform bars, readable at 16 px.
  bars=[(-.128,.105),(-.064,.205),(0,.31),(.064,.22),(.128,.11)]
  for i,(bx,h) in enumerate(bars):
   if rounded(x,y,.5+bx,.48,.042,h,.021):color=(239,194,103) if i==2 else (105,218,191)
 if rounded(x,y,.5,.855,.26,.025,.0125):color=(68,131,129)
 return (*color,255)
def png(size,ss=4):
 raw=bytearray()
 for y in range(size):
  raw.append(0)
  for x in range(size):
   samples=[pixel((x+(i+.5)/ss)/size,(y+(j+.5)/ss)/size) for i in range(ss) for j in range(ss)]
   a=sum(q[3] for q in samples);alpha=round(a/len(samples))
   if a:raw.extend([round(sum(q[k]*q[3] for q in samples)/a) for k in range(3)]+[alpha])
   else:raw.extend([0,0,0,0])
 def chunk(t,x):return struct.pack(">I",len(x))+t+x+struct.pack(">I",zlib.crc32(t+x)&0xffffffff)
 return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",size,size,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(raw,9))+chunk(b"IEND",b"")
sizes=(16,24,32,48,64,128,256);entries=[png(n,4 if n<=128 else 3) for n in sizes]
offset=6+16*len(sizes);ico=bytearray(struct.pack("<HHH",0,1,len(sizes)))
for n,b in zip(sizes,entries):
 ico.extend(struct.pack("<BBBBHHII",n%256,n%256,0,0,1,32,len(b),offset));offset+=len(b)
for b in entries:ico.extend(b)
(root/"MusicOverlay.ico").write_bytes(ico)
(root/"MusicOverlay-icon.png").write_bytes(entries[-1])
print("Original MusicOverlay icon:",len(ico),"bytes, sizes",sizes)
