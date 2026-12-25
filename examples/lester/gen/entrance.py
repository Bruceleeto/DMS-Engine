# The entrance hall. Makes assets/level/entrance.glb, plants.glb, apart so that
# he can walk through them, and what main.c moves: sculpture.glb, door.glb and
# switch.glb. bamboo.glb is apart too: he stands on 'Collision shoot', a little wider.
# The last room is arena.glb, with block.glb and star.glb for main.c to put in it, and
# arena.h, where its moving blocks go:
#   blender -b --factory-startup -P gen/entrance.py
# Metres, in the game's axes: y up, z the way he faces at the start, +x his left.
import bpy, math, os
from mathutils import Vector as V

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FLOOR_X, WALL_X = 13.0, 19.0      # half widths: the floor, and out to the walls
FRONT, BACK = -8.0, 62.0
UP, TOP = 6.0, 21.0             # ledges and balcony; ceiling
STAIR_X, STAIR_Z, STEPS = 8.5, 34.0, 30
RISE, RUN = UP / STEPS, 0.45
BALC = STAIR_Z + STEPS * RUN    # 47.5: the stairs' top
IN_X, RECESS = 5.8, BALC + 2.6                   # the balcony front, set back behind the planter

PIERS = (-4.0, 10.0, 24.0, 48.0)
COLOURS = {     # shown as they are, times the baked light: indoors that is about half
    'Floor': (.62, .60, .66), 'Carpet': (.95, .92, .88), 'Wall': (.72, .70, .74),
    'Ribs': (.50, .50, .56), 'Panel': (.92, .90, .87), 'Trim': (1.0, .97, .85),
    'Step': (.95, .86, .62), 'Ceiling': (.55, .54, .58), 'Door': (.72, .54, .38),
    'Pond': (1, 1, 1), 'Petal': (1.0, .60, .78), 'Petal2': (1.0, .88, .70), 'Leaf': (.36, .70, .32), 'Gold': (1.0, .80, .34),
    'Flame': (1.0, .62, .22), 'Ember': (1.0, .42, .10), 'Spark': (1.0, .84, .45), 'Red': (.90, .30, .28), 'Orange': (.96, .58, .24), 'Yellow': (.97, .86, .36),
    'Green': (.36, .74, .42), 'Blue': (.30, .56, .90), 'Violet': (.62, .40, .82),
    'Collision': (1, 1, 1),                 # felt, never drawn
    'Collision door': (1, 1, 1),            # the same; main.c lifts it with the door
    'Collision line': (1, 1, 1),            # the way over the drop; main.c draws it where it is lit
    'Collision door2': (1, 1, 1), 'Collision shoot': (1, 1, 1),
    'Bamboo': (.62, .74, .30), 'Knuckle': (.36, .44, .16), 'Cut': (.98, .92, .62),
    'Flute': (1, 1, 1),                     # the pillars: one groove to a side
    'Collision door3': (1, 1, 1), 'Collision room': (1, 1, 1),
    'Sky': (1, 1, 1), 'Lawn': (1, 1, 1), 'Grass': (1, 1, 1),
    'BlockG': (.50, .86, .20), 'BlockR': (.90, .13, .13), 'BlockN': (.42, .34, .22), 'BlockW': (1, 1, 1),
    'BlockP': (.66, .42, .86), 'BlockT': (.36, .70, .46), 'BlockY': (.90, .78, .46), 'Star': (1.0, .84, .20),
    'Pad': (.80, .10, .13), 'Dark': (.24, .26, .27), 'Olive': (.52, .50, .30),
    'Drop1': (.26, .28, .34), 'Drop2': (.36, .38, .44), 'Drop3': (.48, .50, .56), 'Drop4': (.62, .64, .70),
    'Lead': (.07, .06, .10), 'Toy': (1, 1, 1), 'Night': (1, 1, 1), 'Domino': (1, 1, 1), 'Chrome': (.86, .88, .96),
    'Rug': (1, 1, 1), 'Tile': (1, 1, 1), 'Glass': (1, 1, 1), 'Lantern': (.80, .40, .10),      # hallart.py's
    'BannerR': (.92, .22, .22), 'BannerO': (.98, .56, .16), 'BannerG': (.24, .70, .36), 'BannerB': (.22, .48, .92), 'BannerV': (.60, .34, .84),
    'Bone': (.96, .93, .80), 'Bone2': (.70, .66, .55), 'Socket': (.05, .02, .04), 'Heart': (1.0, .16, .12), 'Moon': (.50, .68, 1.0),
    'DropT': (.52, .56, .74), 'DropF': (.44, .48, .66),
    'Lava': (1, 1, 1), 'LavaGlow': (1, 1, 1), 'LavaLight': (1.0, .20, .03),      # lava.py's; and what lights the walls
    'Outside': (.45, .60, .66), 'Lamp': (1.0, .90, .62),
}
# Materials with a picture in gen/textures/ (Boddo's, or hallart.py's, water.py's and lava.py's): metres it covers
# before it repeats. The rest are plain.
TILE = {'Floor': 3, 'Carpet': 4, 'Wall': 5, 'Ribs': 5, 'Panel': 3, 'Trim': 1.2, 'Gold': 1.2, 'Leaf': 1, 'Flute': 1, 'Step': 2, 'Ceiling': 6,
        'Pond': 2.4, 'Pad': 3, 'Dark': 5, 'Olive': 4, 'Lava': 9, 'LavaGlow': 9, 'DropT': 5, 'DropF': 4, 'Drop1': 5, 'Drop2': 5, 'Drop3': 5, 'Drop4': 5,
        'Outside': 15, 'Door': 1, 'Sky': 16, 'Lawn': 4, 'Grass': 4}
TILE.update({b: 1 for b in COLOURS if b.startswith(('Block', 'Banner'))}); TILE.update({'Rug': 9.4, 'Tile': 4, 'Glass': 11.2, 'Toy': 4.8, 'Night': 8, 'Domino': 1})     # the whole picture on each face
SHARED = ('Drop', 'Block', 'Banner')              # one picture, many colours
def uv(mat, p, n):
    """Where on its picture a point (game axes) of a face looking along n is."""
    if mat == 'Door':                       # the whole picture on the pair of leaves
        wide, high = (7.4, 8.27) if p.z < 0 and p.z < -1 else (4.74, 6.09)
        return p.x / wide + .5, (p.y - (UP if p.z > 1 else 0)) / high
    if mat == 'Rug': return p.x / 9.6 + .5, (p.z - FRONT) / 9.4     # five panels of it
    if mat == 'Glass': return (p.z - 30.4) / 11.2, (p.y - 7.8) / 10.4
    k = TILE.get(mat, 1)
    a = [abs(c) for c in n]
    if a[1] >= max(a[0], a[2]): return p.x / k, p.z / k
    across = p.z if a[0] > a[2] else p.x
    if mat == 'Outside': return across / (2 * k), (p.y - UP) / k
    return across / k, p.y / k
verts, faces, mats = [], [], []
given = {}                              # a face's own places on its picture, if uv() is not to say
names = list(COLOURS)

def poly(mat, pts, face):
    """One flat polygon, wound to face the way of `face`."""
    pts = [V(p) for p in pts]
    n = V((0, 0, 0))
    for i in range(len(pts)): n += pts[i].cross(pts[(i + 1) % len(pts)])
    if n.length < 1e-7: return
    if n.dot(V(face)) < 0: pts.reverse()
    base = len(verts)
    verts.extend((p.x, -p.z, p.y) for p in pts)     # Blender is z up
    faces.append(range(base, base + len(pts))); mats.append(names.index(mat))

def quad(mat, a, b, c, d, face, size=3.2):
    """a b c d in order round the edge, cut up so the bake has vertices to light."""
    a, b, c, d = map(V, (a, b, c, d))
    nu = max(1, round(max((b - a).length, (c - d).length) / size))
    nv = max(1, round(max((d - a).length, (c - b).length) / size))
    at = lambda u, v: a.lerp(b, u).lerp(d.lerp(c, u), v)
    for i in range(nu):
        for j in range(nv):
            poly(mat, [at(i / nu, j / nv), at((i + 1) / nu, j / nv),
                       at((i + 1) / nu, (j + 1) / nv), at(i / nu, (j + 1) / nv)], face)

def rail(a, b, inward, high=0.5, thick=0.2):
    """A low wall along a ledge's edge, a to b, its thickness going `inward`."""
    a, b, t = V(a), V(b), V(inward).normalized() * thick
    h = V((0, high, 0))
    quad('Trim', a, b, b + h, a + h, -t)
    quad('Trim', a + t, b + t, b + t + h, a + t + h, t)
    quad('Trim', a + h, b + h, b + t + h, a + t + h, (0, 1, 0))
    along = b - a
    poly('Trim', [a, a + t, a + t + h, a + h], -along)
    poly('Trim', [b, b + t, b + t + h, b + h], along)

