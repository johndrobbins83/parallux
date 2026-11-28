from PIL import Image
from pal import P

M = {
 '.':None,'K':P['c_line'],
 'f':P['npc_fish'],'F':P['npc_fish2'],
 's':P['npc_shark'],'S':P['npc_shark2'],'w':(248,248,252),
 'b':P['npc_bird'],
 'u':P['npc_ufo'],'U':P['npc_ufo2'],'g':(200,244,255),
 't':P['npc_sat'],'T':P['npc_sat3'],'y':P['g_halo'],
 'a':P['npc_ang'],'A':P['npc_ang2'],'k':P['c_skin'],
 'o':P['is_foam'],'O':(255,255,255),
}

FISH = [["..fff.","Ffffff","F.ffff","..fff."],
        [".fff..","ffffff","ffff.F","..fff."]]

SHARK = [["....ssssss....","..sssssssss...","sssssssssssss.","Sssssssswwwss.",".SSSSSSSS.....","....S...S....."],
         ["....ssssss....","..sssssssss..s","sssssssssssss.","Sssssssswwwss.",".SSSSSSSS.....","...S.....S...."]]

BIRD = [["b.....b",".b...b.","..bbb..",".......","......."],
        ["..bbb..",".b...b.","b.....b",".......","......."]]

UFO = [["...UUUUU...",".UUuuuuuUU.","UUuuuuuuuUU",".UUUUUUUUU.","..g.....g..","...........",],
       ["...UUUUU...",".UUuuuuuUU.","UUuuuuuuuUU",".UUUUUUUUU.","......g....","....g......"]]

SAT = [["T.......T..","T.ttttt.T..","Tttttttt T.","T.ttttt.T..","T...t...T..","....t......","....y......"],
       ["T.......T..","T.ttttt.T..","Tttttttt T.","T.ttttt.T..","T...t...T..","....t......","..........."]]

ANGEL = [["...yyy.....","..y...y....","...kkk.....","..kkkkk....","a.kkkkk..a.","aa.aaa..aa.","aaaaaaaaaa.",".aaaaaaaa..","..AaaaaA...","...aaaa....","...aaaa....","....aa....."],
         ["...yyy.....","..y...y....","...kkk.....","..kkkkk....",".akkkkka...","aaa.a.aaa..",".aaaaaaaa..","..aaaaaa...","...AaaA....","...aaaa....","....aa.....","....aa....."]]

SPLASH = [
 ["....oo....","...o..o...","..........","..........",".........."],
 ["..o.oo.o..",".o.o..o.o.","o........o","..........",".........."],
 ["o..o..o..o","....oo....","..o....o..","o........o",".........."],
]

def grid(g, scale=1):
    w = max(len(r) for r in g); h = len(g)
    im = Image.new('RGBA',(w,h),(0,0,0,0)); d = im.load()
    for y,row in enumerate(g):
        for x,ch in enumerate(row):
            c = M.get(ch)
            if c: d[x,y] = c+(255,)
    return im.resize((w*scale,h*scale), Image.NEAREST) if scale>1 else im

SETS = {'fish':FISH,'shark':SHARK,'bird':BIRD,'ufo':UFO,'sat':SAT,
        'angel':ANGEL,'splash':SPLASH}
