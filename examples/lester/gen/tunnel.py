# The slide. Makes assets/level/tunnel.glb, all of it a mirror for the picture
# assets/level/shine.png, and tunnel.h, the way down it for main.c:
#   python3 gen/tunnel.py       (then entrance.py, which puts the landing where this ends)
# Metres, in the game's axes: y up, z the way the rooms go, +x left.
import math, os, struct, json, colorsys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LENGTH, STEP, SIDES, R = 420.0, 1.5, 16, 2.8
MOUTH = (-6.0, 3.8, 178.0)      # where the pipe itself starts, under the mouth in the last room's grass
def ease(t): t = max(0, min(1, t)); return t * t * (3 - 2 * t)
def add(a, b, k=1): return tuple(p + q * k for p, q in zip(a, b))
def dot(a, b): return sum(p * q for p, q in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def unit(a): k = math.sqrt(dot(a, a)); return tuple(p / k for p in a)
def way(s):
    """Which way it goes, this far down it."""
    down = 90 + (32 - 90) * ease(s / 34)
    down += 13 * math.sin((s - 34) / 13) * ease((s - 34) / 20) * ease((LENGTH - 60 - s) / 30)
    down *= 1 - ease((s - (LENGTH - 45)) / 40)          # level at the end
    turn = 62 * math.sin((s - 20) / 24) * ease((s - 20) / 30) * ease((190 - s) / 30)
    turn += 360 * ease((s - 175) / 150)                 # once right round
    turn -= 55 * math.sin((s - 325) / 60 * 2 * math.pi) * ease((s - 325) / 12) * ease((385 - s) / 12)
    a, b = math.radians(down), math.radians(turn)
    return (math.sin(b) * math.cos(a), -math.sin(a), math.cos(b) * math.cos(a))
N = round(LENGTH / STEP)
path = [MOUTH]
for i in range(N):
    p = path[-1]
    for k in range(10): p = add(p, way((i + (k + .5) / 10) * STEP), STEP / 10)
    path.append(p)
END = path[-1]                  # the middle of the hole it comes out of, facing +z

if __name__ == '__main__':
    # Rings: middle, way, across, how wide, and the slope of the wall there (along, out)
    side, rings = (1.0, 0.0, 0.0), []
    prof = [(.05-.1, 4.7), (.3, 4.45), (.55, 4.1), (.6, 3.8), (.45, 3.5), (0, 3.15), (-.6, 2.98), (-1.3, 2.86)]  # over the grass, how wide
    for y, r in prof: rings.append(((MOUTH[0], 6 + y, MOUTH[2]), (0, -1, 0), side, r))
    for i, p in enumerate(path):
        t = way(i * STEP); side = unit(add(side, t, -dot(side, t)))
        rings.append((p, t, side, R))
    for out, r in ((.12, 3.0), (.2, 3.4), (.16, 3.9), (.02, 4.3)): rings.append((add(END, (0, 0, 1), out), (0, 0, 1), side, r))
    pos, nor, col, idx = [], [], [], []
    along = 0
    for i, (c, t, x, r) in enumerate(rings):
        a, b = rings[max(i-1, 0)], rings[min(i+1, len(rings)-1)]
        ds, dr = dot(add(b[0], a[0], -1), t), b[3] - a[3]
        if i: along += math.dist(c, a[0])
        y = cross(t, x)
        # Its colour drifts the further down it is
        hue = (.13 + along / 130) % 1
        tint = colorsys.hsv_to_rgb(hue, .62 * ease((along - 25) / 50), 1)
        for k in range(SIDES):
            g = 2 * math.pi * k / SIDES
            e = add(tuple(v * math.cos(g) for v in x), y, math.sin(g))
            q = add(tuple(v * math.cos(g) for v in y), x, -math.sin(g))     # round it
            n = unit(add(tuple(-v * ds for v in e), t, dr))
            # The wall is smooth; only what it reflects ripples, in a slow twist
            n = add(n, t, .42 * math.sin(along / 2.3 + 2 * g))
            n = unit(add(n, q, .34 * math.sin(along / 3.7 - 3 * g)))
            pos.append(add(c, e, r)); nor.append(n); col.append((*tint, 1))
    for i in range(len(rings) - 1):
        for k in range(SIDES):
            a, b = i * SIDES + k, i * SIDES + (k + 1) % SIDES
            for tri in ((a, b, a + SIDES), (b, b + SIDES, a + SIDES)):
                f = cross(add(pos[tri[1]], pos[tri[0]], -1), add(pos[tri[2]], pos[tri[0]], -1))
                m = add(pos[tri[0]], add(rings[i][0], rings[i][1], 0), -1)      # out from the middle
                good = dot(f, add(add(nor[tri[0]], nor[tri[1]]), nor[tri[2]])) > 0
                idx.extend(tri if good else (tri[0], tri[2], tri[1]))
    blob = b''.join(struct.pack('<%df' % (len(v) * len(v[0])), *[f for p in v for f in p]) for v in (pos, nor, col))
    n = len(pos); at = [0, n * 12, n * 24, n * 40]
    blob += struct.pack('<%dI' % len(idx), *idx)
    size = [n * 12, n * 12, n * 16, len(idx) * 4]
    acc = [{'bufferView': i, 'componentType': 5126, 'count': n, 'type': ty} for i, ty in enumerate(('VEC3', 'VEC3', 'VEC4'))]
    acc[0].update(min=[min(p[k] for p in pos) for k in range(3)], max=[max(p[k] for p in pos) for k in range(3)])
    acc.append({'bufferView': 3, 'componentType': 5125, 'count': len(idx), 'type': 'SCALAR'})
    j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': 'tunnel'}],
        'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1, 'COLOR_0': 2}, 'indices': 3, 'material': 0}]}],
        'materials': [{'name': 'Shine', 'pbrMetallicRoughness': {'metallicFactor': 1, 'roughnessFactor': 0}}],
        'buffers': [{'byteLength': len(blob)}], 'accessors': acc,
        'bufferViews': [{'buffer': 0, 'byteOffset': a, 'byteLength': s} for a, s in zip(at, size)]}).encode()
    j += b' ' * (-len(j) % 4)
    with open(os.path.join(HERE, 'assets/level/tunnel.glb'), 'wb') as f:
        f.write(struct.pack('<III', 0x46546C67, 2, 28 + len(j) + len(blob)))
        f.write(struct.pack('<II', len(j), 0x4E4F534A) + j + struct.pack('<II', len(blob), 0x004E4942) + blob)
    with open(os.path.join(HERE, 'tunnel.h'), 'w') as f:
        f.write('/* Made by tunnel.py: the slide. Do not edit */\n')
        f.write(f'#define SLIDE_X {MOUTH[0]:.2f}f\n#define SLIDE_Z {MOUTH[2]:.2f}f\n#define SLIDE_R {R:.2f}f\n#define SLIDE_STEP {STEP:.2f}f\n')
        f.write('/* Where landing.dms goes */\n#define LANDING_X %.3ff\n#define LANDING_Y %.3ff\n#define LANDING_Z %.3ff\n' % (END[0], END[1] - 13, END[2]))
        f.write('/* The middle of it, a point every SLIDE_STEP metres */\nstatic const float slide_path[][3] = {\n')
        f.write(''.join('    { %.3ff, %.3ff, %.3ff },\n' % p for p in path) + '};\n')
    # Checks: does it run into itself, and how far can one see down it
    near = min(math.dist(path[i], path[j]) for i in range(0, N, 2) for j in range(i + 20, N, 2))
    print('tunnel: %d triangles, ends %s, nearest it comes to itself %.1f m' % (len(idx) // 3, tuple(round(v, 1) for v in END), near))
    far = 0
    for i in range(0, N, 2):
        for j in range(i + 4, N):
            d = unit(add(path[j], path[i], -1))
            if any(math.dist(cross(add(path[k], path[i], -1), d), (0, 0, 0)) > R * 1.9 for k in range(i, j)): break
            far = max(far, (j - i) * STEP)
    print('tunnel: seen at most about %.0f m on' % far)
