from pal import P
import random
BAYER=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]

def mk(W,H):
    from PIL import Image
    im=Image.new('RGB',(W,H),(0,0,0)); return im, im.load()

def px(d,W,H,x,y,c):
    if c and 0<=x<W and 0<=y<H: d[int(x),int(y)]=c

def bandfill(d,W,y0,y1,c,H):
    for y in range(max(0,y0),min(H,y1)):
        for x in range(W): d[x,y]=c

def vgrad(d,W,H,stops,seam=None):
    """stops = [(y, colour)]. Solid between stops, dithered across a seam.
    A long seam is what makes one zone fold into the next instead of butting
    against it, so the column reads as one world rather than six pictures."""
    for i in range(len(stops)-1):
        (y0,c0),(y1,c1)=stops[i],stops[i+1]
        s = seam if seam else min(14,max(6,(y1-y0)//3))
        bandfill(d,W,y0,y1-s,c0,H)
        for y in range(max(0,y1-s),min(H,y1)):
            t=(y-(y1-s))/s
            for x in range(W):
                d[x,y]=c1 if (BAYER[y%4][x%4]/16.0)<t else c0
    ylast,clast=stops[-1]
    bandfill(d,W,ylast,H,clast,H)

def blob(d,W,H,cx,cy,r,c):
    for y in range(int(cy-r),int(cy+r)+1):
        for x in range(int(cx-r),int(cx+r)+1):
            if (x-cx)**2+(y-cy)**2 <= r*r: px(d,W,H,x,y,c)

def cloud(d,W,H,cx,base,scale,top,body,shade,rng):
    """Overlapping lobes on a flat base - the 8-bit cumulus shape."""
    lobes=[]
    n=rng.randrange(4,7)
    span=scale*2
    for i in range(n):
        lx=cx-span//2+int(span*i/(n-1)) if n>1 else cx
        lr=rng.randrange(max(3,scale//3), max(5,scale))
        if i in (0,n-1): lr=max(3,lr*2//3)
        lobes.append((lx,base-lr+1,lr))
    for lx,ly,lr in lobes: blob(d,W,H,lx,ly,lr,body)
    for lx,ly,lr in lobes: blob(d,W,H,lx,ly-1,lr-1,top)      # lit top
    for lx,ly,lr in lobes:                                   # flat base + shadow
        for x in range(lx-lr,lx+lr+1):
            px(d,W,H,x,base,shade)
    for x in range(min(l[0]-l[2] for l in lobes), max(l[0]+l[2] for l in lobes)+1):
        px(d,W,H,x,base+1,shade)

def shaft(d,W,H,x0,y0,y1,w,lean,c,skip=3):
    for y in range(y0,y1):
        x=x0+int((y-y0)*lean)
        for i in range(w+(y-y0)//26):
            if (x+i+y)%skip: px(d,W,H,x+i,y,c)

def fish(d,W,H,x,y,c,flip=False):
    body=[(1,0),(2,0),(3,0),(0,1),(1,1),(2,1),(3,1),(4,1),(1,2),(2,2),(3,2)]
    tail=[(5,0),(5,2),(5,1)]
    for dx,dy in body: px(d,W,H,x+(-dx if flip else dx),y+dy,c)
    for dx,dy in tail: px(d,W,H,x+(-dx if flip else dx),y+dy,c)

def speckle(d,W,H,y0,y1,pairs,rng):
    for y in range(y0,y1):
        for x in range(W):
            r=rng.random(); acc=0
            for c,p in pairs:
                acc+=p
                if r<acc: px(d,W,H,x,y,c); break
