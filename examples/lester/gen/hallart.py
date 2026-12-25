# The hall's own pictures: gen/textures/Rug, Tile, Glass and Banner.png, and
# the toy box's Toy, Night and Domino.png:   python3 gen/hallart.py
# Before light.py, which throws the window's colours on the floor.
import math, os
from PIL import Image, ImageDraw, ImageFilter
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'textures')
RAINBOW = [(236, 70, 66), (250, 146, 50), (252, 220, 84), (84, 196, 104), (66, 142, 236), (164, 96, 220)]
B = 1024                                    # drawn big, then shrunk smooth
def star(d, x, y, r0, r1, n, fill, turn=0, line=None, width=0):
    p = [(x + (r1 if i % 2 else r0) * math.sin(turn + math.pi * i / n), y - (r1 if i % 2 else r0) * math.cos(turn + math.pi * i / n)) for i in range(2 * n)]
    d.polygon(p, fill=fill)
    if line: d.line(p + p[:2], fill=line, width=width, joint='curve')
def save(im, name, size): im.resize(size, Image.LANCZOS).save(os.path.join(OUT, name + '.png'))

# One panel of the rug, a sun in the middle
CREAM, GOLD, RED, DEEP, TEAL = (255, 236, 196), (244, 184, 74), (196, 48, 58), (128, 26, 48), (38, 128, 140)
im = Image.new('RGB', (B, B), GOLD); d = ImageDraw.Draw(im)
for inset, c in ((22, TEAL), (96, CREAM), (112, DEEP), (128, RED)): d.rectangle((inset, inset, B - inset, B - inset), fill=c)
for i in range(12):                         # beads along the border
    at = 59 + i * (B - 118) / 11
    for x, y in ((at, 59), (at, B - 59), (59, at), (B - 59, at)): star(d, x, y, 28, 12, 4, CREAM)
for x in (128, B - 128):
    for y in (128, B - 128):
        for r, c in ((210, GOLD), (190, TEAL), (110, CREAM), (92, DEEP)):
            box = (x - r, y - r, x + r, y + r); a = {(128, 128): 0, (B - 128, 128): 90, (B - 128, B - 128): 180, (128, B - 128): 270}[x, y]
            d.pieslice(box, a, a + 90, fill=c)
M = B // 2
star(d, M, M, 350, 236, 16, GOLD); star(d, M, M, 318, 220, 16, DEEP)
for i in range(12):
    a = 2 * math.pi * i / 12
    x, y = M + 205 * math.sin(a), M - 205 * math.cos(a)
    d.ellipse((x - 46, y - 46, x + 46, y + 46), fill=CREAM); d.ellipse((x - 36, y - 36, x + 36, y + 36), fill=RAINBOW[i % 6])
star(d, M, M, 178, 104, 12, CREAM); d.ellipse((M - 96, M - 96, M + 96, M + 96), fill=GOLD); star(d, M, M, 84, 34, 6, RED)
save(im, 'Rug', (256, 256))