# ---- Floor, with the rug let into it
CARPET, TIP = 4.8, 39.0
xs = [0, 2.4, 4.8, 6.6, 8.5, 10.7, 13.0]
zs = [FRONT + i * (STAIR_Z - FRONT) / 18 for i in range(19)] + [36.5, TIP, TIP + 1.5, TIP + 3, 44.5, BALC, RECESS]
for s in (1, -1):
    for x0, x1 in zip(xs, xs[1:]):
        for z0, z1 in zip(zs, zs[1:]):
            if x0 >= STAIR_X and z0 >= BALC: continue               # under the balcony
            c = [(s*x0, 0, z0), (s*x1, 0, z0), (s*x1, 0, z1), (s*x0, 0, z1)]
            poly('Rug' if x1 <= CARPET and z1 <= TIP else 'Tile', c, (0, 1, 0))

for s in (1, -1):
    # ---- Ledge down each side, joining the balcony
    quad('Wall', (s*FLOOR_X, .5, FRONT), (s*FLOOR_X, .5, STAIR_Z), (s*FLOOR_X, UP, STAIR_Z), (s*FLOOR_X, UP, FRONT), (-s, 0, 0))
    quad('Wall', (s*FLOOR_X, 0, STAIR_Z), (s*FLOOR_X, 0, BALC), (s*FLOOR_X, UP, BALC), (s*FLOOR_X, UP, STAIR_Z), (-s, 0, 0))
    quad('Ribs', (s*(FLOOR_X-.25), 0, FRONT), (s*(FLOOR_X-.25), 0, STAIR_Z), (s*FLOOR_X, .5, STAIR_Z), (s*FLOOR_X, .5, FRONT), (-s, .5, 0))
    poly('Ribs', [(s*(FLOOR_X-.25), 0, STAIR_Z), (s*FLOOR_X, 0, STAIR_Z), (s*FLOOR_X, .5, STAIR_Z)], (0, 0, 1))
    quad('Tile', (s*FLOOR_X, UP, FRONT), (s*WALL_X, UP, FRONT), (s*WALL_X, UP, BACK), (s*FLOOR_X, UP, BACK), (0, 1, 0), 3.0)
    rail((s*FLOOR_X, UP, FRONT), (s*FLOOR_X, UP, BALC), (s, 0, 0))

    # ---- Stairs, against the ledge, open underneath
    under = lambda i: max(0, (i - 1) * RISE)            # the underside, at step i
    LOW = 12                                            # he fits below from this step on
    for i in range(STEPS):
        z, y = STAIR_Z + i * RUN, i * RISE
        quad('Step', (s*STAIR_X, y, z), (s*FLOOR_X, y, z), (s*FLOOR_X, y+RISE, z), (s*STAIR_X, y+RISE, z), (0, 0, -1), 2.3)
        quad('Step', (s*STAIR_X, y+RISE, z), (s*FLOOR_X, y+RISE, z), (s*FLOOR_X, y+RISE, z+RUN), (s*STAIR_X, y+RISE, z+RUN), (0, 1, 0), 2.3)
        poly('Wall', [(s*STAIR_X, under(i), z), (s*STAIR_X, under(i+1), z+RUN), (s*STAIR_X, y+RISE, z+RUN), (s*STAIR_X, y+RISE, z)], (-s, 0, 0))
        if i < LOW:
            poly('Collision', [(s*STAIR_X, 0, z), (s*STAIR_X, 0, z+RUN), (s*STAIR_X, under(i+1), z+RUN), (s*STAIR_X, under(i), z)], (-s, 0, 0))
    z = lambda i: STAIR_Z + i * RUN
    quad('Wall', (s*STAIR_X, 0, z(1)), (s*FLOOR_X, 0, z(1)), (s*FLOOR_X, under(STEPS), BALC), (s*STAIR_X, under(STEPS), BALC), (0, -1, 0), 2.3)
    poly('Collision', [(s*STAIR_X, 0, z(LOW)), (s*FLOOR_X, 0, z(LOW)), (s*FLOOR_X, under(LOW), z(LOW)), (s*STAIR_X, under(LOW), z(LOW))], (0, 0, 1))
    quad('Wall', (s*STAIR_X, 0, BALC), (s*FLOOR_X, 0, BALC), (s*FLOOR_X, UP, BALC), (s*STAIR_X, UP, BALC), (0, 0, -1))
    rail((s*STAIR_X, RISE, STAIR_Z), (s*STAIR_X, UP, BALC - RUN), (s, 0, 0), .55)
    rail((s*STAIR_X, UP, BALC - RUN), (s*STAIR_X, UP, BALC), (s, 0, 0))

    # ---- Balcony: its front runs back into a recess for the planter
    quad('Wall', (s*STAIR_X, 0, BALC), (s*IN_X, 0, RECESS), (s*IN_X, UP, RECESS), (s*STAIR_X, UP, BALC), (-s, 0, -1))
    rail((s*STAIR_X, UP, BALC), (s*IN_X, UP, RECESS), (s, 0, 1))
    poly('Tile', [(s*STAIR_X, UP, BALC), (s*STAIR_X, UP, RECESS), (s*IN_X, UP, RECESS)], (0, 1, 0))
    quad('Tile', (s*STAIR_X, UP, BALC), (s*FLOOR_X, UP, BALC), (s*FLOOR_X, UP, RECESS), (s*STAIR_X, UP, RECESS), (0, 1, 0))

    # ---- Piers leaning on the side walls
    for z in PIERS + (59.6,):
        foot, head, h = WALL_X - 2.4, WALL_X - .3, 1.8
        quad('Ribs', (s*foot, UP, z-h), (s*foot, UP, z+h), (s*head, TOP, z+h), (s*head, TOP, z-h), (-s, 0, 0))
        for e in (-h, h):
            poly('Ribs', [(s*foot, UP, z+e), (s*WALL_X, UP, z+e), (s*WALL_X, TOP, z+e), (s*head, TOP, z+e)], (0, 0, e))

quad('Wall', (-IN_X, 0, RECESS), (IN_X, 0, RECESS), (IN_X, UP, RECESS), (-IN_X, UP, RECESS), (0, 0, -1))
rail((-IN_X, UP, RECESS), (IN_X, UP, RECESS), (0, 0, 1))
quad('Tile', (-FLOOR_X, UP, RECESS), (FLOOR_X, UP, RECESS), (FLOOR_X, UP, BACK), (-FLOOR_X, UP, BACK), (0, 1, 0), 3.0)

for i in range(2):                       # a rug on the balcony too, up to the door
    for j in range(3):
        at = [(-3 + 3*(i+a), 52.3 + 9.4*(j+b)/3) for a, b in ((0, 1), (1, 1), (1, 0), (0, 0))]
        given[len(faces)] = [((x + 3) / 6, (z - 52.3) / 9.4) for x, z in at]
        poly('Rug', [(x, UP + .03, z) for x, z in at], (0, 1, 0))

# ---- Side walls. His left has the arched window
quad('Wall', (-WALL_X, UP, FRONT), (-WALL_X, UP, BACK), (-WALL_X, TOP, BACK), (-WALL_X, TOP, FRONT), (1, 0, 0))
MID, HALF, SILL, SPRING, DEEP = 36.0, 5.6, 7.8, 12.6, 1.2
W = WALL_X
quad('Wall', (W, UP, FRONT), (W, UP, MID-HALF), (W, TOP, MID-HALF), (W, TOP, FRONT), (-1, 0, 0))
quad('Wall', (W, UP, MID+HALF), (W, UP, BACK), (W, TOP, BACK), (W, TOP, MID+HALF), (-1, 0, 0))
quad('Wall', (W, UP, MID-HALF), (W, UP, MID+HALF), (W, SILL, MID+HALF), (W, SILL, MID-HALF), (-1, 0, 0))
arch = [(MID - HALF * math.cos(math.pi * i / 10), SPRING + HALF * math.sin(math.pi * i / 10)) for i in range(11)]
for (z0, y0), (z1, y1) in zip(arch, arch[1:]):
    poly('Wall', [(W, y0, z0), (W, y1, z1), (W, TOP, z1), (W, TOP, z0)], (-1, 0, 0))
edge = [(MID - HALF, SILL)] + arch + [(MID + HALF, SILL)]
for (z0, y0), (z1, y1) in zip(edge, edge[1:] + edge[:1]):
    poly('Trim', [(W, y0, z0), (W, y1, z1), (W+DEEP, y1, z1), (W+DEEP, y0, z0)], (0, 12.0-(y0+y1)/2, MID-(z0+z1)/2))
poly('Glass', [(W+DEEP, y, z) for z, y in edge], (-1, 0, 0))
def bar(z0, y0, z1, y1):                # its frame
    a, b = W + .35, W + DEEP
    poly('Lead', [(a, y0, z0), (a, y0, z1), (a, y1, z1), (a, y1, z0)], (-1, 0, 0))
    if y1 - y0 > z1 - z0:
        for z, f in ((z0, -1), (z1, 1)): poly('Lead', [(a, y0, z), (b, y0, z), (b, y1, z), (a, y1, z)], (0, 0, f))
    else:
        for y, f in ((y0, -1), (y1, 1)): poly('Lead', [(a, y, z0), (b, y, z0), (b, y, z1), (a, y, z1)], (0, f, 0))
for s in (-1, 1): bar(MID + s*1.9 - .16, SILL, MID + s*1.9 + .16, SPRING + 5.3)
bar(MID - HALF, SPRING - .16, MID + HALF, SPRING + .16)

