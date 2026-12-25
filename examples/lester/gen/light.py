# The sun through the hall's window: assets/level/godrays.glb, which main.c adds
# over the hall, and the fairies' assets/level/sparkle.png
# and what the sculpture reflects, chrome.png:   python3 gen/light.py
# The colours are from the Cave demo's god ray.
import math, os, io, json, struct
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WAY = (-1.0, -.75, -.33)                    # the way the sun shines, for each metre in from the window
X, MID, HALF, SILL, SPRING = 20.1, 36.0, 5.6, 7.8, 12.6      # the window, as in entrance.py
SUN = (255, 204, 150)
bell = lambda v, at, w: math.exp(-((v - at) / w) ** 2)

# Across a shaft: a few streaks, nothing at its edges
ray = Image.new('RGB', (8, 64))
for y in range(64):
    v = (y + .5) / 64
    k = (.55 * bell(v, .5, .27) + .4 * bell(v, .3, .06) + .45 * bell(v, .56, .08) + .3 * bell(v, .76, .05)) * min(1, 6 * v, 6 * (1 - v))
    for x in range(8): ray.putpixel((x, y), tuple(int(min(1, k) * c) for c in SUN))
# On the floor: the window's panes, blurred. Across is z, up is away from the window
glass = Image.open(os.path.join(HERE, 'gen/textures/Glass.png')).convert('RGB').point(lambda v: min(255, int(v / .55))).resize((176, 176)).transpose(Image.FLIP_TOP_BOTTOM)
pool = Image.new('L', (256, 256)); d = ImageDraw.Draw(pool)
d.rectangle((40, 40, 215, 128), fill=255); d.pieslice((40, 40, 215, 215), 0, 180, fill=255)
for x in (98, 157): d.rectangle((x - 3, 0, x + 3, 255), fill=0)
d.rectangle((0, 125, 255, 131), fill=0)
lit = Image.new('RGB', (256, 256)); lit.paste(glass, (40, 40)); lit.paste((0, 0, 0), mask=pool.point(lambda v: 255 - v))
pool = lit.filter(ImageFilter.GaussianBlur(2.5)).resize((128, 128), Image.LANCZOS)
star = Image.new('RGB', (32, 32))
for y in range(32):
    for x in range(32):
        a, b = abs(x - 15.5) / 15.5, abs(y - 15.5) / 15.5
        k = max(0, 1 - a - b * 7) + max(0, 1 - b - a * 7) + .8 * bell(math.hypot(a, b), 0, .22)
        star.putpixel((x, y), (int(min(1, k) * 255),) * 3)
star.save(os.path.join(HERE, 'assets/level/sparkle.png'))

# What the sculpture's band reflects: a bright sky, a dark floor, the window
chrome = Image.new('RGB', (128, 128)); d = ImageDraw.Draw(chrome)
for y in range(128):
    v = y / 127
    k = .42 + .40 * (v / .5) ** 3 if v < .5 else .12 + .45 * ((v - .5) / .5) ** 1.5
    d.line((0, y, 128, y), fill=tuple(int(255 * min(1, k * c)) for c in (1, .98, .94)))
d.polygon([(74, 14), (104, 22), (100, 52), (72, 46)], fill=(255, 255, 255)); d.line((88, 14, 86, 52), fill=(130, 130, 140), width=3)
d.ellipse((14, 26, 44, 34), fill=(255, 255, 255)); d.ellipse((20, 84, 70, 92), fill=(210, 150, 80)); d.rectangle((0, 62, 128, 67), fill=(40, 36, 48))
chrome.filter(ImageFilter.GaussianBlur(1.5)).save(os.path.join(HERE, 'assets/level/chrome.png'))

parts = [([], [], [], []), ([], [], [], [])]        # places, uvs, colours, corners: the rays, the pool
def strip(part, row, uvs, bright, tint=(1, 1, 1)):
    """Quads between rows of two points."""
    pos, uv, col, idx = parts[part]
    for (a, b), (ta, tb), k in zip(row, uvs, bright):
        pos += [a, b]; uv += [ta, tb]; col += [tuple(k * c for c in tint) + (1,)] * 2
    n = len(pos) - 2 * len(row)
    for i in range(len(row) - 1):
        p = n + 2 * i
        q = [p, p + 1, p + 2, p + 1, p + 3, p + 2]
        idx.extend(q + q[::-1])                     # both sides
