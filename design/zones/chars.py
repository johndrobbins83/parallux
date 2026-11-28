from PIL import Image
from pal import P

# . transparent  K outline  S skin  s skin shadow  H hair  E eye
# T shirt  t shirt dark  P pants  B boot
# R robe  r robe dark  W robe light  A hat  a hat dark
# F beard  D staff  G gem/gold
CMAP = {
 'K':P['c_line'],'S':P['c_skin'],'s':P['c_skin2'],'H':P['c_hair'],'E':P['c_line'],
 'T':P['c_shirt'],'t':P['c_shirt2'],'P':P['c_pants'],'B':P['c_boot'],
 'R':P['w_robe'],'r':P['w_robe2'],'W':P['w_robe3'],'A':P['w_hat'],'a':P['w_robe2'],
 'F':P['w_beard'],'D':P['w_staff'],'G':P['w_gem'],'g':P['w_gold'],
 'O':P['bone'],'o':P['bone2'],'q':P['bone3'],
 'f':P['f_scale'],'x':P['f_scale2'],'N':P['f_fin'],'n':P['f_fin2'],
 'J':P['j_skin'],'j':P['j_skin2'],'V':P['cape'],'v':P['cape2'],'u':P['cape3'],
 'L':P['g_white'],'l':P['g_white2'],'m':P['g_white3'],'Y':P['g_halo'],'y':P['g_trim'],
 '.':None,
}

KID = [
"......KKKKKKKK......",
".....KHHHHHHHHK.....",
"....KHHHHHHHHHHK....",
"....KHHHHHHHHHHK....",
"....KHSSSSSSSSHK....",
"....KHSSSSSSSSHK....",
"....KSSEKSSKESSK....",
"....KSSSSSSSSSSK....",
"....KSsSSSSSSsSK....",
".....KSSSKKSSSK.....",
"......KSSSSSSK......",
".......KKKKKK.......",
"....KKKTTTTKKK......",
"...KTTTTTTTTTTK.....",
"..KSTTTTTTTTTTSK....",
"..KSTTTTTTTTTTSK....",
"..KSTtTTTTTTtTSK....",
"..KKTTTTTTTTTTKK....",
"...KTTTTTTTTTTK.....",
"....KTTTTTTTTK......",
"....KPPPPPPPPK......",
"....KPPPPPPPPK......",
"....KPPPKKPPPK......",
"....KPPK..KPPK......",
"....KPPK..KPPK......",
"....KPPK..KPPK......",
"...KBBBK..KBBBK.....",
"...KBBBK..KBBBK.....",
"...KKKKK..KKKKK.....",
]

APPRENTICE_BASE = [   # sky: hat, beard, cloak. 26 wide, so the cape has room.
"...........KKKK...........",
"..........KAAAAK..........",
".........KAAAAAAK.........",
"........KAAAAAAAAK........",
".......KAAAAAAAAAAK.......",
"......KaaaaaaaaaaaaK......",
".......KHSSSSSSSSHK.......",
".......KSSEKSSKESSK.......",
".......KSSSSSSSSSSK.......",
"........KSHHHHHHSK........",
".........KHHHHHHK.........",
"..........KKHHKK..........",
"......KKRRRTTTTRRRKK......",
".....KRRRRTTTTTTRRRRK.....",
".....KSRRRTTTTTTRRRSK.....",
".....KSRRRTTTTTTRRRSK.....",
".....KSRRRTtTTtTRRRSK.....",
".....KKRRRTTTTTTRRRKK.....",
"......KRRRRTTTTRRRRK......",
"......KRRRRRRRRRRRRK......",
".......KRRPPPPPPRRK.......",
".......KRRPPPPPPRRK.......",
".......KrRPPPPPPRrK.......",
".......KrrPPPKKPPrrK......",
"........KKPPK..KPPK.......",
".........KPPK..KPPK.......",
"........KBBBK..KBBBK......",
"........KBBBK..KBBBK......",
"........KKKKK..KKKKK......",
]

# Two cape frames. The cloak catches the air on one side, then the other, which
# at this size is all a flap needs to be: two frames, about six per second.
def _cape(spans):
    """spans = {row: [(col_from, col_to, char), ...]}"""
    out = {}
    for y, items in spans.items():
        cells = []
        for a, b, ch in items:
            for x in range(a, b + 1): cells.append((x, ch))
        out[y] = cells
    return out