# ---- End walls, each with a door in a leaning frame
def door(z, y, face, wide, high, mat='Panel', deep=.05, leaves=True):
    d = V((0, 0, face))
    out = [(-wide, 0), (-wide*.47, high), (wide*.47, high), (wide, 0)]
    inn = [(-wide*.74, 0), (-wide*.32, high*.87), (wide*.32, high*.87), (wide*.74, 0)]
    at = lambda p, k: (p[0], y + p[1], z + face * k)
    for i in range(3):
        a, b, c, e = out[i], out[i+1], inn[i+1], inn[i]
        poly(mat, [at(a, .35), at(b, .35), at(c, .35), at(e, .35)], d)
        mid = V(((a[0]+b[0])/2, (a[1]+b[1])/2 - high*.4, 0))
        poly(mat, [at(a, 0), at(b, 0), at(b, .35), at(a, .35)], mid)
        poly(mat, [at(e, deep), at(c, deep), at(c, .35), at(e, .35)], -mid)
    for s in (0, 1) if leaves else ():                  # two leaves
        poly('Door', [at(inn[0 if s else 3], .05), at((0, 0), .05), at((0, high*.87), .05), at(inn[1 if s else 2], .05)], d)
for s in (-1, 1):                                       # round the way through, its edge behind the frame
    quad('Panel', (s*WALL_X, UP, BACK), (s*2.78, UP, BACK), (s*1.26, UP+6.5, BACK), (s*WALL_X, UP+6.5, BACK), (0, 0, -1))
quad('Panel', (-WALL_X, UP+6.5, BACK), (WALL_X, UP+6.5, BACK), (WALL_X, TOP, BACK), (-WALL_X, TOP, BACK), (0, 0, -1))
quad('Wall', (-WALL_X, UP, FRONT), (WALL_X, UP, FRONT), (WALL_X, TOP, FRONT), (-WALL_X, TOP, FRONT), (0, 0, 1))
quad('Wall', (-FLOOR_X, 0, FRONT), (FLOOR_X, 0, FRONT), (FLOOR_X, UP, FRONT), (-FLOOR_X, UP, FRONT), (0, 0, 1))
door(BACK, UP, -1, 3.2, 7.0, 'Trim', deep=-.3, leaves=False)
LEAF = [(-2.37, 0), (2.37, 0), (1.03, 6.09), (-1.03, 6.09)]     # what shuts it, .15 in: door.glb
poly('Collision door', [(x, UP + y, BACK + .15) for x, y in LEAF], (0, 0, -1))
# ---- Behind it, a corridor and a long room, twice over: a ledge at each end, a
# drop between. PADS, LINE and SHOOTS are in main.c too: change both.
SIDE, LID, PIT, HIGH = 11.0, UP + 10, UP - 10, UP + 6.6
def corridor(z, end, felt=False):
    """From the wall at z, with a way through it, to the room at end. felt: not drawn."""
    a = z + .3
    def quad(mat, *a, **k): globals()['quad']('Collision room' if felt else mat, *a, **k)
    quad('Carpet', (-3, UP, z), (3, UP, z), (3, UP, end), (-3, UP, end), (0, 1, 0), size=2)
    quad('Ceiling', (-3, HIGH, a), (3, HIGH, a), (3, HIGH, end), (-3, HIGH, end), (0, -1, 0))
    for s in (-1, 1):
        quad('Trim', (s*3, UP, a), (s*3, UP, end), (s*3, HIGH, end), (s*3, HIGH, a), (-s, 0, 0))
        quad('Trim', (s*3, UP, a), (s*2.37, UP, a), (s*1.03, UP+6.09, a), (s*3, UP+6.09, a), (0, 0, 1))
    quad('Trim', (-3, UP+6.09, a), (3, UP+6.09, a), (3, HIGH, a), (-3, HIGH, a), (0, 0, 1))
LAVA = -.5                              # how high it is; main.c draws it (lava.glb)
def long_room(z, edge0, edge1, far, on, lava=False):
    """on: what its far door leads through, the name of the mesh that shuts it."""
    for s, mat in ((1, 'Dark'), (-1, 'Olive')):
        quad(mat, (s*SIDE, PIT, z), (s*SIDE, PIT, far), (s*SIDE, LID, far), (s*SIDE, LID, z), (-s, 0, 0), size=3.4 if lava else 7)
        quad('Dark', (s*3, UP, z), (s*SIDE, UP, z), (s*SIDE, LID, z), (s*3, LID, z), (0, 0, 1), size=6)
    quad('Dark', (-3, HIGH, z), (3, HIGH, z), (3, LID, z), (-3, LID, z), (0, 0, 1), size=6)
    quad('Dark', (-SIDE, LID, z), (SIDE, LID, z), (SIDE, LID, far), (-SIDE, LID, far), (0, -1, 0), size=9)
    if on:
        for s in (-1, 1):
            quad('Dark', (s*SIDE, UP, far), (s*2.78, UP, far), (s*1.26, UP+6.5, far), (s*SIDE, UP+6.5, far), (0, 0, -1), size=6)
        quad('Dark', (-SIDE, UP+6.5, far), (SIDE, UP+6.5, far), (SIDE, LID, far), (-SIDE, LID, far), (0, 0, -1), size=6)
        door(far, UP, -1, 3.2, 7.0, 'Gold', deep=-.3, leaves=False)
        poly(on, [(x, UP + y, far + .15) for x, y in LEAF], (0, 0, -1))
    else:
        quad('Dark', (-SIDE, UP, far), (SIDE, UP, far), (SIDE, LID, far), (-SIDE, LID, far), (0, 0, -1), size=6)
        door(far, UP, -1, 3.2, 7.0, 'Gold')
    for z0, z1, d in ((z, edge0, 1), (edge1, far, -1)):
        quad('Pad', (-SIDE, UP, z0), (SIDE, UP, z0), (SIDE, UP, z1), (-SIDE, UP, z1), (0, 1, 0), size=5)
        e = z1 if d > 0 else z0
        quad('Dark', (-SIDE, PIT, e), (SIDE, PIT, e), (SIDE, UP, e), (-SIDE, UP, e), (0, 0, d), size=3.4 if lava else 7)
    for s in (-1, 1):                       # the low wall, open in the middle
        a, b, t = edge0 - .5, edge0, UP + .9
        quad('Dark', (s*1.6, UP, a), (s*SIDE, UP, a), (s*SIDE, t, a), (s*1.6, t, a), (0, 0, -1), size=5)
        quad('Dark', (s*1.6, UP, b), (s*SIDE, UP, b), (s*SIDE, t, b), (s*1.6, t, b), (0, 0, 1), size=5)
        quad('Olive', (s*1.6, t, a), (s*SIDE, t, a), (s*SIDE, t, b), (s*1.6, t, b), (0, 1, 0), size=5)
        quad('Dark', (s*1.6, UP, a), (s*1.6, UP, b), (s*1.6, t, b), (s*1.6, t, a), (-s, 0, 0), size=5)
    if lava:                                # its light, for the bake, just under it
        for i in range(4):
            a, b = (edge0 + (edge1 - edge0) * k / 4 for k in (i, i + 1))
            poly('LavaLight', [(-SIDE, LAVA-.25, a), (SIDE, LAVA-.25, a), (SIDE, LAVA-.25, b), (-SIDE, LAVA-.25, b)], (0, 1, 0))
    for i in range(4) if not lava else ():  # brighter the further it goes
        a, b = (edge0 + (edge1 - edge0) * k / 4 for k in (i, i + 1))
        quad(f'Drop{i+1}', (-SIDE, PIT, a), (SIDE, PIT, a), (SIDE, PIT, b), (-SIDE, PIT, b), (0, 1, 0), size=8)
corridor(BACK, 70)
long_room(70, 75, 114, 120, 'Collision door2', lava=True)
corridor(120, 126)
long_room(126, 131, 157, 163, 'Collision door3')
corridor(163, 169, felt=True)           # drawn with the last room, which it belongs to
PADS = [(-6, 84), (5, 93), (-3, 103), (3.6, 144.6)]
LINE = [(0, 75), (2.5, 79.5), (-6, 84), (-1.5, 88), (5, 93), (7.5, 98), (-3, 103), (-6.5, 108), (1, 114)]
SHOOTS = [      # x, z, height of the top; the first room of these is two ways to the pad, then two on
    (.5, 132.9, 6.0), (-1.2, 134.7, 6.2), (-3.4, 135.8, 6.0), (-4.6, 138.0, 6.4), (-2.6, 139.5, 6.1), (-.6, 141.0, 6.3), (1.6, 142.2, 6.0),
    (3.0, 133.6, 5.9), (5.2, 135.0, 6.1), (6.9, 136.9, 6.3), (7.2, 139.4, 6.0), (5.2, 141.0, 6.2),
    (5.2, 147.2, 6.2), (6.6, 149.3, 6.5), (4.6, 150.8, 6.1), (2.3, 151.8, 6.3), (.2, 153.2, 6.0), (-1.8, 154.7, 6.2),
    (1.2, 146.6, 6.1), (-1.0, 147.9, 6.3), (-3.3, 148.9, 6.0), (-4.9, 150.9, 6.2), (-4.2, 153.3, 6.1)]
