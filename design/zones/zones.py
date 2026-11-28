import random
from pal import P
from draw import *

W,H = 160,104

def heaven():
    rng=random.Random(11); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['hv_glow']),(34,P['hv_gold']),(64,P['hv_amber']),(88,P['hv_sky'])],seam=20)
    for sx in (14,40,70,100,128,150):
        shaft(d,W,H,sx,0,80,rng.choice((3,4,6)),0.04,P['hv_glow'],4)
    for cx,base,s in [(14,96,9),(46,99,12),(80,94,11),(116,98,13),(148,95,8)]:
        cloud(d,W,H,cx,base,s,P['hv_cloud'],P['hv_cloud2'],P['hv_sky'],rng)
    for _ in range(22):
        x,y=rng.randrange(W),rng.randrange(74)
        px(d,W,H,x,y,P['hv_glow'])
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)): px(d,W,H,x+dx,y+dy,P['hv_gold'])
    return im

def space():
    rng=random.Random(3); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['hv_sky']),(30,P['sp_hi']),(62,P['sp_mid']),(92,P['sp_deep'])],seam=24)
    for _ in range(110):
        x,y=rng.randrange(W),rng.randrange(H)
        px(d,W,H,x,y,rng.choice((P['sp_star'],P['sp_star2'],P['sp_star2'])))
    for _ in range(8):
        x,y=rng.randrange(W),rng.randrange(18,H-8)
        px(d,W,H,x,y,P['sp_star'])
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)): px(d,W,H,x+dx,y+dy,P['sp_star2'])
    for y in range(40,80):
        for x in range(92,152):
            if BAYER[y%4][x%4]<6 and ((x-122)**2)/760+((y-60)**2)/260<1:
                px(d,W,H,x,y,P['sp_neb'])
    cx,cy,r=36,60,13
    blob(d,W,H,cx,cy,r,P['sp_planet2']); blob(d,W,H,cx-2,cy-2,r-2,P['sp_planet'])
    for ox,oy,orr in ((-5,3,3),(4,-4,2),(2,6,2)): blob(d,W,H,cx+ox,cy+oy,orr,P['sp_planet2'])
    for x in range(cx-r-8,cx+r+9):
        y=cy+5+abs(x-cx)//10
        if abs(x-cx)>r-2 or (x+y)%2==0: px(d,W,H,x,y,P['sp_ring'])
    return im

def sky():
    rng=random.Random(5); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['sp_deep']),(16,P['sp_mid']),(56,P['sk_top']),(80,P['sk_mid']),(96,P['sk_low'])],seam=22)
    blob(d,W,H,126,62,10,P['sk_sun'])
    for cx,base,s in [(42,70,8),(100,64,10),(150,74,7)]:
        cloud(d,W,H,cx,base,s,P['sk_cloud'],P['sk_cloud2'],P['sk_cloudsh'],rng)
    for cx,base,s in [(20,78,13),(56,86,11),(92,76,15),(132,84,12),(156,80,9),(4,88,8)]:
        cloud(d,W,H,cx,base,s,P['sk_cloud'],P['sk_cloud2'],P['sk_cloudsh'],rng)
    return im

def land():
    rng=random.Random(9); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['sk_low']),(30,P['sk_cloud2']),(54,P['sk_low'])],seam=18)
    for cx,base,s in [(30,30,9),(112,24,11)]:
        cloud(d,W,H,cx,base,s,P['sk_cloud'],P['sk_cloud2'],P['sk_cloudsh'],rng)
    for x in range(W):
        h=63-int(7*(1-abs(((x+10)%80)-40)/40))
        for y in range(h,70): px(d,W,H,x,y,P['ld_hill2'])
    for x in range(W):
        h=67-int(5*(1-abs(((x+40)%56)-28)/28))
        for y in range(h,74): px(d,W,H,x,y,P['ld_hill'])
    bandfill(d,W,70,76,P['ld_grass'],H)
    for x in range(W):
        if x%3!=1: px(d,W,H,x,69,P['ld_grass'])
        if x%4==0: px(d,W,H,x,68,P['ld_grass'])
    bandfill(d,W,76,H,P['ld_grass2'],H)
    speckle(d,W,H,76,H,[(P['ld_grass'],0.18),(P['ld_hill2'],0.06)],rng)
    for tx in (16,142):
        for y in range(58,72): px(d,W,H,tx,y,P['ld_trunk']); px(d,W,H,tx+1,y,P['ld_trunk'])
        for cx,cy,r in ((tx,54,7),(tx-5,57,5),(tx+6,57,5),(tx,49,5)):
            blob(d,W,H,cx,cy,r,P['ld_tree'])
        blob(d,W,H,tx-2,51,3,P['ld_hill'])
    return im