def shaft(a, b, bright, tint=(1, 1, 1)):
    """From the window between a and b, gone by where it meets the floor: no line there."""
    ts = [0, .12, .35, .6, .8, 1]
    row = [[tuple(p[k] + WAY[k] * p[1] / -WAY[1] * t for k in range(3)) for p in (a, b)] for t in ts]
    strip(0, row, [((t, 0), (t, 1)) for t in ts], [bright * f for f in (.9, 1.5, 1.45, 1.1, .6, 0)], tint)
for z, top, k, c in ((32.3, 16.2, .55, (1, .62, .60)), (36, 18, .62, (1, 1, .9)), (39.7, 16.2, .55, (.62, .95, 1.5))):    # the glass's colours
    shaft((X, SILL + 2.4, z), (X, top, z), k, c)
for y, k in ((11.6, .30), (15, .34)):               # and lying down, to be seen from the side
    shaft((X, y, MID - 4.6), (X, y, MID + 4.6), k)
def floor(y, z): return (X + WAY[0] * y / -WAY[1], .03, z + WAY[2] * y / -WAY[1])
# The ledge's rail is in the way of anything lower than 11 or so
low, high, wide = 11.2, SPRING + HALF, 256 / 176
lift = lambda y: 1 - (.156 + (y - SILL) / (high - SILL) * .684)
n = 5; ys = [low + (high + .9 - low) * i / n for i in range(n + 1)]
strip(1, [(floor(y, MID - HALF * wide), floor(y, MID + HALF * wide)) for y in ys],
      [((0, 1 - lift(y)), (1, 1 - lift(y))) for y in ys], [0] + [.85] * n)

blob, views, acc = b'', [], []
def put(data):
    global blob
    views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': len(data)}); blob += data + b'\0' * (-len(data) % 4)
    return len(views) - 1
def accessor(rows, kind, comp=5126):
    flat = [v for r in rows for v in r] if kind != 'SCALAR' else rows
    a = {'bufferView': put(struct.pack('<%d%s' % (len(flat), 'f' if comp == 5126 else 'I'), *flat)), 'componentType': comp, 'count': len(rows), 'type': kind}
    if kind == 'VEC3': a.update(min=[min(r[k] for r in rows) for k in range(3)], max=[max(r[k] for r in rows) for k in range(3)])
    acc.append(a); return len(acc) - 1
prims = []
for i, (pos, uv, col, idx) in enumerate(parts):
    prims.append({'attributes': {'POSITION': accessor(pos, 'VEC3'), 'NORMAL': accessor([(0, 1, 0)] * len(pos), 'VEC3'),
        'TEXCOORD_0': accessor(uv, 'VEC2'), 'COLOR_0': accessor(col, 'VEC4')}, 'indices': accessor(idx, 'SCALAR', 5125), 'material': i})
images = []
for im in (ray.resize((8, 64)), pool):
    f = io.BytesIO(); im.save(f, 'PNG'); images.append({'bufferView': put(f.getvalue()), 'mimeType': 'image/png'})
j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': 'godrays'}],
    'meshes': [{'primitives': prims}], 'images': images, 'samplers': [{'wrapS': 33071, 'wrapT': 33071}],
    'textures': [{'source': i, 'sampler': 0} for i in range(2)],
    'materials': [{'name': n, 'pbrMetallicRoughness': {'baseColorTexture': {'index': i}, 'metallicFactor': 0, 'roughnessFactor': 1}} for i, n in enumerate(('Ray', 'Pool'))],
    'buffers': [{'byteLength': len(blob)}], 'bufferViews': views, 'accessors': acc}).encode()
j += b' ' * (-len(j) % 4)
with open(os.path.join(HERE, 'assets/level/godrays.glb'), 'wb') as f:
    f.write(struct.pack('<III', 0x46546C67, 2, 28 + len(j) + len(blob)))
    f.write(struct.pack('<II', len(j), 0x4E4F534A) + j + struct.pack('<II', len(blob), 0x004E4942) + blob)