for x, z in PADS:
    poly('Pad', [(x-1.1, UP, z-1.1), (x+1.1, UP, z-1.1), (x+1.1, UP, z+1.1), (x-1.1, UP, z+1.1)], (0, 1, 0))
for x, z, y in SHOOTS:                                  # what holds him up; bamboo.glb is what is seen
    poly('Collision shoot', [(x-.5, y, z-.5), (x+.5, y, z-.5), (x+.5, y, z+.5), (x-.5, y, z+.5)], (0, 1, 0))
for (x0, z0), (x1, z1) in zip(LINE, LINE[1:]):          # wider than it looks, and past its bends
    k = .25 / math.hypot(x1-x0, z1-z0); dx, dz = (x1-x0)*k, (z1-z0)*k
    poly('Collision line', [(x0-dx-dz, UP, z0-dz+dx), (x1+dx-dz, UP, z1+dz+dx), (x1+dx+dz, UP, z1+dz-dx), (x0-dx+dz, UP, z0-dz-dx)], (0, 1, 0))
door(FRONT, 0, 1, 5.0, 9.5, 'Trim')
for x in (-7.4, 7.4):                                   # and pillars beside the far one
    quad('Ribs', (x-1.2, UP, BACK-1.4), (x+1.2, UP, BACK-1.4), (x+1.2, TOP, BACK-.6), (x-1.2, TOP, BACK-.6), (0, 0, -1))
    for e in (-1.2, 1.2):
        poly('Ribs', [(x+e, UP, BACK-1.4), (x+e, UP, BACK), (x+e, TOP, BACK), (x+e, TOP, BACK-.6)], (e, 0, 0))

# ---- Ceiling and its beams
quad('Ceiling', (-WALL_X, TOP, FRONT), (WALL_X, TOP, FRONT), (WALL_X, TOP, BACK), (-WALL_X, TOP, BACK), (0, -1, 0), 6.0)
for z in PIERS:
    lo = TOP - 1.2
    quad('Ribs', (-WALL_X, lo, z-.9), (WALL_X, lo, z-.9), (WALL_X, lo, z+.9), (-WALL_X, lo, z+.9), (0, -1, 0), 6.0)
    for e in (-.9, .9):
        quad('Ribs', (-WALL_X, lo, z+e), (WALL_X, lo, z+e), (WALL_X, TOP, z+e), (-WALL_X, TOP, z+e), (0, 0, e), 6.0)

def prism(mat, x, z, r0, y0, r1, y1, sides=8, size=3.2):
    for i in range(sides):
        a, b = [2 * math.pi * (i + k + .5) / sides for k in (0, 1)]
        at = lambda t, r, y: (x + r * math.cos(t), y, z + r * math.sin(t))
        quad(mat, at(a, r0, y0), at(b, r0, y0), at(b, r1, y1), at(a, r1, y1),
             (math.cos((a+b)/2), (r0-r1)/abs(y1-y0+1e-6), math.sin((a+b)/2)), size)

# ---- Two pillars short of the stairs, holding up a beam
for x in (-10.6, 10.6):
    z, lo = PIERS[2], TOP - 1.2
    prism('Trim', x, z, 1.5, 0, 1.5, .5);  prism('Trim', x, z, 1.5, .5, 1.1, .9)
    prism('Flute', x, z, 1.1, .9, .9, lo - 1.4)
    prism('Trim', x, z, .9, lo - 1.4, 1.5, lo - .5);  prism('Trim', x, z, 1.5, lo - .5, 1.5, lo)

# ---- Lamps along the ledges and on the pillars; main.c puts a glow on each
LAMPS = [(s*12.45, 3.5, z) for s in (1, -1) for z in (1.5, 11.0, 20.5)] + [(s*9.25, 4.2, 24.0) for s in (1, -1)]
for x, y, z in LAMPS:
    prism('Gold', x, z, .05, y-.5, .30, y-.1, 6);  prism('Gold', x, z, .30, y-.1, .34, y, 6)
    prism('Lantern', x, z, .20, y-.05, .26, y+.22, 5);  prism('Lantern', x, z, .26, y+.22, 0, y+.75, 5)
    w = 13.0 if abs(x) > 10 else 9.8                    # its arm, back to the wall
    a, b = sorted((x, math.copysign(w, x)))
    for q, f in (([(a, y-.32, z-.06), (b, y-.32, z-.06), (b, y-.2, z-.06), (a, y-.2, z-.06)], (0, 0, -1)),
                 ([(a, y-.32, z+.06), (b, y-.32, z+.06), (b, y-.2, z+.06), (a, y-.2, z+.06)], (0, 0, 1)),
                 ([(a, y-.2, z-.06), (b, y-.2, z-.06), (b, y-.2, z+.06), (a, y-.2, z+.06)], (0, 1, 0))): poly('Gold', q, f)
with open(os.path.join(HERE, 'hall.h'), 'w') as f:
    f.write('/* Made by entrance.py: the hall\'s lamps. Do not edit */\nstatic const float LAMPS[][3] = {\n')
    f.write(''.join(f'    {{ {x:.2f}f, {y + .25:.2f}f, {z:.2f}f }},\n' for x, y, z in LAMPS) + '};\n')

# ---- Banners, between the lamps and high on the walls between the piers
def banner(mat, s, x, z, top, wide, high, lean=0):
    """On the wall at s*x, facing in: a rod, and cloth off it with a forked end."""
    cut = wide * .35 / high                             # the fork, for the height
    side = lambda u: z + (u - .5) * wide * s            # so that it is wound to face in
    out = lambda u, v: s * (x - .12 - .10 * math.sin(u * math.pi * 2) ** 2 - .12 * v + lean * v)
    def put(uvs):
        given[len(faces)] = [(u, 1 - v) for u, v in uvs]
        poly(mat, [(out(u, v), top - v * high, side(u)) for u, v in uvs], (-s, 0, 0))
    us = (0, .25, .5, .75, 1); end = lambda u: 1 - cut * (1 - abs(2 * u - 1))
    for a, b in zip(us, us[1:]):
        for v0, v1 in ((0, .3), (.3, .6)): put([(a, v1), (b, v1), (b, v0), (a, v0)])
        put([(a, end(a)), (b, end(b)), (b, .6), (a, .6)])
    a, b, w = s*(x - .30), s*(x - .02), wide * .56      # the rod
    quad('Gold', (a, top-.02, z-w), (a, top-.02, z+w), (a, top+.14, z+w), (a, top+.14, z-w), (-s, 0, 0))
    quad('Gold', (a, top+.14, z-w), (a, top+.14, z+w), (b, top+.14, z+w), (b, top+.14, z-w), (0, 1, 0))
    for e in (-w, w): poly('Gold', [(a, top-.02, z+e), (b, top-.02, z+e), (b, top+.14, z+e), (a, top+.14, z+e)], (0, 0, e))
for s, colours in ((1, 'ROGB'), (-1, 'BGOR')):
    for z, c in zip((-3.2, 6.2, 15.7, 29.0), colours): banner('Banner' + c, s, FLOOR_X, z, 5.3, 1.9, 3.7)
for s, z, c in ((1, 3.0, 'V'), (1, 17.0, 'B'), (-1, 3.0, 'R'), (-1, 17.0, 'O'), (-1, 36.0, 'V'), (1, 53.8, 'R'), (-1, 53.8, 'B')):
    banner('Banner' + c, s, WALL_X, z, 18.6, 4.2, 9.0)

plant0 = len(verts)
# ---- Planter in the recess, and the plants
rim = [(-2.9, 24.4), (-3.6, 23.2), (-3.6, 22.0), (-1.9, 20.7), (1.9, 20.7), (3.6, 22.0), (3.6, 23.2), (2.9, 24.4)]
inr = [(-2.62, 24.4), (-3.34, 23.13), (-3.34, 22.13), (-1.81, 20.96), (1.81, 20.96), (3.34, 22.13), (3.34, 23.13), (2.62, 24.4)]
for i in range(len(rim) - 1):
    (ax, az), (bx, bz), (cx, cz), (dx, dz) = rim[i], rim[i+1], inr[i+1], inr[i]
    away = V(((ax+bx)/2, 0, (az+bz)/2 - 22.6))
    quad('Wall', (ax, 0, az), (bx, 0, bz), (bx, .8, bz), (ax, .8, az), away)
    poly('Trim', [(ax, .8, az), (bx, .8, bz), (cx, .8, cz), (dx, .8, dz)], (0, 1, 0))
    poly('Wall', [(dx, .8, dz), (cx, .8, cz), (cx, .4, cz), (dx, .4, dz)], -away)
poly('Pond', [(x, .4, z) for x, z in inr], (0, 1, 0))        # under the water, which is water.py's
prism('Trim', 0, 22.6, .52, .4, .38, .85, size=9)       # the plinth, under the sculpture
poly('Trim', [(.38*math.cos(math.pi*(i+.5)/4), .85, 22.6 + .38*math.sin(math.pi*(i+.5)/4)) for i in range(8)], (0, 1, 0))