def underground():
    rng=random.Random(13); im,d=mk(W,H)
    bandfill(d,W,0,5,P['ld_grass2'],H)
    for x in range(W):
        if x%3: px(d,W,H,x,4,P['ug_soil'])
        if x%5==0: px(d,W,H,x,5,P['ld_grass2'])
    vgrad(d,W,H,[(5,P['ug_soil']),(46,P['ug_soil2']),(78,P['ug_soil3']),(96,P['ug_dark'])],seam=18)
    speckle(d,W,H,6,96,[(P['ug_soil3'],0.08),(P['ug_soil2'],0.05),(P['ug_soil'],0.04)],rng)
    for _ in range(18):
        sx,sy,s=rng.randrange(W),rng.randrange(10,92),rng.choice((2,3,4))
        for y in range(sy,sy+s):
            for x in range(sx,sx+s+1):
                px(d,W,H,x,y,P['ug_stone'] if y==sy else P['ug_stone2'])
    for _ in range(6):
        sx,sy=rng.randrange(W),rng.randrange(36,92)
        for x,y in ((0,0),(1,0),(0,1),(2,1),(1,2)): px(d,W,H,sx+x,sy+y,P['ug_ore'])
    for rx in (28,72,120):
        x,y=rx,5
        while y<62:
            px(d,W,H,x,y,P['ug_root']); px(d,W,H,x+1,y,P['ug_root'])
            y+=1; x+=rng.choice((-1,0,0,1))
    for sy in (22,50,80):
        for x in range(W):
            if (x+sy)%5: px(d,W,H,x,sy,P['ug_soil3'])
    return im

def underwater():
    rng=random.Random(17); im,d=mk(W,H)
    bandfill(d,W,0,4,P['uw_shaft'],H)
    for x in range(W):
        px(d,W,H,x,3,P['uw_bub'] if x%6<3 else P['uw_top'])
        px(d,W,H,x,4,P['uw_top'] if x%4<2 else P['uw_shaft'])
    vgrad(d,W,H,[(5,P['uw_top']),(38,P['uw_mid']),(72,P['uw_deep']),(92,P['uw_dark'])],seam=20)
    for sx in (16,52,96,138):
        shaft(d,W,H,sx,5,74,3,0.12,P['uw_shaft'],3)
    for _ in range(44):
        x,y=rng.randrange(W),rng.randrange(6,90)
        px(d,W,H,x,y,P['uw_bub'])
        if rng.random()<0.35: px(d,W,H,x+1,y-2,P['uw_bub'])
    bandfill(d,W,93,H,P['uw_sand'],H)
    for x in range(W):
        if x%3: px(d,W,H,x,92,P['uw_sand'])
        if x%8==0: px(d,W,H,x,91,P['uw_sand'])
    for wx in (10,36,66,100,136):
        x,y=wx,93
        for _ in range(rng.randrange(9,22)):
            px(d,W,H,x,y,P['uw_weed']); px(d,W,H,x+1,y,P['uw_weed'])
            y-=1; x+=rng.choice((-1,0,0,1))
    for fx,fy,fl in ((120,46,False),(128,52,False),(30,68,True),(94,30,True)):
        fish(d,W,H,fx,fy,P['uw_fish'],fl)
    return im

ZONES=[('heaven',heaven),('space',space),('sky',sky),
       ('land',land),('underground',underground),('underwater',underwater)]