CAPE_A = _cape({
 12:[(3,5,'V'),(20,21,'v')],
 13:[(2,4,'V'),(20,22,'v')],
 14:[(1,4,'V'),(20,22,'v')],
 15:[(1,3,'V'),(20,23,'v')],
 16:[(0,3,'V'),(20,23,'v')],
 17:[(0,3,'V'),(20,22,'v')],
 18:[(1,4,'V'),(20,22,'v')],
 19:[(1,4,'u'),(20,21,'v')],
 20:[(2,5,'V'),(19,21,'v')],
 21:[(3,6,'V'),(19,20,'v')],
 22:[(4,6,'v'),(19,20,'v')],
 23:[(5,6,'v')],
})
CAPE_B = _cape({
 12:[(4,5,'v'),(20,22,'V')],
 13:[(3,5,'v'),(21,23,'V')],
 14:[(3,4,'v'),(21,24,'V')],
 15:[(2,4,'v'),(22,25,'V')],
 16:[(2,4,'v'),(22,25,'V')],
 17:[(2,4,'v'),(22,25,'V')],
 18:[(3,4,'v'),(21,24,'V')],
 19:[(3,4,'v'),(21,24,'u')],
 20:[(4,5,'v'),(20,23,'V')],
 21:[(4,6,'v'),(19,22,'V')],
 22:[(5,6,'v'),(19,21,'v')],
 23:[(19,20,'v')],
})

def with_cape(base, cape):
    out = []
    for y, row in enumerate(base):
        r = list(row)
        for x, ch in cape.get(y, []):
            if 0 <= x < len(r) and r[x] == '.': r[x] = ch
        out.append(''.join(r))
    return out

APPRENTICE   = with_cape(APPRENTICE_BASE, CAPE_A)
APPRENTICE_2 = with_cape(APPRENTICE_BASE, CAPE_B)

WIZARD = [       # space: green skin, a star-strewn robe, hat and staff
"..........KKKK......",
".........KAAAAK.....",
"........KAAAAAK.....",
".......KAAAAAAK.....",
"......KAAAAAAAK.....",
".....KAAAAAAAAK..D..",
"....KAAAAAAAAAAK.D..",
"...KaaaaaaaaaaaaKD..",
"....KJJEKJJKEJJKGD..",
"....KJJJJJJJJJJK.D..",
".....KJFFFFFFJK..D..",
"....KKFFFFFFFFKK.D..",
"...KgRRFFFFFFRRRKD..",
"..KRRRRRFFFFRRRRRD..",
"..KJRRRRRFFRRRgRJJD.",
"..KJRRRRRRRRgRRRJJD.",
"..KJRRRWRRRgWgRRJKD.",
"..KKRRgRRRRRgRRRKKD.",
"...KRRRRRRRRRgRRK.D.",
"...KRRRRWWWWRRRRK.D.",
"...KRgRgRRRRRRRRK.D.",
"...KrRgLgRRRRRRrK.D.",
"...KrrRgRRRRgRrrK.D.",
"...KrrrRRRRRRrrrK.D.",
"..KrrrrgrRRrrrrrrKD.",
"..KrrrrrrrrrrrrrrKD.",
"..KKKKKKKKKKKKKKKKD.",
"....KBBBK..KBBBK.D..",
"....KKKKK..KKKKK....",
]

ARCHWIZARD = [   # heaven: no hat, a halo, white from head to hem
"....YYYYYYYY........",
"...Y........Y.......",
"...KKKKKKKKKK....Y..",
"..KLLLLLLLLLLK..YYY.",
"..KLLLLLLLLLLK...Y..",
"..KLLSSSSSSLLK...y..",
"..KLSSSSSSSSLK...y..",
"..KSSEKSSKESSK...y..",
"..KSSSSSSSSSSKL..y..",
"..KLSFFFFFFSLK...y..",
".KKLFFFFFFFFLKK..y..",
".KLLLFFFFFFLLLK..y..",
".KLLLLFFFFLLLLK..y..",
".KSLLLLFFLLLLSK..y..",
".KSLLLLLLLLLLSK..y..",
".KSLLLyLLLLyLLSK.y..",
".KKLLLLLLLLLLLKK.y..",
"..KLLLLLLLLLLLK..y..",
"..KLLyyyyyyyLLK..y..",
"..KLLLLLLLLLLLK..y..",
"..KlLLLLLLLLLlK..y..",
"..KllLLLLLLLllK..y..",
"..KlllLLLLLlllK..y..",
".KlllllLLLlllllK.y..",
".KmllllllllllllK.y..",
".KmmmmmmmmmmmmmK.y..",
".KKKKKKKKKKKKKKK.y..",
"...KLLLK..KLLLK.....",
"...KKKKK..KKKKK.....",
]

def render(grid, dim=0.0, scale=1):
    w = max(len(r) for r in grid); h = len(grid)
    im = Image.new('RGBA', (w, h), (0,0,0,0)); d = im.load()
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            c = CMAP.get(ch)
            if c:
                if dim: c = tuple(int(v*(1-dim)) for v in c)
                d[x, y] = c + (255,)
    if scale > 1: im = im.resize((w*scale, h*scale), Image.NEAREST)
    return im