plants = len(faces)
for x, z, lean, high in ((-2.3, 23.1, -.35, 1.3), (-1.8, 23.6, .1, 1.6), (-2.6, 23.5, -.1, 1.45), (-2.8, 22.3, -.3, .8),
                         (2.2, 23.4, .3, 1.1), (1.7, 23.7, -.1, 1.3), (2.7, 22.9, .2, 1.4), (2.6, 22.1, .3, .7),
                         (-1.2, 21.5, -.3, .6), (1.3, 21.5, .35, .55)):
    poly('Leaf', [(x-.09, .4, z), (x+.09, .4, z), (x+lean+.07, .6+high*.6, z-.08), (x+lean*1.5, .6+high, z-.2)], (0, 1, -1))      # drawn from both sides anyway
for x, z, r, turn in ((-.95, 22.3, .30, .4), (-1.5, 22.75, .22, 2.0), (1.15, 23.2, .32, 3.6), (1.75, 22.5, .24, 5.2), (.75, 21.4, .26, 1.2), (-2.3, 21.75, .28, 4.4)):
    e = [(x + r*math.cos(turn + .35 + k*(2*math.pi-.7)/8), .735, z + r*math.sin(turn + .35 + k*(2*math.pi-.7)/8)) for k in range(9)]
    poly('Leaf', [(x, .735, z)] + e, (0, 1, 0))         # lily pads, a notch in each
    if r > .27:                                         # and a flower on the big ones
        for ring, n, out, up in (('Petal', 7, .17, .07), ('Petal2', 5, .10, .13)):
            for k in range(n):
                a = 2 * math.pi * k / n; c, s = math.cos(a), math.sin(a); w = out * .42
                poly(ring, [(x, .745, z), (x + c*out*.6 - s*w, .745 + up*.6, z + s*out*.6 + c*w), (x + c*out, .745 + up, z + s*out), (x + c*out*.6 + s*w, .745 + up*.6, z + s*out*.6 - c*w)], (0, 1, 0))

# Drawn at half size against z 24.4: doubled, and stood in the recess (Blender axes)
for i in range(plant0, len(verts)):
    x, y, z = verts[i]
    verts[i] = (x * 2.0, (y + 24.4) * 2.0 - RECESS, z * 2.0)

# ---- The sculpture, about its own middle: a band with one half twist in it, so
# it has only one side and one edge, and a flame hung in the loop
sculpture = len(faces)
PAINT = ('Red', 'Orange', 'Yellow', 'Green', 'Blue', 'Violet')
RING, WIDE, THICK, CUTS = 1.65, .48, .09, 42
def ring(i):
    t = 2 * math.pi * i / CUTS
    out = V((math.cos(t), math.sin(t), 0))
    w = V((0, 0, 1)) * math.cos(t / 2) + out * math.sin(t / 2)      # across the band
    n = out * math.cos(t / 2) - V((0, 0, 1)) * math.sin(t / 2)      # and through it
    return out * RING, w, n
