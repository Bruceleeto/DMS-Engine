# The lava under the unseen line: gen/textures/Lava.png, a crust with light in its
# cracks, and LavaGlow.png, only that light, blurred: laid over the other and
# added, it is the bloom, at the price of one picture.   python3 gen/lava.py
import math, os, random
from PIL import Image, ImageFilter
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'textures')
N = 128
random.seed(11)
pts = [(random.random() * N, random.random() * N, random.random()) for i in range(17)]
wrap = lambda d: abs((d + N / 2) % N - N / 2)
RAMP = [(0, (26, 9, 10)), (.35, (66, 16, 8)), (.6, (190, 44, 6)), (.8, (255, 128, 18)), (1, (255, 226, 120))]
def ramp(k):
    for (a, p), (b, q) in zip(RAMP, RAMP[1:]):
        if k <= b: return tuple(int(x + (y - x) * (k - a) / (b - a)) for x, y in zip(p, q))
    return RAMP[-1][1]
lava, glow = Image.new('RGB', (N, N)), Image.new('RGB', (N, N))
T = 2 * math.pi / N
for y in range(N):
    for x in range(N):
        # Bent, so the cracks are not straight; whole turns, so it still tiles
        u = x + 4 * math.sin(T * (2 * y + x)) + 1.8 * math.sin(T * 5 * y + 1) + 1.1 * math.sin(T * (9 * x + 4 * y))
        v = y + 4 * math.sin(T * (2 * x - y) + 2) + 1.8 * math.sin(T * 5 * x) + 1.1 * math.sin(T * (8 * y - 5 * x))
        near = sorted((math.hypot(wrap(u - a), wrap(v - b)), c) for a, b, c in pts)
        gap = near[1][0] - near[0][0]
        wide = 5.5 + 3.5 * math.sin(T * (x + 2 * y)) * math.sin(T * (2 * x - y) + 1)
        k = max(0, 1 - gap / wide) ** 1.1
        crust = .10 + .16 * near[0][1] + .05 * math.sin(T * 13 * x + 3 * math.sin(T * 7 * y)) * math.sin(T * 11 * y)
        lava.putpixel((x, y), ramp(min(1, max(crust, k))))
        glow.putpixel((x, y), tuple(int(c * k ** 1.5) for c in (255, 96, 16)))
lava.save(os.path.join(OUT, 'Lava.png'))
big = Image.new('RGB', (3 * N, 3 * N))      # its neighbours too, so the blur tiles
for i in range(9): big.paste(glow, (i % 3 * N, i // 3 * N))
big.filter(ImageFilter.GaussianBlur(5)).crop((N, N, 2 * N, 2 * N)).point(lambda c: min(255, int(c * 1.5))).resize((64, 64), Image.LANCZOS).save(os.path.join(OUT, 'LavaGlow.png'))