def heaven_columns():
    """Heaven, with a colonnade: two columns flanking the view and a step floor,
    after the reference John sent. The middle stays clear for the figure."""
    rng=random.Random(11); im=heaven(); d=im.load()
    def column(x0):
        w=11
        for y in range(10,92):                       # shaft, with flutes
            for i in range(w):
                c=P['st_col'] if i in (2,5,8) else (P['st_col2'] if i<w-2 else P['st_col3'])
                px(d,W,H,x0+i,y,c)
        for y in range(4,10):                        # capital
            s=(10-y)
            for i in range(-2-s//2, w+2+s//2):
                px(d,W,H,x0+i,y,P['st_col'] if y<7 else P['st_col2'])
        for i in range(-3,w+3): px(d,W,H,x0+i,3,P['st_gold'])
        for y in range(92,99):                       # base
            s=(y-91)
            for i in range(-s, w+s): px(d,W,H,x0+i,y,P['st_col2'] if y<95 else P['st_col3'])
    column(18); column(131)
    for x in range(W):                               # the arch, springing from the capitals
        import math
        y=int(2+10*(1-math.sin(math.pi*min(max((x-24)/112.0,0),1))))
        if 24<=x<=136: px(d,W,H,x,y,P['st_gold']); px(d,W,H,x,y+1,P['st_col2'])
    bandfill(d,W,99,H,P['st_col2'],H)                # floor
    for x in range(W):
        if x%6<3: px(d,W,H,x,99,P['st_col'])
        if x%12<6: px(d,W,H,x,101,P['st_col3'])
    return im

def land_island():
    """Land, for underwater mode: an island with a beach, sea to both sides."""
    rng=random.Random(21); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['sk_low']),(30,P['sk_cloud2']),(54,P['sk_low'])],seam=18)
    for cx,base,s in [(30,30,9),(112,24,11)]:
        cloud(d,W,H,cx,base,s,P['sk_cloud'],P['sk_cloud2'],P['sk_cloudsh'],rng)
    bandfill(d,W,70,H,P['is_sea'],H)                 # sea
    for y in range(74,H):
        for x in range(W):
            if BAYER[y%4][x%4]<6: px(d,W,H,x,y,P['is_sea2'])
    for x in range(W):                               # the horizon line is the ground line
        px(d,W,H,x,69,P['is_sea'])
        if x%5<2: px(d,W,H,x,70,P['is_foam'])
    for x in range(44,118):                          # the island, sitting on it
        t=abs(x-81)/37.0
        top=70-int(9*(1-t*t))
        for y in range(top,78): px(d,W,H,x,y,P['is_sand'])
        for y in range(78,84): px(d,W,H,x,y,P['is_sand2'])
    for x in range(44,118):
        if x%3: px(d,W,H,x,70-int(9*(1-(abs(x-81)/37.0)**2))-1,P['is_sand'])
    for x in range(40,48):  px(d,W,H,x,71,P['is_foam']); px(d,W,H,x+74,71,P['is_foam'])
    for tx in (62,100):                              # palms
        for y in range(52,64): px(d,W,H,tx,y,P['ld_trunk'])
        for dx in range(-8,9):
            dy=abs(dx)//3
            px(d,W,H,tx+dx,50+dy,P['is_palm']); px(d,W,H,tx+dx,51+dy,P['is_palm'])
    return im

ZONES_ALT=[('heaven_columns',heaven_columns),('land_island',land_island)]

def underground_deep():
    """Below the soil: rock, seams and the odd cavity. Folds up into underground."""
    rng=random.Random(31); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['ug_dark']),(30,P['ug_soil3']),(72,P['ug_dark'])],seam=22)
    speckle(d,W,H,0,H,[(P['ug_soil3'],0.06),(P['ug_stone2'],0.05),(P['ug_dark'],0.05)],rng)
    for _ in range(26):
        sx,sy,s=rng.randrange(W),rng.randrange(2,H-6),rng.choice((3,4,6))
        for y in range(sy,sy+s):
            for x in range(sx,sx+s+2):
                px(d,W,H,x,y,P['ug_stone'] if y==sy else P['ug_stone2'])
    for _ in range(9):
        sx,sy=rng.randrange(W),rng.randrange(6,H-6)
        for x,y in ((0,0),(1,0),(0,1),(2,1),(1,2),(2,0)): px(d,W,H,sx+x,sy+y,P['ug_ore'])
    for cy in (30,64,92):                      # cavities
        cx=rng.randrange(20,140); r=rng.randrange(6,12)
        blob(d,W,H,cx,cy,r,P['ug_dark'])
        for x in range(cx-r,cx+r+1): px(d,W,H,x,cy-r,P['ug_stone2'])
    for sy in (16,46,80):
        for x in range(W):
            if (x+sy)%6: px(d,W,H,x,sy,P['ug_dark'])
    return im

def underwater_deep():
    """Deep water: colder, darker, a trench floor. Folds up into underwater."""
    rng=random.Random(37); im,d=mk(W,H)
    vgrad(d,W,H,[(0,P['uw_deep']),(34,P['uw_dark']),(80,(8,20,48))],seam=22)
    for _ in range(26):
        x,y=rng.randrange(W),rng.randrange(H-14)
        px(d,W,H,x,y,P['uw_bub'] if rng.random()<0.4 else P['uw_shaft'])
    for sx in (34,110):
        shaft(d,W,H,sx,0,40,2,0.18,P['uw_mid'],4)
    bandfill(d,W,96,H,(26,36,60),H)
    for x in range(W):
        if x%4: px(d,W,H,x,95,(26,36,60))
        if x%9==0: px(d,W,H,x,94,(26,36,60))
    for wx in (24,78,126):
        x,y=wx,96
        for _ in range(rng.randrange(6,14)):
            px(d,W,H,x,y,P['uw_weed']); y-=1; x+=rng.choice((-1,0,1))
    for fx,fy in ((22,56),(140,38)):
        fish(d,W,H,fx,fy,P['npc_fish2'] if 'npc_fish2' in P else P['uw_fish'])
    return im

ZONES_DEEP=[('underground_deep',underground_deep),('underwater_deep',underwater_deep)]