for i in range(CUTS):
    (c0, w0, n0), (c1, w1, n1) = ring(i), ring(i + 1)
    corner = lambda c, w, n, a, b: c + w * (a * WIDE) + n * (b * THICK)
    for b in (-1, 1):
        for a0, a1, mat in ((-1, -.78, 'Gold'), (-.78, .78, PAINT[i * len(PAINT) // CUTS]), (.78, 1, 'Gold')):
            q = [corner(c0, w0, n0, a0, b), corner(c1, w1, n1, a0, b), corner(c1, w1, n1, a1, b), corner(c0, w0, n0, a1, b)]
            poly(mat, q[:3], (n0 + n1) * b); poly(mat, [q[0], q[2], q[3]], (n0 + n1) * b)
        q = [corner(c0, w0, n0, b, -1), corner(c1, w1, n1, b, -1), corner(c1, w1, n1, b, 1), corner(c0, w0, n0, b, 1)]
        poly('Gold', q[:3], (w0 + w1) * b); poly('Gold', [q[0], q[2], q[3]], (w0 + w1) * b)
crystal = len(faces)                    # apart, so that it can turn and glow by itself
FLAME = [(0, -.62), (.26, -.34), (.30, -.10), (.14, .34), (0, .80)]     # radius, height; it twists as it climbs
for k, ((r0, y0), (r1, y1)) in enumerate(zip(FLAME, FLAME[1:])):
    for i in range(6):
        at = lambda j, r, y, up: V((r*math.cos(math.pi*j/3 + up*.45), y, r*math.sin(math.pi*j/3 + up*.45)))
        a, b, c, d = at(i, r0, y0, k), at(i+1, r0, y0, k), at(i+1, r1, y1, k+1), at(i, r1, y1, k+1)
        away = a + b + c + d; away.y = 0
        hot = ('Flame', 'Ember', 'Spark')[(i + k) % 3]
        poly(hot, [a, b, c], away); poly(hot, [a, c, d], away)

# ---- The door, its foot at the middle of the floor, and the switch for it, its
# back to the wall: a plate and a stud to hit
doors = len(faces)
for s in (-1, 1):
    quad('Door', (0, 0, 0), (s*2.37, 0, 0), (s*1.03, 6.09, 0), (0, 6.09, 0), (0, 0, -1), size=2)
    quad('Trim', (s*.03, 0, -.02), (s*.14, 0, -.02), (s*.14, 6.0, -.02), (s*.03, 6.0, -.02), (0, 0, -1), size=9)
switch = len(faces)
def stud(mat, r, z0, z1, n=8, tip=.8):
    at = lambda i, k, z: (k*math.cos(2*math.pi*(i+.5)/n), k*math.sin(2*math.pi*(i+.5)/n), z)
    for i in range(n):
        poly(mat, [at(i, r, z0), at(i+1, r, z0), at(i+1, r*tip, z1), at(i, r*tip, z1)], at(i+.5, 1, 0))
    poly(mat, [at(i, r*tip, z1) for i in range(n)], (0, 0, -1))
stud('Gold', .42, 0, -.07, tip=.9)
stud('Flame', .24, -.07, -.24, tip=.7)

# ---- The bamboo: the ones to stand on, and short ones between, only to be seen
bamboo = len(faces)
def shoot(x, z, top, r, rings):
    n, lean = 6, .15 * math.sin(x * 7 + z * 3)
    at = lambda i, y, k: (x + lean*(top-y)/8 + r*k*math.cos(math.pi*i/3), y, z + r*k*math.sin(math.pi*i/3))
    out = lambda i: (math.cos(math.pi*(i+.5)/3), 0, math.sin(math.pi*(i+.5)/3))
    for i in range(n):
        poly('Bamboo', [at(i, PIT, 1), at(i+1, PIT, 1), at(i+1, top, 1), at(i, top, 1)], out(i))
        for y in rings:
            poly('Knuckle', [at(i, top-y-.1, 1.12), at(i+1, top-y-.1, 1.12), at(i+1, top-y, 1.12), at(i, top-y, 1.12)], out(i))
    poly('Cut', [at(i, top, 1) for i in range(n)], (0, 1, 0))
for x, z, y in SHOOTS: shoot(x, z, y, .28, (.5, 2.0, 3.8))
for k in range(24):
    x, z = (k * 7.3) % 20 - 10, 132 + (k * 10.7) % 24
    if all(math.hypot(x - a, z - b) > .9 for a, b, _ in SHOOTS): shoot(x, z, .5 + (k * 1.9) % 3.2, .16, (.4,))

# ---- The last room: sky all round, grass, and a lap of the walls to do on
# towers of blocks, HIGH up. Round it goes: START, the corners, REWARD.
arena = len(faces)
def box(mat, x0, y0, z0, x1, y1, z1, top=None, under=True):
    p = lambda i, j, k: ((x0, x1)[i], (y0, y1)[j], (z0, z1)[k])
    poly(top or mat, [p(0,1,0), p(1,1,0), p(1,1,1), p(0,1,1)], (0, 1, 0))
    if under: poly(mat, [p(0,0,0), p(1,0,0), p(1,0,1), p(0,0,1)], (0, -1, 0))
    for k, d in ((0, -1), (1, 1)):
        poly(mat, [p(0,0,k), p(1,0,k), p(1,1,k), p(0,1,k)], (0, 0, d))
        poly(mat, [p(k,0,0), p(k,0,1), p(k,1,1), p(k,1,0)], (d, 0, 0))
def tower(mat, x, z, half, top, n=3, foot=UP):
    for i in range(n):
        g = lambda k: foot + (top - foot) * k / n
        box(mat, x-half, g(i), z-half, x+half, g(i+1), z+half, under=False)

A0, A1, AX, AMID = 169.0, 217.0, 24.0, 193.0    # the room: z, z, half its width, its middle
ATOP, RIM, H = UP + 26, 22.0, UP + 7.5          # its height; how far out the lap is, and how high
corridor(163, A0)
poly('Collision room', [(x, UP + y, 163.15) for x, y in LEAF], (0, 0, -1))      # shut for good behind him
for (ax, ay), (bx, by) in zip([LEAF[1], LEAF[2], LEAF[3], LEAF[0]], [LEAF[2], LEAF[3], LEAF[0], LEAF[1]]):
    poly('Trim', [(ax, UP+ay, 163.1), (bx, UP+by, 163.1), (bx, UP+by, 163.3), (ax, UP+ay, 163.3)], (-(ax+bx), 3-(ay+by)/2, 0))
# The grass, round the hole that the slide starts in (tunnel.py)
HX, HZ, HH = -6.0, 178.0, 3.22
for x0, x1, z0, z1 in ((-AX, HX-HH, A0, A1), (HX+HH, AX, A0, A1), (HX-HH, HX+HH, A0, HZ-HH), (HX-HH, HX+HH, HZ+HH, A1)):
    quad('Lawn', (x0, UP, z0), (x1, UP, z0), (x1, UP, z1), (x0, UP, z1), (0, 1, 0), size=8)
quad('Sky', (-AX, ATOP, A0), (AX, ATOP, A0), (AX, ATOP, A1), (-AX, ATOP, A1), (0, -1, 0), size=16)
quad('Sky', (-AX, UP, A1), (AX, UP, A1), (AX, ATOP, A1), (-AX, ATOP, A1), (0, 0, -1), size=16)
for s in (-1, 1):
    quad('Sky', (s*AX, UP, A0), (s*AX, UP, A1), (s*AX, ATOP, A1), (s*AX, ATOP, A0), (-s, 0, 0), size=16)
    quad('Sky', (s*3, UP, A0), (s*AX, UP, A0), (s*AX, ATOP, A0), (s*3, ATOP, A0), (0, 0, 1), size=16)
quad('Sky', (-3, HIGH, A0), (3, HIGH, A0), (3, ATOP, A0), (-3, ATOP, A0), (0, 0, 1), size=16)

def ramp(x0, y0, x1, y1, z, half=1.0, planks=7):
    for i in range(planks):
        a, b = [(x0 + (x1-x0)*k/planks, y0 + (y1-y0)*k/planks) for k in (i, i+1)]
        poly('BlockY', [(a[0], a[1], z-half), (b[0], b[1], z-half), (b[0], b[1], z+half), (a[0], a[1], z+half)], (0, 1, 0))
        poly('BlockY', [(a[0], a[1]-.25, z-half), (b[0], b[1]-.25, z-half), (b[0], b[1]-.25, z+half), (a[0], a[1]-.25, z+half)], (0, -1, 0))
        for s in (-1, 1):
            poly('BlockN', [(a[0], a[1], z+s*half), (b[0], b[1], z+s*half), (b[0], b[1]-.25, z+s*half), (a[0], a[1]-.25, z+s*half)], (0, 0, s))
TURN = UP + 3.75
ramp(3, UP, 15, TURN, 181); ramp(15, TURN, 6, H, 177.4)
box('BlockY', 15, TURN-.3, 176.4, 17.4, TURN, 182, top='BlockY')
tower('BlockN', 16.2, 179.2, .5, TURN-.3, 2)
START, REWARD, WALL = (4.6, 171.2), (-1.7, 171.2), 1.6
box('BlockY', 3.2, H-.4, 169.6, 6, H, 174.0); box('BlockY', 3.2, H-.4, 174.0, 6, H, 178.4)
tower('BlockN', 5.4, 177.8, .4, H-.4, 3)
box('BlockP', REWARD[0]-1.4, H-.4, 169.6, REWARD[0]+1.4, H, 172.6)
poly('Collision room', [(WALL, H-2, A0), (WALL, H-2, 184), (WALL, ATOP, 184), (WALL, ATOP, A0)], (1, 0, 0))

# The lap. Each side: its towers between two corners, evenly, and what goes on there:
#   . a tower   C one with a column that comes down on it   L a lift in place of one
#   and in the gap before it   - nothing   ^ a pillar that comes up
movers, stands = [], []
def side(a, b, what, ups):
    a, b = V((a[0], 0, a[1])), V((b[0], 0, b[1]))
    n = len(what); way = (b - a).normalized(); gap = ((b - a).length - n * 2.4) / (n + 1)
    for i in range(n + 1):
        at = a + way * (gap * (i + .5) + 2.4 * i)
        if i < len(ups) and ups[i] == '^': movers.append((at.x, H, at.z, .55, 'RISES', (len(movers) * .37) % 1))
        if i == n: break
        at = a + way * (gap * (i + 1) + 2.4 * i + 1.2)
        y = H + (0, .35, -.2, .15)[i % 4] if what[i] != 'L' else H
        stands.append((at.x, y, at.z))
        if what[i] == 'L': movers.append((at.x, y, at.z, 1.2, 'LIFT', (len(movers) * .37) % 1))
        else: tower('BlockG', at.x, at.z, 1.2, y)
        if what[i] == 'C': movers.append((at.x, y, at.z, 1.0, 'FALLS', (len(movers) * .37) % 1))
E, W, N0, S0, half = RIM, -RIM, A1 - 2, A0 + 2, 1.8
CORNERS = [(E, S0), (E, N0), (W, N0), (W, S0)]
side((6, S0), (E-half, S0), '..', '-^')
side((E, S0+half), (E, N0-half), '.C.L.C.', '--^-----')
side((E-half, N0), (W+half, N0), 'C.L..C.', '----^---')
side((W, N0-half), (W, S0+half), '.CC.L..', '------^-')
side((W+half, S0), (REWARD[0]-1.4, S0), 'CLC', '')
for x, z in CORNERS:
    tower('BlockR', x, z, half, H)
# ---- To look at: lawns to run on, block trees, a stack of steps, clouds
for x0, z0, x1, z1, y in ((-14, 184, -2, 206, 1.0), (4, 188, 13, 208, .7)):
    box('Lawn', x0, UP, z0, x1, UP+y, z1, top='Grass', under=False)
def tree(x, y, z, mat, up=1, high=2.2):
    lo, hi = sorted((y, y + up*high))
    box('BlockN', x-.35, lo, z-.35, x+.35, hi, z+.35, under=up < 0)
    c, r, w = y + up*(high+.5), 1.15, .45
    for a, b, d in ((r, w, w), (w, r, w), (w, w, r)): box(mat, x-a, c-b, z-d, x+a, c+b, z+d)
for x, z, y in ((-11, 188, 1.0), (-5, 191, 1.0), (-11, 197, 1.0), (-5, 203, 1.0), (6.5, 191, .7), (10.5, 198, .7), (6.5, 205, .7)):
    tree(x, UP+y, z, 'BlockT')
for x, z in ((-9, 211), (0, 187), (15, 203), (-17, 180)): tree(x, ATOP, z, 'BlockR', -1, 4)     # hanging down
for i in range(5): box('BlockG', 14+i*.9, UP+i*1.1, 184.5+i*.4, 19-i*.2, UP+(i+1)*1.1, 188-i*.4, under=False)
for x, y, z, w, d in ((-12, 17, 186, 3, 1.4), (8, 19, 200, 3.6, 1.5), (-6, 21, 208, 2.6, 1.2), (12, 16.5, 192, 2.2, 1.2)):
    box('BlockW', x-w, UP+y-8, z-d, x+w, UP+y-7, z+d)

with open(os.path.join(HERE, 'arena.h'), 'w') as f:
    f.write('/* Made by entrance.py: the last room. Do not edit */\n')
    f.write(f'#define ARENA_LAP_Y {H:.2f}f\n#define ARENA_WALL_X {WALL:.2f}f\n#define ARENA_WALL_END 184.0f\n#define ARENA_CORNER_HALF {half:.2f}f\n')
    f.write('static const float arena_start[2] = { %.2ff, %.2ff }, arena_reward[2] = { %.2ff, %.2ff };\n' % (START + REWARD))
    f.write('static const float arena_corners[4][2] = { ' + ', '.join('{ %.2ff, %.2ff }' % c for c in CORNERS) + ' };\n')
    f.write('/* x, height of the top it goes with, z, half its width, what it does, where in its round it starts */\n')
    f.write('static const Mover movers[] = {\n' + ''.join('    { %.2ff, %.2ff, %.2ff, %.2ff, %s, %.2ff },\n' % m for m in movers) + '};\n')
print('entrance: stands', [tuple(round(c, 2) for c in s) for s in stands])

# Where the slide lets him out: the hole is at (0, UP+7, 0). main.c puts it at the slide's end
landing = len(faces)
LX, LZ, LT, LH = 9.0, 38.0, UP + 14, 2.9
quad('Pad', (-3, UP, 0), (3, UP, 0), (3, UP, LZ), (-3, UP, LZ), (0, 1, 0), size=5)
quad('Dark', (-LX, LT, 0), (LX, LT, 0), (LX, LT, LZ), (-LX, LT, LZ), (0, -1, 0), size=6)
for s in (-1, 1): quad('Dark', (s*LX, UP, LZ), (s*2.78, UP, LZ), (s*1.26, UP+6.5, LZ), (s*LX, UP+6.5, LZ), (0, 0, -1), size=6)
quad('Dark', (-LX, UP+6.5, LZ), (LX, UP+6.5, LZ), (LX, LT, LZ), (-LX, LT, LZ), (0, 0, -1), size=6)
for s in (-1, 1):
    quad('Dark', (s*3, UP, 0), (s*LX, UP, 0), (s*LX, UP, LZ), (s*3, UP, LZ), (0, 1, 0), size=6)
    quad('Olive', (s*LX, UP, 0), (s*LX, UP, LZ), (s*LX, LT, LZ), (s*LX, LT, 0), (-s, 0, 0), size=6)
    quad('Dark', (s*LH, UP, 0), (s*LX, UP, 0), (s*LX, LT, 0), (s*LH, LT, 0), (0, 0, 1), size=6)
for y0, y1 in ((UP, UP+7-LH), (UP+7+LH, LT)):
    quad('Dark', (-LH, y0, 0), (LH, y0, 0), (LH, y1, 0), (-LH, y1, 0), (0, 0, 1), size=6)
for i in range(4):                      # the lamps
    z = 5 + i * 9
    poly('Lamp', [(-5, LT-.1, z), (5, LT-.1, z), (5, LT-.1, z+1.5), (-5, LT-.1, z+1.5)], (0, -1, 0))
door(LZ, UP, -1, 3.2, 7.0, 'Gold', deep=-.3, leaves=False)
corridor(LZ, 44)
# ---- The toy box: a room of ledges over a drop. What stands in it, and where, is toybox.h's
TX, T0, T1, TL = 9.0, 44.0, 122.0, UP + 13
for s in (-1, 1):
    quad('Night', (s*TX, PIT, T0), (s*TX, PIT, T1), (s*TX, TL, T1), (s*TX, TL, T0), (-s, 0, 0), size=5)
    quad('Night', (s*3, UP, T0), (s*TX, UP, T0), (s*TX, TL, T0), (s*3, TL, T0), (0, 0, 1), size=5)
quad('Night', (-3, HIGH, T0), (3, HIGH, T0), (3, TL, T0), (-3, TL, T0), (0, 0, 1), size=5)
for s in (-1, 1): quad('Night', (s*TX, UP, T1), (s*2.78, UP, T1), (s*1.26, UP+6.5, T1), (s*TX, UP+6.5, T1), (0, 0, -1), size=5)
quad('Night', (-TX, UP+6.5, T1), (TX, UP+6.5, T1), (TX, TL, T1), (-TX, TL, T1), (0, 0, -1), size=5)
door(T1, UP, -1, 3.2, 7.0, 'Gold', deep=-.3, leaves=False)
corridor(T1, 130)
# ---- The crypt, past the star: where the angels are. crypt.h knows its size, its pillars and windows
CX, C0, C1, CL = 15.0, 130.0, 214.0, UP + 9
for s in (-1, 1):
    quad('DropT', (s*CX, UP, C0), (s*CX, UP, C1), (s*CX, CL, C1), (s*CX, CL, C0), (-s, 0, 0), size=4)
    quad('DropT', (s*3, UP, C0), (s*CX, UP, C0), (s*CX, CL, C0), (s*3, CL, C0), (0, 0, 1), size=4)
quad('DropT', (-3, HIGH, C0), (3, HIGH, C0), (3, CL, C0), (-3, CL, C0), (0, 0, 1), size=4)
quad('DropT', (-CX, UP, C1), (CX, UP, C1), (CX, CL, C1), (-CX, CL, C1), (0, 0, -1), size=4)
quad('DropT', (-CX, CL, C0), (CX, CL, C0), (CX, CL, C1), (-CX, CL, C1), (0, -1, 0), size=5)
quad('DropF', (-CX, UP, C0), (CX, UP, C0), (CX, UP, C1), (-CX, UP, C1), (0, 1, 0), size=3)
for z in range(139, 210, 14):               # moonlight, through pointed windows with a bar up the middle
    for s in (-1, 1):
        x = s * (CX - .06)
        poly('Moon', [(x, UP+3, z-.9), (x, UP+3, z+.9), (x, UP+6, z+.9), (x, UP+7.6, z), (x, UP+6, z-.9)], (-s, 0, 0))
        x = s * (CX - .1)
        for a, b, y0, y1 in ((z-.06, z+.06, UP+3, UP+7.5), (z-.9, z+.9, UP+4.4, UP+4.52), (z-.9, z+.9, UP+5.8, UP+5.92)):
            poly('Lead', [(x, y0, a), (x, y0, b), (x, y1, b), (x, y1, a)], (-s, 0, 0))
for x in (-8, 8):
    for z in range(146, 203, 14):
        prism('DropT', x, z, 1.0, UP, .9, UP+.5, 8, 2);  prism('DropT', x, z, .6, UP+.5, .5, CL-1, 8, 2);  prism('DropT', x, z, .5, CL-1, 1.2, CL, 8, 2)
quad('Night', (-TX, TL, T0), (TX, TL, T0), (TX, TL, T1), (-TX, TL, T1), (0, -1, 0), size=6)
quad('Night', (-TX, PIT, T0), (TX, PIT, T0), (TX, PIT, T1), (-TX, PIT, T1), (0, 1, 0), size=8)
for z0, z1 in ((T0, 54), (62, 89), (111.2, T1)):
    quad('Toy', (-TX, UP, z0), (TX, UP, z0), (TX, UP, z1), (-TX, UP, z1), (0, 1, 0), size=3)
    for e, d in ((z0, -1), (z1, 1)):
        if e not in (T0, T1): quad('BlockT', (-TX, PIT, e), (TX, PIT, e), (TX, UP, e), (-TX, UP, e), (0, 0, d), size=2.6)
# The wall between, of blocks, with a way through it that toybox.h bricks up
hue = ('BlockP', 'BlockR', 'BlockY', 'BlockG')
for i in range(8):
    for j in range(6):
        x0, y0 = -9.6 + i * 2.4, UP + (j * 2.1 if j < 2 else 4.2 + (j - 2) * 2.2); y1 = y0 + (2.1 if j < 2 else 2.2)
        if i in (3, 4) and j < 2: continue
        for z, d in ((80, -1), (81, 1)): poly(hue[(i * 3 + j) % 4], [(x0, y0, z), (x0+2.4, y0, z), (x0+2.4, y1, z), (x0, y1, z)], (0, 0, d))
for s in (-1, 1): quad('BlockY', (s*2.4, UP, 80), (s*2.4, UP, 81), (s*2.4, UP+4.2, 81), (s*2.4, UP+4.2, 80), (-s, 0, 0), size=2.1)
quad('BlockY', (-2.4, UP+4.2, 80), (2.4, UP+4.2, 80), (2.4, UP+4.2, 81), (-2.4, UP+4.2, 81), (0, -1, 0), size=2.4)
for x, z in ((0, 92.2), (1.0, 99.4), (-.8, 106.6)):      # what the planks turn on
    for e in (-2.8, 2.8): prism('Gold', x, z+e, .16, PIT, .16, UP-.05, 6, 9)
for x, z, w, c in ((-7.4, 47, 1.1, 'BlockR'), (-7.6, 49.6, .8, 'BlockY'), (7.3, 46.8, 1.2, 'BlockG'), (7.6, 86.6, .9, 'BlockP'), (-7.4, 86.4, 1.1, 'BlockG'), (-7.3, 119.5, 1.2, 'BlockR'), (7.3, 119.4, 1.2, 'BlockP')):
    box(c, x-w, UP, z-w, x+w, UP+2*w, z+w)
    if w > 1: box('BlockY' if c != 'BlockY' else 'BlockP', x-w*.6, UP+2*w, z-w*.6, x+w*.6, UP+3.2*w, z+w*.6)
for i in range(8):
    z = T0 + 4 + i * 10
    poly('Lamp', [(-5, TL-.1, z), (5, TL-.1, z), (5, TL-.1, z+2), (-5, TL-.1, z+2)], (0, -1, 0))

block = len(faces)
box('BlockW', -.5, -.5, -.5, .5, .5, .5)
star = len(faces)
P = [(r*math.sin(math.pi*i/5), r*math.cos(math.pi*i/5)) for i in range(10) for r in ((.62, .28)[i % 2],)]
for s in (-1, 1):
    for i in range(10):
        a, b = P[i], P[(i+1) % 10]
        poly('Star', [(0, 0, s*.2), (a[0], a[1], s*.05), (b[0], b[1], s*.05)], (0, 0, s))
for i in range(10):
    a, b = P[i], P[(i+1) % 10]
    poly('Gold', [(a[0], a[1], -.05), (b[0], b[1], -.05), (b[0], b[1], .05), (a[0], a[1], .05)], (a[0]+b[0], a[1]+b[1], 0))

# ---- What main.c moves in the toy box: the domino, about its middle; and a ball a metre
# in radius of polished metal
domino = len(faces)
for d in (-1, 1):
    poly('Domino', [(-1.2, -5, d*.15), (1.2, -5, d*.15), (1.2, 5, d*.15), (-1.2, 5, d*.15)], (0, 0, d))
    poly('Cut', [(d*1.2, -5, -.15), (d*1.2, -5, .15), (d*1.2, 5, .15), (d*1.2, 5, -.15)], (d, 0, 0))
    poly('Cut', [(-1.2, d*5, -.15), (1.2, d*5, -.15), (1.2, d*5, .15), (-1.2, d*5, .15)], (0, d, 0))
def sphere(n, m, mat):
    at = lambda i, j: V((math.sin(math.pi*j/m) * math.cos(2*math.pi*i/n), math.cos(math.pi*j/m), math.sin(math.pi*j/m) * math.sin(2*math.pi*i/n)))
    for i in range(n):
        for j in range(m):
            p = [at(i, j), at(i+1, j), at(i+1, j+1), at(i, j+1)]
            p = p[1:] if j == 0 else p[:3] if j == m - 1 else p
            poly(mat(i, j), p, sum(p, V()))
wreck = len(faces)
sphere(16, 10, lambda i, j: 'Chrome')

# ---- What is in the real angel: bones, stood as angel.glb is, so they fit inside it
bones = len(faces)
def limb(p, q, a, b, n=5):              # from p to q, a wide there and b here
    p, q = V(p), V(q); d = (q - p).normalized()
    u = d.cross(V((0, 0, 1)) if abs(d.z) < .8 else V((1, 0, 0))).normalized(); w = d.cross(u)
    at = lambda c, r, i: c + (u * math.cos(2*math.pi*i/n) + w * math.sin(2*math.pi*i/n)) * r
    for i in range(n):
        poly(('Bone', 'Bone2')[i % 2], [at(p, a, i), at(p, a, i+1), at(q, b, i+1), at(q, b, i)], at(V(), 1, i+.5))
MX = .10                                # its middle
def ball(c, r, mat, n=8, m=5):
    at = lambda i, j: V((c[0] + r[0]*math.sin(math.pi*j/m)*math.cos(2*math.pi*i/n), c[1] + r[1]*math.cos(math.pi*j/m), c[2] + r[2]*math.sin(math.pi*j/m)*math.sin(2*math.pi*i/n)))
    for i in range(n):
        for j in range(m):
            p = [at(i, j), at(i+1, j), at(i+1, j+1), at(i, j+1)]
            p = p[1:] if j == 0 else p[:3] if j == m-1 else p
            poly(mat[(i + j) % len(mat)], p, sum(p, V()) / len(p) - V(c))
ball((MX, 2.06, -.03), (.115, .13, .13), ('Bone', 'Bone', 'Bone2'))
box('Bone2', MX-.055, 1.90, .0, MX+.055, 1.95, .085)
for s in (-1, 1):
    poly('Socket', [(MX+s*.02, 2.01, .108), (MX+s*.085, 2.01, .100), (MX+s*.085, 2.085, .100), (MX+s*.02, 2.075, .108)], (0, 0, 1))
    hip, knee, foot = (MX+s*.09, 1.10, -.02), (MX+s*.10, .60, .04), (MX+s*.10, .08, -.02)
    limb(hip, knee, .040, .030); limb(knee, foot, .034, .024); limb(foot, (foot[0]+s*.02, .04, .16), .035, .02)
    sh, el, wr = (MX+s*.16, 1.69, -.06), (MX-.015+s*.155, 1.555, .15), (MX-.02+s*.066, 1.86, .125)
    limb((MX, 1.74, .0), sh, .022, .026); limb(sh, el, .026, .018); limb(el, wr, .018, .013)
    for k in range(3): limb(wr, (MX+s*(.055+.018*k), 2.0, .135), .008, .005, 3)
    limb((MX, 1.16, -.04), (MX+s*.13, 1.20, -.02), .05, .055); limb((MX+s*.13, 1.20, -.02), hip, .055, .035)
    for k in range(5):                  # ribs: round from the back, open at the front
        y, w = 1.66 - k*.075, .125 + .012*min(k, 3)
        ring_ = [V((MX + s*w*math.sin(t), y - .035*t/2, -.03 - .070*math.cos(t))) for t in (.1, .9, 1.7, 2.7)]
        for a, b in zip(ring_, ring_[1:]): limb(a, b, .015, .015, 3)
limb((MX, 1.12, -.09), (MX, 1.92, -.06), .035, .026, 6)
limb((MX, 1.66, .03), (MX, 1.40, .04), .018, .012, 4)
ball((MX+.03, 1.52, -.02), (.06, .07, .045), ('Heart',), 6, 4)

# ---- The lava, a grid for main.c to move; and the same again for its glow
def lava_grid(mat):
    for i in range(14):
        for j in range(24):
            x0, x1, z0, z1 = -SIDE + i*22/14, -SIDE + (i+1)*22/14, 75 + j*39/24, 75 + (j+1)*39/24
            poly(mat, [(x0, LAVA, z0), (x1, LAVA, z0), (x1, LAVA, z1), (x0, LAVA, z1)], (0, 1, 0))
lava = len(faces); lava_grid('Lava')
lavaglow = len(faces); lava_grid('LavaGlow')

def save(name, first, last):
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    part = [list(f) for f in faces[first:last]]
    low, high = min(map(min, part)), max(map(max, part)) + 1
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts[low:high], [], [[i - low for i in f] for f in part])
    used = sorted(set(mats[first:last]))
    for u in used:
        c = (*COLOURS[names[u]], 1)
        m = bpy.data.materials.new(names[u]); m.use_nodes = True
        b = next(k for k in m.node_tree.nodes if k.type == 'BSDF_PRINCIPLED')
        pic = next((k for k in SHARED if names[u].startswith(k)), names[u])
        if names[u] in TILE:
            t = m.node_tree.nodes.new('ShaderNodeTexImage')
            t.image = bpy.data.images.load(os.path.join(HERE, 'gen/textures', pic + '.png'), check_existing=True)
            out = t.outputs['Color']
            if pic in SHARED:
                mix = m.node_tree.nodes.new('ShaderNodeMix'); mix.data_type = 'RGBA'; mix.blend_type = 'MULTIPLY'
                mix.inputs[0].default_value = 1; mix.inputs[7].default_value = c
                m.node_tree.links.new(out, mix.inputs[6]); out = mix.outputs[2]
            m.node_tree.links.new(out, b.inputs['Base Color'])
        b.inputs['Base Color'].default_value = c; b.inputs['Roughness'].default_value = 1
        if names[u] in ('Outside', 'Glass', 'Lantern', 'Flame', 'Ember', 'Spark', 'Sky', 'Star', 'Lamp'):
            b.inputs['Emission Color'].default_value = c; b.inputs['Emission Strength'].default_value = 1
        if names[u] in ('Moon', 'Heart'):
            b.inputs['Emission Color'].default_value = c; b.inputs['Emission Strength'].default_value = 14 if names[u] == 'Moon' else 1
        if names[u] == 'LavaLight':
            b.inputs['Emission Color'].default_value = c; b.inputs['Emission Strength'].default_value = 1.3
        if names[u] == 'Lantern':
            b.inputs['Emission Color'].default_value = (1, .55, .20, 1); b.inputs['Emission Strength'].default_value = 80
        if names[u] in ('Outside', 'Glass'):           # the sun, for the bake
            b.inputs['Emission Color'].default_value = (1, .80, .55, 1); b.inputs['Emission Strength'].default_value = 5
        if name in ('sculpture', 'wreck'):             # polished: a mirror, tinted its colour
            b.inputs['Metallic'].default_value = 1; b.inputs['Roughness'].default_value = 0
        mesh.materials.append(m)
    mesh.polygons.foreach_set('material_index', [used.index(k) for k in mats[first:last]])
    layer = mesh.uv_layers.new(name='UVMap')
    for f in mesh.polygons:
        g = lambda v: V((v[0], v[2], -v[1]))    # back to the game's axes
        whole = names[mats[first + f.index]].startswith(('Block', 'Flute', 'Domino'))
        for k, i in enumerate(f.loop_indices):
            if first + f.index in given: layer.data[i].uv = given[first + f.index][k]; continue
            if whole: layer.data[i].uv = ((0, 0), (1, 0), (1, 1), (0, 1))[k % 4]; continue
            layer.data[i].uv = uv(names[mats[first + f.index]], g(mesh.vertices[mesh.loops[i].vertex_index].co), g(f.normal))
    if name in ('sculpture', 'wreck'):                 # and smooth, but for its edges
        at = {}
        for f in mesh.polygons:
            for v in f.vertices: at.setdefault(tuple(round(c, 3) for c in mesh.vertices[v].co), []).append(f.normal.copy())
        out = []
        for f in mesh.polygons:
            f.use_smooth = True
            for v in f.vertices: out.append(sum((n for n in at[tuple(round(c, 3) for c in mesh.vertices[v].co)] if n.dot(f.normal) > .7), V()).normalized())
        mesh.normals_split_custom_set(out)
    ob = bpy.data.objects.new(name, mesh); bpy.context.scene.collection.objects.link(ob)
    bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, 'assets/level', name + '.glb'), export_format='GLB', export_yup=True)
    print('entrance:', name, sum(len(f) - 2 for f in part), 'triangles')
save('entrance', 0, plants)
save('plants', plants, sculpture)
save('sculpture', sculpture, crystal)
save('crystal', crystal, doors)
save('door', doors, switch)
save('switch', switch, bamboo)
save('bamboo', bamboo, arena)
save('arena', arena, landing)
save('landing', landing, block)
save('block', block, star)
save('star', star, domino)
save('domino', domino, wreck)
save('wreck', wreck, bones)
save('bones', bones, lava)
save('lava', lava, lavaglow)
save('lavaglow', lavaglow, len(faces))