SKELETON = [     # below: what is down there is not the kid any more
"......KKKKKK........",
".....KOOOOOOK.......",
"....KOOOOOOOOK......",
"....KOOOOOOOOK......",
"....KOKKOOKKOK......",
"....KOKKOOKKOK......",
"....KOOOOOOOOK......",
"....KOOKooKOOK......",
"....KOKOKOKOKOK.....",
".....KKOOOOKK.......",
"......KoOOoK........",
".....KKOOOOKK.......",
"...KKOOOOOOOOKK.....",
"..KOOKKOOOOKKOOK....",
"..KOK.KOOOOK.KOK....",
"..KOK.KKooKK.KOK....",
"..KoK.KOOOOK.KoK....",
"..KOK.KKooKK.KOK....",
"..KOK.KOOOOK.KOK....",
"..KoK..KooK..KoK....",
"..KOK.KOOOOK.KOK....",
"..KOOKKOOOOKKOOK....",
"...KKOOKKKKOOKK.....",
".....KOK..KOK.......",
".....KoK..KoK.......",
".....KOK..KOK.......",
"....KOOOK.KOOOK.....",
"....KoooK.KoooK.....",
"....KKKKK.KKKKK.....",
]

MERMAN = [       # underwater: the same man from the waist up, fish from there down
"......KKKKKKKK......",
".....KHHHHHHHHK.....",
"....KHHHHHHHHHHK....",
"....KHHHHHHHHHHK....",
"....KHSSSSSSSSHK....",
"....KHSSSSSSSSHK....",
"....KSSEKSSKESSK....",
"....KSSSSSSSSSSK....",
"....KSsSSSSSSsSK....",
".....KSSSKKSSSK.....",
"......KSSSSSSK......",
".......KKSSKK.......",
"....KKKSSSSSSKKK....",
"...KSSSSSSSSSSSSK...",
"..KSSSSSsSSsSSSSSK..",
"..KSSKSSSSSSSSKSSK..",
"..KSK.KSSSSSSK.KSK..",
"..KSK..KSSSSK..KSK..",
"....K..KffffK..K....",
"......KxffffxK......",
"......KffffffK......",
"......KfxxxxfK......",
".......KffffK.......",
".......KxffxK.......",
"........KffK........",
"....KNNNKffKNNNK....",
"..KNnNNNNffNNNNnK...",
"..KNNNNNNffNNNNNNK..",
"...KKNNNNNNNNNNKK...",
]

STAGES = [
  ('underground', SKELETON, 0.12),  # under the soil he is not the kid any more
  ('underwater',  MERMAN,   0.10),  # under the water he is the same man, waist up
  ('land',    KID,        0.0),
  ('sky',     APPRENTICE,   0.0),
  ('sky2',    APPRENTICE_2, 0.0),
  ('space',   WIZARD,     0.0),
  ('heaven',  ARCHWIZARD, 0.0),
]

# ---- flight poses -----------------------------------------------------------
# Once he leaves the ground the arms go wide. Rather than re-author three
# sprites, the arms are stamped on: pad the grid out, then draw a limb from the
# body edge with a hand on the end.
def pad(grid, width=26):
    out=[]
    for r in grid:
        extra=width-len(r)
        l=extra//2; out.append('.'*l + r + '.'*(extra-l))
    return out

def with_arms(grid, row, skin='S', sleeve=None, reach=5, width=34, line='K'):
    """A limb three rows deep: outline, sleeve or skin, outline, with a hand on
    the end. Thinner than that and it reads as a dash rather than an arm."""
    g=[list(r) for r in pad(grid,width)]
    h=len(g); w=width
    left=next((x for x in range(w) if g[row][x]!='.'), 0)
    right=next((x for x in range(w-1,-1,-1) if g[row][x]!='.'), w-1)
    def put(y,x,ch,force=False):
        if 0<=y<h and 0<=x<w and (g[y][x]=='.' or force): g[y][x]=ch
    for i in range(1,reach+1):
        fill = sleeve if (sleeve and i <= reach-2) else skin
        for yy in (row, row+1):                      # two rows of colour, so it
            put(yy, left-i,  fill, True)             # reads as a limb not a line
            put(yy, right+i, fill, True)
        for yy in (row-1, row+2):
            put(yy, left-i,  line); put(yy, right+i, line)
    for yy in (row, row+1):                          # hand
        put(yy, left-reach-1, skin, True); put(yy, right+reach+1, skin, True)
    for yy in (row-1, row+2):
        put(yy, left-reach-1, line); put(yy, right+reach+1, line)
    for yy in (row, row+1):
        put(yy, left-reach-2, line); put(yy, right+reach+2, line)
    return [''.join(r) for r in g]

APPRENTICE_FLY   = with_arms(APPRENTICE,   14, 'S', 'R', 5)
APPRENTICE_FLY_2 = with_arms(APPRENTICE_2, 14, 'S', 'R', 5)
WIZARD_FLY       = with_arms(WIZARD,       15, 'J', 'R', 6)
ARCHWIZARD_FLY   = with_arms(ARCHWIZARD,   15, 'S', 'L', 6)

STAGES = [
  ('underground', SKELETON,       0.12),
  ('underwater',  MERMAN,         0.10),
  ('land',        KID,            0.0),
  ('sky',         APPRENTICE_FLY,   0.0),
  ('sky2',        APPRENTICE_FLY_2, 0.0),
  ('space',       WIZARD_FLY,     0.0),
  ('heaven',      ARCHWIZARD_FLY, 0.0),
]