# Two tones of stone and a little diamond where four meet
im = Image.new('RGB', (B, B)); d = ImageDraw.Draw(im); H = B // 2
for i in range(2):
    for j in range(2):
        c = ((150, 156, 186), (92, 100, 140))[(i + j) % 2]
        d.rectangle((i * H, j * H, i * H + H, j * H + H), fill=tuple(k * 7 // 10 for k in c))
        d.rectangle((i * H + 8, j * H + 8, i * H + H - 8, j * H + H - 8), fill=c)
for i in range(3):
    for j in range(3): d.polygon([(i * H + a * 84, j * H + b * 84) for a, b in ((0, -1), (1, 0), (0, 1), (-1, 0))], fill=(214, 176, 96))
grain = Image.effect_noise((128, 128), 22).filter(ImageFilter.GaussianBlur(1)).convert('RGB')
small = im.resize((128, 128), Image.LANCZOS)
small.putdata([tuple(min(255, max(0, a + (g[0] - 128))) for a in p) for p, g in zip(small.getdata(), grain.getdata())])
small.save(os.path.join(OUT, 'Tile.png'))

# The window: a sun coming up over hills and water. Across is z, 11.2 m of it; 10.4 up
im = Image.new('RGB', (B, B), (40, 96, 200)); d = ImageDraw.Draw(im); X, Y = B // 2, 560
for i in range(18):                         # its rays, every colour in turn
    a0, a1 = math.pi * i / 18, math.pi * (i + 1) / 18
    p = [(X, Y), (X - 1200 * math.cos(a0), Y - 1200 * math.sin(a0)), (X - 1200 * math.cos(a1), Y - 1200 * math.sin(a1))]
    d.polygon(p, fill=RAINBOW[i % 6]); d.line((p[0], p[1]), fill=(16, 14, 26), width=13)
for r in (400,): d.arc((X - r, Y - r, X + r, Y + r), 180, 360, fill=(16, 14, 26), width=13)
d.ellipse((X - 216, Y - 216, X + 216, Y + 216), fill=(16, 14, 26)); d.ellipse((X - 202, Y - 202, X + 202, Y + 202), fill=(255, 214, 80))
star(d, X, Y - 40, 130, 70, 8, (255, 250, 200), line=(230, 130, 40), width=9)
def hill(x, y, r, fill): d.ellipse((x - r - 13, y - 13, x + r + 13, y + 2 * r), fill=(16, 14, 26)); d.ellipse((x - r, y, x + r, y + 2 * r), fill=fill)
hill(150, 560, 330, (70, 190, 96)); hill(880, 540, 340, (40, 160, 110)); hill(520, 680, 300, (150, 214, 80))
for i, c in enumerate(((60, 190, 226), (40, 134, 220), (44, 88, 196))):
    y = 800 + i * 80
    d.polygon([(0, B), (0, y)] + [(x, y + 22 * math.sin(x / 70 + i * 2)) for x in range(0, B + 1, 8)] + [(B, B)], fill=c)
    d.line([(x, y + 22 * math.sin(x / 70 + i * 2)) for x in range(0, B + 1, 8)], fill=(16, 14, 26), width=13)
save(im.point([int(i * .55) for i in range(256)] * 3), 'Glass', (256, 256))         # dark: the bake lights it like the sun

# A banner: pale, for each to be its own colour
im = Image.new('RGB', (B, 2 * B), (176,) * 3); d = ImageDraw.Draw(im)
for x in range(B):
    k = int(166 + 26 * math.sin(x / B * math.pi * 5)); d.line((x, 0, x, 2 * B), fill=(k,) * 3)
for x in (70, B - 110): d.rectangle((x, 0, x + 40, 2 * B), fill=(255,) * 3)
for y in (60, 130): d.rectangle((0, y, B, y + 30), fill=(255,) * 3)
star(d, M, 760, 330, 190, 12, (255,) * 3); d.ellipse((M - 160, 600, M + 160, 920), fill=(110,) * 3); star(d, M, 760, 130, 56, 5, (255,) * 3)
for y in (1230, 1400): star(d, M, y, 80, 34, 4, (255,) * 3)
save(im, 'Banner', (64, 128))

# ---- The toy box: its floor, the night on its walls, and the domino
im = Image.new('RGB', (B, B)); d = ImageDraw.Draw(im)
for i in range(4):
    for j in range(4):
        c = ((250, 236, 206), (120, 206, 196), (250, 236, 206), (244, 156, 170))[(i + j) % 2 + 2 * (j % 2 and (i + j) % 2)] if (i + j) % 2 == 0 or j % 2 == 0 else (244, 156, 170)
        d.rectangle((i * 256, j * 256, i * 256 + 255, j * 256 + 255), fill=tuple(k * 8 // 10 for k in c))
        d.rounded_rectangle((i * 256 + 8, j * 256 + 8, i * 256 + 247, j * 256 + 247), 40, fill=c)
save(im, 'Toy', (128, 128))
im = Image.new('RGB', (B, B), (44, 46, 122)); d = ImageDraw.Draw(im)
for x, y, r, c in ((180, 200, 74, 0), (640, 120, 44, 1), (880, 420, 66, 0), (420, 520, 52, 2), (130, 760, 48, 1), (700, 800, 80, 0), (930, 930, 34, 2), (360, 930, 36, 0)):
    star(d, x, y, r, r * .45, 5, ((250, 222, 110), (240, 150, 190), (130, 210, 240))[c], turn=.2 * c)
for i in range(26): x, y = (i * 389) % B, (i * 613 + 90) % B; d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=(190, 194, 240))
save(im, 'Night', (128, 128))
im = Image.new('RGB', (B // 2, 2 * B), (30, 26, 40)); d = ImageDraw.Draw(im)
d.rounded_rectangle((16, 16, B // 2 - 16, 2 * B - 16), 60, fill=(250, 244, 228)); d.rectangle((50, B - 12, B // 2 - 50, B + 12), fill=(30, 26, 40))
def pips(y, n, c):
    for px, py in {5: ((0, 0), (1, 1), (0, 2), (1, 0), (.5, 1), (1, 2)), 3: ((0, 0), (.5, 1), (1, 2))}[n]:
        if n == 5 and (px, py) == (1, 1): continue
        x, q = 120 + px * 272, y + 170 + py * 330; d.ellipse((x - 62, q - 62, x + 62, q + 62), fill=c)
pips(0, 5, (214, 60, 70)); pips(B, 3, (50, 120, 210))
save(im, 'Domino', (64, 256))
