# The pond in the hall: assets/level/water.glb, a flat grid that main.c makes waves
# in, gen/textures/Pond.png for its bottom, and water.h:   python3 gen/water.py
# Each corner's place in the grid is in its UV, for main.c to read back: what it
# shows of the picture is worked out there, every frame, after SH4DER-PVR's ocean.
import math, os, io, json, struct, random
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CELL, X0, Z0, W, D, LEVEL = .56, -7.0, 42.98, 26, 14, 1.42
INNER = [(-5.24, 50.1), (-6.68, 47.56), (-6.68, 45.56), (-3.62, 43.22), (3.62, 43.22), (6.68, 45.56), (6.68, 47.56), (5.24, 50.1)]
RIM = .25                                   # it goes this far in under the rim, which hides its edge
def tuck(x, z):
    """A corner that would be past the rim, brought back under it."""
    for again in range(4):
        for (ax, az), (bx, bz) in zip(INNER, INNER[1:] + INNER[:1]):
            k = math.hypot(bx - ax, bz - az); nx, nz = (bz - az) / k, -(bx - ax) / k
            if nx * (ax + bx) / 2 + nz * ((az + bz) / 2 - 46.6) < 0: nx, nz = -nx, -nz
            out = (x - ax) * nx + (z - az) * nz - RIM
            if out > 1e-6: x -= nx * out; z -= nz * out
    return x, z

# What it reflects, looking up from it: the dark hall, the pale panels over the
# balcony (up the picture) and the window's sun (to its left, which is +x)
N = 128
sky = Image.new('RGB', (N, N), (16, 40, 66)); d = ImageDraw.Draw(sky)
for y in range(N):
    k = y / N
    d.line((0, y, N, y), fill=tuple(int(a + (b - a) * k) for a, b in zip((16, 40, 70), (44, 96, 130))))
for i in range(4): d.rectangle((14 + i * 27, 98, 34 + i * 27, 122), fill=(170, 220, 235))
d.rectangle((92, 34, 121, 78), fill=(255, 226, 170))
for y in (48, 62): d.rectangle((92, y, 121, y + 2), fill=(120, 120, 120))
random.seed(4)
for i in range(26):
    x, y = random.randrange(8, 88), random.randrange(8, 92); d.ellipse((x, y, x + random.randrange(3, 14), y + 2), fill=(60, 116, 150))
d.ellipse((52, 50, 74, 76), fill=(255, 150, 50)); d.ellipse((58, 56, 68, 70), fill=(255, 220, 140))      # the crystal, right overhead
sky = sky.filter(ImageFilter.GaussianBlur(1.6))

# The bottom: light through the ripples, that main.c slides along
M = 128
pts = [(random.random() * M, random.random() * M) for i in range(22)]
pond = Image.new('RGB', (M, M))
for y in range(M):
    for x in range(M):
        near = sorted(math.hypot(min(abs(x - a), M - abs(x - a)), min(abs(y - b), M - abs(y - b))) for a, b in pts)[:2]
        k = max(0, 1 - (near[1] - near[0]) / 7) ** 1.6
        pond.putpixel((x, y), tuple(int(a + (b - a) * k) for a, b in zip((26, 112, 142), (190, 250, 240))))
pond.filter(ImageFilter.GaussianBlur(.8)).save(os.path.join(HERE, 'gen/textures/Pond.png'))

pos, uv, col, idx, at = [], [], [], [], {}
def corner(i, j):
    if (i, j) not in at:
        at[i, j] = len(pos)
        x, z = tuck(X0 + i * CELL, Z0 + j * CELL); pos.append((x, LEVEL, z)); uv.append((i / 32, j / 32)); col.append((1 - (i + j) % 5 / 20,) * 3 + (1,))
    return at[i, j]
for j in range(D - 1):
    for i in range(W - 1):
        c = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
        flat = [tuck(X0 + q[0] * CELL, Z0 + q[1] * CELL) for q in c]
        for k in (1, 2):
            (ax, az), (bx, bz), (cx, cz) = flat[0], flat[k], flat[k + 1]
            if abs((bx - ax) * (cz - az) - (bz - az) * (cx - ax)) > 2e-3: idx += [corner(*c[0]), corner(*c[k]), corner(*c[k + 1])]
blob, views, acc = b'', [], []
def put(data):
    global blob
    views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': len(data)}); blob += data + b'\0' * (-len(data) % 4)
    return len(views) - 1
def accessor(rows, kind):
    flat = [v for r in rows for v in r] if kind != 'SCALAR' else rows
    a = {'bufferView': put(struct.pack('<%d%s' % (len(flat), 'I' if kind == 'SCALAR' else 'f'), *flat)), 'componentType': 5125 if kind == 'SCALAR' else 5126, 'count': len(rows), 'type': kind}
    if kind == 'VEC3': a.update(min=[min(r[k] for r in rows) for k in range(3)], max=[max(r[k] for r in rows) for k in range(3)])
    acc.append(a); return len(acc) - 1
prim = {'attributes': {'POSITION': accessor(pos, 'VEC3'), 'NORMAL': accessor([(0, 1, 0)] * len(pos), 'VEC3'), 'TEXCOORD_0': accessor(uv, 'VEC2'),
    'COLOR_0': accessor(col, 'VEC4')}, 'indices': accessor(idx, 'SCALAR'), 'material': 0}
f = io.BytesIO(); sky.save(f, 'PNG'); image = {'bufferView': put(f.getvalue()), 'mimeType': 'image/png'}
j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': 'water'}],
    'meshes': [{'primitives': [prim]}], 'images': [image], 'textures': [{'source': 0, 'sampler': 0}], 'samplers': [{'wrapS': 33071, 'wrapT': 33071}],
    'materials': [{'name': 'Water', 'alphaMode': 'BLEND', 'doubleSided': True, 'pbrMetallicRoughness': {'baseColorFactor': [1, 1, 1, .5], 'baseColorTexture': {'index': 0}, 'metallicFactor': 0, 'roughnessFactor': 1}}],
    'buffers': [{'byteLength': len(blob)}], 'bufferViews': views, 'accessors': acc}).encode()
j += b' ' * (-len(j) % 4)
with open(os.path.join(HERE, 'assets/level/water.glb'), 'wb') as f:
    f.write(struct.pack('<III', 0x46546C67, 2, 28 + len(j) + len(blob)))
    f.write(struct.pack('<II', len(j), 0x4E4F534A) + j + struct.pack('<II', len(blob), 0x004E4942) + blob)
with open(os.path.join(HERE, 'water.h'), 'w') as f:
    f.write('/* Made by water.py: the pond\'s grid. Do not edit */\n')
    f.write(f'#define POND_CELL {CELL:.2f}f\n#define POND_X {X0:.2f}f\n#define POND_Z {Z0:.2f}f\n#define POND_W {W}\n#define POND_D {D}\n#define POND_LEVEL {LEVEL:.2f}f\n')
print('water:', len(pos), 'corners', len(idx) // 3, 'triangles')
