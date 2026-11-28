"""Parallux logo: 8-bit wordmark, drawn from the 5x7 pixel font.

Three pieces, each exported at 1x (true pixels) and scaled with
nearest-neighbour so the pixels stay hard:
  logo_full   - PARALLUX over AS ABOVE SO BELOW, with the axis rule
  logo_mark   - the stacked PX monogram, for a plugin corner or an icon
  logo_banner - wide version for the plugin header
"""
import sys, os
sys.path.insert (0, os.path.dirname (__file__))
from PIL import Image
from font5x7 import text_mask, H
import pal

def blank (w, h, c): return Image.new ('RGB', (w, h), c)

def stamp (img, cells, ox, oy, colour, scale=1):
    px = img.load()
    for (x, y) in cells:
        for sy in range (scale):
            for sx in range (scale):
                X, Y = ox + x * scale + sx, oy + y * scale + sy
                if 0 <= X < img.width and 0 <= Y < img.height: px[X, Y] = colour
    return img

def word (s, tracking=1, scale=1):
    w, h, c = text_mask (s, tracking)
    return w * scale, h * scale, c

def draw_word (img, s, ox, oy, colour, tracking=1, scale=1, shadow=None):
    _, _, cells = text_mask (s, tracking)
    if shadow: stamp (img, cells, ox + scale, oy + scale, shadow, scale)
    stamp (img, cells, ox, oy, colour, scale)


def bevel (img, s, ox, oy, tracking=1, scale=1,
           top=None, body=None, bottom=None, shadow=None):
    """Cut the word the way an 8-bit logo was cut: a lit row along the top of
    each column, the body below it, a darker row at the foot, and a hard
    one-pixel drop shadow."""
    top    = top    or pal.AMBER
    body   = body   or pal.ORANGE
    bottom = bottom or pal.EMBER
    _, _, cells = text_mask (s, tracking)
    if shadow: stamp (img, cells, ox + scale, oy + scale, shadow, scale)
    stamp (img, cells, ox, oy, body, scale)
    hi, lo = {}, {}
    for (x, y) in cells:
        hi[x] = min (hi.get (x, 99), y)
        lo[x] = max (lo.get (x, -1), y)
    stamp (img, {(x, y) for x, y in lo.items()}, ox, oy, bottom, scale)
    stamp (img, {(x, y) for x, y in hi.items()}, ox, oy, top,    scale)
    return img

def full (scale=6):
    title_s, sub_s = 2, 1
    tw, _, _ = word ('PARALLUX', 2, title_s)
    sw, _, _ = word ('AS ABOVE SO BELOW', 1, sub_s)
    pad = 6
    w = max (tw, sw) + pad * 2
    h = pad + H * title_s + 5 + 1 + 5 + H * sub_s + pad
    img = blank (w, h, pal.VOID)

    bevel (img, 'PARALLUX', (w - tw) // 2, pad, 2, title_s, shadow=(12, 8, 6))

    # the axis rule: dark and dotted at the subterranean end, solid and bright
    # at the heaven end - the same ramp the Axis knob travels
    ry = pad + H * title_s + 4
    px = img.load()
    for x in range (pad, w - pad):
        t = (x - pad) / max (1, w - pad * 2 - 1)
        c = pal.AMBER if t > 0.72 else pal.ORANGE if t > 0.3 else pal.RUST
        if t > 0.5 or x % 2 == 0: px[x, ry] = c

    draw_word (img, 'AS ABOVE SO BELOW', (w - sw) // 2, ry + 6, pal.CREAM, 1, sub_s)
    return img.resize ((w * scale, h * scale), Image.NEAREST), img

def mark (scale=10):
    """The axis in a 16x16 tile: solid bands, not dither - at icon size a
    checkerboard reads as noise. Bright above the horizon, dark below, and a
    figure standing on the line, cut as a silhouette."""
    size = 16
    img = blank (size, size, pal.VOID)
    px = img.load()
    bands = [(0, 2, pal.AMBER), (2, 4, pal.ORANGE), (4, 6, pal.EMBER),
             (6, 8, pal.RUST),  (9, 11, pal.UMBER), (11, 13, pal.DEEP)]
    for y0, y1, c in bands:
        for y in range (y0, y1):
            for x in range (size): px[x, y] = c
    for x in range (size): px[x, 8] = pal.CREAM          # the horizon
    for y in range (13, size):                            # the deep, fading out
        for x in range (size):
            if (x + y) % 2 == 0: px[x, y] = pal.DEEP

    # No figure. A person needs a readable head, and at 16 px there is no room
    # for one: arms out reads as a crucifix, arms up reads as a star, and both
    # are saying something the plugin is not. The axis alone is unambiguous -
    # light above, earth below, the horizon between - and it survives 16 px.
    px[7, 2] = px[8, 2] = pal.CREAM          # a point of light at the top
    px[7, 3] = px[8, 3] = pal.AMBER
    return img.resize ((size * scale, size * scale), Image.NEAREST), img

def mark_px (scale=10):
    """The letter alternative: P over X, both full size, on a ramped ground."""
    size = 16
    img = blank (size, size, pal.VOID)
    px = img.load()
    for y in range (size):
        for x in range (size):
            if y < 8: px[x, y] = pal.DEEP
    for i in range (size):
        px[i, 0] = px[i, size-1] = pal.RUST
        px[0, i] = px[size-1, i] = pal.RUST
    bevel (img, 'P', 2, 1, 1, 1, shadow=(12, 8, 6))
    bevel (img, 'X', 9, 8, 1, 1, top=pal.AMBER, body=pal.ORANGE,
           bottom=pal.EMBER, shadow=(12, 8, 6))
    return img.resize ((size * scale, size * scale), Image.NEAREST), img

def banner (scale=4):
    """Wide header for the plugin: the mark at the left, the wordmark set
    against it, the axis ramp running the full width underneath."""
    w, h = 320, 56
    img = blank (w, h, pal.VOID)
    px = img.load()
    for y in range (h):                       # warm falloff, dithered so the
        t = 1.0 - y / (h - 1)                 # band has no hard edge
        for x in range (w):
            if t > 0.62: px[x, y] = pal.DEEP
            elif t > 0.34 and (x + y) % 2 == 0: px[x, y] = pal.DEEP
            elif t > 0.2 and (x + y) % 4 == 0: px[x, y] = pal.DEEP

    _, m1 = mark (1)
    img.paste (m1, (12, (h - 16) // 2))
    for y in range ((h - 16) // 2 - 1, (h + 16) // 2 + 1):   # frame it
        px[11, y] = px[28, y] = pal.UMBER

    tw, _, _ = word ('PARALLUX', 2, 2)
    tx = 40
    bevel (img, 'PARALLUX', tx, 10, 2, 2, shadow=(12, 8, 6))
    draw_word (img, 'AS ABOVE SO BELOW', tx + 2, 30, pal.CREAM, 1, 1)

    for x in range (12, w - 12):              # the ramp, subterranean to heaven
        t = (x - 12) / (w - 25)
        if t > 0.5 or x % 2 == 0:
            px[x, h - 6] = pal.AMBER if t > 0.75 else pal.ORANGE if t > 0.35 else pal.RUST
    return img.resize ((w * scale, h * scale), Image.NEAREST), img

if __name__ == '__main__':
    out = os.path.dirname (__file__)
    for name, fn in (('logo_full', full), ('logo_mark', mark), ('logo_mark_px', mark_px),
                      ('logo_banner', banner)):
        big, one = fn()
        big.save (os.path.join (out, name + '.png'))
        one.save (os.path.join (out, name + '_1x.png'))
        print (name, one.size, '->', big.size)
