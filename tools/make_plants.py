# Builds assets/models/plants.glb: hardy pioneer plants, each in three levels of detail.
# Run: Blender -b --factory-startup -P tools/make_plants.py -- <repo dir> [preview.png]
# Leaves are small folded pieces, not pictures: nothing see-through to draw, and they catch the light like foliage.
import bpy, math, random, sys, os
from mathutils import Vector, Matrix
sys.argv = sys.argv[:sys.argv.index("--") + 2] + ["library"] + sys.argv[sys.argv.index("--") + 2:]
exec(compile(open(os.path.join(sys.argv[sys.argv.index("--") + 1], "tools/make_models.py")).read(), "make_models.py", "exec"))
reset()
MATS = [material("bark", (0.098, 0.066, 0.046), 0.95), material("birchbark", (0.46, 0.44, 0.40), 0.85),
        material("needle", (0.050, 0.082, 0.036), 0.85), material("needle_tip", (0.098, 0.132, 0.050), 0.85),
        material("leaf_dark", (0.062, 0.092, 0.026), 0.8), material("leaf_light", (0.135, 0.158, 0.046), 0.8),
        material("willow", (0.098, 0.122, 0.066), 0.8), material("straw", (0.300, 0.235, 0.095), 0.9), material("bloom", (0.290, 0.115, 0.195), 0.8)]
BARK, BIRCH, NEEDLE, TIP, DARK, LIGHT, WILLOW, STRAW, BLOOM = range(9)

class Plant:
    def __init__(s, seed): s.v, s.n, s.a, s.f, s.m, s.R = [], [], [], [], [], random.Random(seed)
    def add(s, pts, normals, shade, faces, mat):
        k = len(s.v); s.v += pts; s.n += normals; s.a += shade
        for f in faces: s.f.append([k + i for i in f]); s.m.append(mat)
    def stem(s, path, r0, r1, sides, mat): # a bent, tapering tube
        k = len(path) - 1; pts, nor, sh, fa = [], [], [], []
        for i, p in enumerate(path):
            d = (path[min(i + 1, k)] - path[max(i - 1, 0)]).normalized(); u = d.orthogonal().normalized(); w = d.cross(u); r = r0 + (r1 - r0) * i / k
            for j in range(sides):
                a = 2 * math.pi * j / sides; o = u * math.cos(a) + w * math.sin(a); pts.append(p + o * r); nor.append(o); sh.append(0.75)
        for i in range(k):
            for j in range(sides): q = (j + 1) % sides; fa.append((i * sides + j, i * sides + q, (i + 1) * sides + q, (i + 1) * sides + j))
        s.add(pts, nor, sh, fa, mat)
    def leaf(s, at, d, long, wide, centre, shade, mat, fold=0.35): # one folded piece; lit as if part of a round crown
        d = d.normalized(); side = d.cross(Vector((s.R.uniform(-0.5, 0.5), s.R.uniform(-0.5, 0.5), 1))).normalized(); up = side.cross(d)
        pts = [at - d * long * 0.1, at + d * long * 0.45 + side * wide * 0.5 - up * wide * fold, at + d * long, at + d * long * 0.45 - side * wide * 0.5 - up * wide * fold]
        nor = [((p - centre).normalized() * 0.9 + up * 0.35 + Vector((0, 0, 0.35))).normalized() for p in pts]
        s.add(pts, nor, [shade * 0.72, shade, min(1, shade * 1.12), shade], [(0, 1, 2), (0, 2, 3)], mat)

def ball(R): # a random direction
    z = R.uniform(-1, 1); a = R.uniform(0, 2 * math.pi); c = math.sqrt(1 - z * z); return Vector((c * math.cos(a), c * math.sin(a), z))
def blob(p, c, r, sides, rings, mat, dark=0.35, light=0.8, rough=0.16): # the dense inside of a crown
    c, r = Vector(c), Vector(r); R = p.R; pts, nor, sh, fa = [], [], [], []; turn = R.random()
    for i in range(rings + 2):
        t = i / (rings + 1); th = math.pi * t; n = 1 if i in (0, rings + 1) else sides
        for j in range(n):
            an = 2 * math.pi * (j + 0.5 * (i & 1) + turn) / sides; d = Vector((math.sin(th) * math.cos(an), math.sin(th) * math.sin(an), math.cos(th))); k = 1 + R.uniform(-rough, rough)
            pts.append(c + Vector((d.x * r.x, d.y * r.y, d.z * r.z)) * k); nor.append((d + Vector((0, 0, 0.25))).normalized()); sh.append(dark + (light - dark) * (d.z * 0.5 + 0.5))
    at = lambda i, j: 0 if i == 0 else 1 + rings * sides if i == rings + 1 else 1 + (i - 1) * sides + j % sides
    for i in range(rings + 1):
        for j in range(sides):
            q = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]
            q = list(dict.fromkeys(q)); fa.append(tuple(q))
    p.add(pts, nor, sh, fa, mat)
def around(p, c, r, n, size, wide, mats, up=0.35, out=(0.72, 1.02), low=-0.45): # leaves on the outside of a crown
    R = p.R; c = Vector(c)
    for i in range(n):
        d = ball(R)
        while d.z < low: d = ball(R)
        k = R.uniform(*out); light = 0.5 + 0.5 * d.z; m = mats[1] if R.random() < 0.10 + 0.45 * light else mats[0]
        p.leaf(c + Vector((d.x * r[0], d.y * r[1], d.z * r[2])) * k, d + ball(R) * 0.45 + Vector((0, 0, up)), size * R.uniform(0.75, 1.25), size * wide, c - Vector((0, 0, r[2] * 0.4)), 0.50 + 0.46 * light + 0.06 * (k - 0.8), m)

def spray(p, at, d, long, wide, n, sag, shade, mats, thin=0.30): # a branch of a conifer: twigs to both sides of a bough that hangs down and lifts its tip
    R = p.R; d = d.normalized(); side = d.cross(Vector((0, 0, 1))).normalized(); on = lambda t: at + d * long * t + Vector((0, 0, sag * long * (0.55 * t ** 3 - t)))
    for i in range(n):
        t = (i + 0.75) / (n + 0.25); q = on(t); way = (on(min(1, t + 0.1)) - on(t - 0.1)).normalized(); k = wide * (1.05 - 0.68 * t)
        for s in (1, -1):
            m = mats[1] if R.random() < 0.22 + 0.50 * t else mats[0]; e = k * R.uniform(0.75, 1.2)
            p.leaf(q, way * 0.75 + side * s * R.uniform(0.65, 0.95) + Vector((0, 0, R.uniform(-0.22, 0.06))), e, e * thin, Vector((0, 0, at.z - 0.9)), shade * (0.62 + 0.38 * t), m, 0.3)
    p.leaf(on(0.80), (on(1) - on(0.80)), long * 0.34, wide * 0.34, Vector((0, 0, at.z - 0.9)), shade, mats[1], 0.3)
def cluster(p, c, r, n, size, wide, mats, hang=0.0): # leaves all through a crown, darker towards its inside
    R = p.R; c = Vector(c)
    for i in range(n):
        d = ball(R); k = R.random() ** 0.42 * R.uniform(0.92, 1.10); up = 0.5 + 0.5 * d.z; q = c + Vector((d.x * r[0], d.y * r[1], d.z * r[2])) * k
        p.leaf(q, d * 0.8 + ball(R) * 0.8 - Vector((0, 0, hang)), size * R.uniform(0.7, 1.3), size * wide, c - Vector((0, 0, r[2] * 0.6)), (0.30 + 0.55 * k) * (0.62 + 0.42 * up), mats[1] if R.random() < 0.08 + 0.42 * up * k else mats[0])

def core(p, rows, sides, mat, dark, light): # the dark inside of a conifer; rows: height, radius
    pts, nor, sh, fa = [], [], [], []
    for i, (z, r) in enumerate(rows):
        for j in range(sides): an = 6.283 * (j + 0.5 * (i & 1)) / sides; d = Vector((math.cos(an), math.sin(an), 0)); pts.append(d * r * p.R.uniform(0.8, 1.2) + Vector((0, 0, z))); nor.append((d + Vector((0, 0, 0.35))).normalized()); sh.append(dark + (light - dark) * i / len(rows))
    for i in range(len(rows) - 1):
        for j in range(sides): q = (j + 1) % sides; fa.append((i * sides + j, i * sides + q, (i + 1) * sides + q, (i + 1) * sides + j))
    p.add(pts, nor, sh, fa, mat)

# l: 0 near, 1 normal, 2 far. Near: branches and single leaves. Farther away fewer, larger ones round a dark inside.
def pine(l): # low mountain pine: bent trunk, needles in flat clouds at the ends of its branches
    p = Plant(5); R = p.R; path = [Vector((0, 0, -0.3)), Vector((0.08, 0.02, 0.7)), Vector((0.30, 0.08, 1.6)), Vector((0.36, 0.22, 2.4)), Vector((0.24, 0.26, 3.2)), Vector((0.40, 0.20, 4.0))]
    p.stem(path if l < 2 else path[::2] + path[-1:], 0.17, 0.035, (8, 5, 3)[l], BARK)
    def on(z): i = max(1, next((i for i, q in enumerate(path) if q.z > z), 5)); a, b = path[i - 1], path[i]; return a + (b - a) * (z - a.z) / (b.z - a.z)
    clouds = [((-0.95, 0.62, 1.75), 0.62), ((1.42, -0.45, 1.90), 0.70), ((0.05, 1.25, 2.30), 0.62), ((-0.55, -0.80, 2.55), 0.72), ((1.22, 0.80, 2.85), 0.64), ((-0.35, 0.50, 3.25), 0.58), ((0.95, -0.35, 3.35), 0.56), ((0.40, 0.18, 4.00), 0.66)]
    for (x, y, z), r in clouds:
        c = Vector((x, y, z)); a = on(min(3.7, z - 0.55)); mid = (a + c) / 2 + Vector((0, 0, -0.10)); r *= R.uniform(0.94, 1.12)
        if l < 2: p.stem([a, mid, c], 0.05, 0.018, (5, 3)[l], BARK)
        if l == 0:
            for i in range(9): # tufts, each a brush of needles
                an = i * 2.4; m = r * 0.86 * math.sqrt((i + 0.4) / 9); q = c + Vector((math.cos(an) * m, math.sin(an) * m, 0.10 * (1 - m / r) + R.uniform(-0.06, 0.08)))
                if i % 2 == 0: p.stem([mid + (c - mid) * 0.6, q], 0.014, 0.007, 3, BARK)
                for k in range(20): d = ball(R); d.z = abs(d.z) * 0.9 - 0.12; e = R.uniform(0.17, 0.27); p.leaf(q, d + (q - c) * 0.7, e, 0.05, c - Vector((0, 0, 0.35)), 0.50 + 0.42 * max(0, d.z) + 0.10 * m / r, TIP if R.random() < 0.18 + 0.4 * max(0, d.z) else NEEDLE, 0.2)
        blob(p, c - Vector((0, 0, 0.02)), (r * (0.62, 0.60, 0.98)[l], r * (0.62, 0.60, 0.98)[l], r * (0.13, 0.15, 0.40)[l]), (7, 6, 5)[l], (2, 2, 1)[l], NEEDLE, 0.24, (0.42, 0.60, 0.86)[l], 0.24)
        if l: around(p, c, (r, r, r * 0.42), (0, 34, 3)[l], (0, 0.36, 0.50)[l], (0, 0.31, 0.42)[l], (NEEDLE, TIP), 0.45, (0.35, 1.10), -0.7)
    return p
def birch(l): # pale stems with dark scars; small light leaves on thin hanging twigs
    p = Plant(11); R = p.R
    a = [Vector((0, 0, -0.3)), Vector((0.05, 0.02, 0.9)), Vector((-0.02, 0.05, 1.9)), Vector((-0.10, 0.10, 2.9)), Vector((-0.02, 0.12, 4.6))]; b = [Vector((0.10, 0, -0.3)), Vector((0.34, -0.08, 0.8)), Vector((0.62, -0.16, 1.9)), Vector((0.80, -0.20, 2.6)), Vector((0.88, -0.24, 3.5))]
    for s, r in ((a, 0.095), (b, 0.070)):
        p.stem(s if l < 2 else [s[0], s[4]], r, 0.014, (8, 5, 3)[l], BIRCH)
        for i in range((13, 5, 0)[l]): # scars where branches were
            z = R.uniform(0.1, 2.6); k = next(i for i, q in enumerate(s) if q.z > z); c = s[k - 1] + (s[k] - s[k - 1]) * (z - s[k - 1].z) / (s[k].z - s[k - 1].z); an = R.uniform(0, 6.283); o = Vector((math.cos(an), math.sin(an), 0)); w = Vector((-o.y, o.x, 0)); q = r * (1 - 0.8 * (z + 0.3) / (s[4].z + 0.3)) + 0.006; h = R.uniform(0.02, 0.05)
            p.add([c + o * q * 1.02 - w * q * 0.7, c + o * q * 1.12 - Vector((0, 0, h)), c + o * q * 1.02 + w * q * 0.7, c + o * q * 1.12 + Vector((0, 0, h))], [o] * 4, [0.30] * 4, [(0, 1, 2), (0, 2, 3)], BARK)
    crowns = (((-0.50, 0.30, 2.25), (0.52, 0.48, 0.52)), ((0.30, 0.58, 2.70), (0.50, 0.48, 0.55)), ((-0.42, -0.28, 3.10), (0.52, 0.50, 0.58)), ((0.22, 0.20, 3.60), (0.48, 0.46, 0.60)), ((-0.06, 0.12, 4.35), (0.34, 0.34, 0.62)), ((1.12, -0.48, 2.15), (0.46, 0.44, 0.48)), ((0.62, -0.05, 2.75), (0.42, 0.42, 0.50)), ((0.90, -0.28, 3.25), (0.36, 0.36, 0.55)))
    for i, (c, r) in enumerate(crowns):
        v = Vector(c); s = b if i > 4 else a; k = max(1, next((n for n, q in enumerate(s) if q.z > c[2] - 0.7), 4)); at = s[k - 1] + (s[k] - s[k - 1]) * max(0, min(1, (c[2] - 0.7 - s[k - 1].z) / (s[k].z - s[k - 1].z)))
        if l < 2: p.stem([at, (at + v) / 2 + Vector((0, 0, 0.10)), v], 0.028, 0.008, (4, 3)[l], BARK)
        if l == 0:
            for j in range(4): d = ball(R); d.z = abs(d.z) * 0.6; p.stem([v - Vector((0, 0, 0.15)), v + Vector((d.x * r[0], d.y * r[1], d.z * r[2])) * 0.9], 0.010, 0.004, 3, BARK)
        if l: q = (0, 0.42, 1.0)[l]; blob(p, c, [q * e for e in r], (7, 6, 5)[l], (2, 2, 1)[l], DARK, 0.26, 0.55 if l < 2 else 0.95, 0.26)
        cluster(p, c, r, (170, 40, 3)[l], (0.158, 0.290, 0.44)[l], 0.66, (DARK, LIGHT), 0.55)
    return p
def spruce(l): # a narrow cone of boughs in uneven whorls, each hanging and lifting its tip
    p = Plant(23); R = p.R; H = 5.0; p.stem([Vector((0, 0, -0.3)), Vector((0.03, 0, H * 0.5)), Vector((0, 0.02, H))], 0.11, 0.010, (7, 4, 3)[l], BARK)
    if l < 2:
        rows, n = (17, 9)[l], (8, 7)[l]; core(p, [(0.55, 0.08), (0.75, 0.36), (1.7, 0.32), (3.0, 0.20), (4.3, 0.07), (4.9, 0.01)], (7, 5)[l], NEEDLE, 0.26, 0.46)
        for i in range(rows):
            t = i / (rows - 1); z = 0.50 + (H - 0.80) * t ** 0.94; reach = 1.18 * (1 - t) ** 0.82 + 0.12
            for j in range(n if t < 0.8 else n - 2):
                an = 6.283 * (j + 0.5 * (i & 1)) / n + R.uniform(-0.28, 0.28); far = reach * R.uniform(0.74, 1.14)
                spray(p, Vector((0, 0, z + R.uniform(-0.09, 0.09))), Vector((math.cos(an), math.sin(an), 0.10 + 0.55 * t)), far, (0.38, 0.66)[l] * (0.50 + 0.50 * far), (5, 2)[l] if t < 0.6 else (3, 1)[l], 0.62 * (1 - 0.6 * t), 0.72 + 0.28 * t, (NEEDLE, TIP), (0.42, 0.54)[l])
        p.leaf(Vector((0, 0, H - 0.15)), Vector((0.05, 0, 1)), 0.34, 0.07, Vector((0, 0, H - 1)), 1, TIP)
        return p
    rows, n = 6, 6
    for i in range(rows): # far away: torn skirts
        t = i / (rows - 1); z = 0.62 + (H - 0.95) * t; reach = (1.12 * (1 - t) ** 0.85 + 0.12) * R.uniform(0.86, 1.12); drop = 0.16 + 0.24 * reach; pts, nor, sh, fa = [Vector((0, 0, z + H / rows * 0.85))], [Vector((0, 0, 1))], [0.36], []
        for j in range(2 * n):
            an = math.pi * (j + 0.5 * i) / n + R.uniform(-0.12, 0.12); far = reach * (R.uniform(0.82, 1.18) if j % 2 == 0 else R.uniform(0.42, 0.62)); d = Vector((math.cos(an), math.sin(an), 0))
            pts.append(d * far + Vector((0, 0, z - drop * (1 if j % 2 == 0 else 0.25)))); nor.append((d * 0.85 + Vector((0, 0, 0.65))).normalized()); sh.append(0.98 if j % 2 == 0 else 0.38); fa.append((0, 1 + j, 1 + (j + 1) % (2 * n)))
        p.add(pts, nor, sh, fa, NEEDLE if i % 3 else TIP)
    return p
def willow(l): # upright shoots from one root
    p = Plant(31); R = p.R
    for i in range((0, 3, 3)[l]):
        an = i * 2.2; r = (0, 0.20, 0.40)[l]; blob(p, (math.cos(an) * 0.24, math.sin(an) * 0.24, 0.42 + 0.06 * i), (r, r, r * 1.05), (7, 6, 5)[l], (2, 2, 1)[l], WILLOW, 0.18, 0.46 if l < 2 else 0.85, 0.24)
    for i in range((46, 18, 4)[l]):
        an = i * 2.4; lean = R.uniform(0.10, 0.72); tip = Vector((math.cos(an) * lean, math.sin(an) * lean, R.uniform(0.70, 1.28) * (1.15 - lean * 0.55)))
        if l == 0: p.stem([Vector((0, 0, -0.1)), tip * 0.5 + Vector((0, 0, 0.08)), tip], 0.015, 0.005, 3, BARK)
        for j in range((13, 4, 2)[l]):
            t = (0.22, 0.32, 0.45)[l] + (0.84, 0.73, 0.60)[l] * j / (13, 4, 2)[l]; a2 = R.uniform(0, 6.283); size = (0.135, 0.27, 0.42)[l]
            p.leaf(tip * t, Vector((math.cos(a2), math.sin(a2), 0.75)) + tip * 0.35, size * R.uniform(0.8, 1.25), size * 0.34, Vector((0, 0, 0.25)), 0.30 + 0.66 * t, WILLOW if R.random() < 0.65 else LIGHT)
    return p
def juniper(l): # low and spreading: long boughs that rise a little from one root
    p = Plant(43); R = p.R
    for i in range(5):
        an = i * 1.2566; m = 0 if i == 4 else 0.44; r = 0.46 if i == 4 else 0.40; c = (math.cos(an * 1.25) * m * 1.15, math.sin(an * 1.25) * m, 0.16 if i == 4 else 0.08 + 0.03 * i)
        blob(p, c, (r * (0.66, 0.74, 0.95)[l], r * (0.66, 0.74, 0.95)[l], (0.15, 0.20, 0.30)[l]), (8, 6, 5)[l], (3, 2, 1)[l], NEEDLE, 0.16, 0.40 if l < 2 else 0.85, 0.24)
        if l: around(p, c, (r, r, 0.33), (0, 20, 2)[l], (0, 0.30, 0.42)[l], (0, 0.34, 0.42)[l], (NEEDLE, TIP), 0.7, (0.75, 1.12), 0.0)
    if l == 0:
        for i in range(44): an = i * 2.4; up = 0.12 + 0.75 * (1 - (i % 11) / 11) ** 2; spray(p, Vector((math.cos(an) * 0.14, math.sin(an) * 0.14, 0.08 + 0.10 * up)), Vector((math.cos(an), math.sin(an), up)), R.uniform(0.52, 0.98) * (1 - 0.35 * up), 0.19, 5, 0.12, 0.70 + 0.28 * up, (NEEDLE, TIP), 0.34)
    return p
def heath(l): # a tuft of grass with a few flowers
    p = Plant(57); R = p.R
    for i in range((120, 38, 13)[l]):
        an = R.uniform(0, 6.283); m = 0.36 * math.sqrt(R.random()); d = Vector((math.cos(an) * m * 1.7, math.sin(an) * m * 1.7, 0.75)); mat = STRAW if R.random() < 0.26 else LIGHT if R.random() < 0.4 else WILLOW
        p.leaf(Vector((math.cos(an) * m, math.sin(an) * m, 0)), d, R.uniform(0.32, 0.66), (0.045, 0.11, 0.26)[l], Vector((0, 0, -0.3)), 0.8, mat, 0.2)
    for i in range((18, 7, 2)[l]):
        an = R.uniform(0, 6.283); m = 0.42 * math.sqrt(R.random()); p.leaf(Vector((math.cos(an) * m, math.sin(an) * m, R.uniform(0.34, 0.54))), Vector((math.cos(an) * 0.3, math.sin(an) * 0.3, 1)), (0.13, 0.18, 0.24)[l], (0.06, 0.10, 0.15)[l], Vector((0, 0, 0)), 1, BLOOM)
    return p

def grass(l): # a loose patch of wild grass: a few clumps of thin blades that bend outwards
    p = Plant(71); R = p.R
    clumps = [(0.0, 0.0, 1.0), (0.85, 0.30, 0.8), (-0.55, 0.75, 0.9), (-0.75, -0.50, 0.7), (0.35, -0.90, 0.85)]
    for x, y, tall in clumps:
        for i in range((22, 8, 3)[l]):
            an = R.uniform(0, 6.283); m = 0.34 * math.sqrt(R.random()); d = Vector((math.cos(an) * (0.25 + m), math.sin(an) * (0.25 + m), 0.85)); mat = STRAW if R.random() < 0.28 else LIGHT if R.random() < 0.55 else WILLOW
            p.leaf(Vector((x + math.cos(an) * m, y + math.sin(an) * m, 0)), d, tall * R.uniform(0.34, 0.70), (0.045, 0.095, 0.20)[l], Vector((x, y, -0.4)), 0.85, mat, 0.2)
    return p

made = []
for f in (willow, juniper, heath, pine, birch, spruce, grass):
    for l in range(3):
        p = f(l); name = f"{f.__name__}_lod{l}"; me = bpy.data.meshes.new(name); me.from_pydata(p.v, [], p.f)
        for m in MATS: me.materials.append(m)
        me.polygons.foreach_set("material_index", p.m); me.polygons.foreach_set("use_smooth", [True] * len(p.f))
        col = me.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); me.color_attributes.active_color = col
        for k, q in enumerate(me.loops): s = max(0.0, min(1.0, p.a[q.vertex_index])); col.data[k].color = (s, s, s, 1)
        me.validate(); me.normals_split_custom_set_from_vertices(p.n)
        o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
        m = o.modifiers.new("t", "TRIANGULATE"); m.keep_custom_normals = True; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
        made.append(o); print("MODEL", name, tris(o), "height %.2f" % max(v.co.z for v in o.data.vertices))
export(OUT + "plants.glb")
if len(args) > 2: # a look at all of them
    for i, o in enumerate(made): o.location = ((i // 3) * 2.9, -(i % 3) * 3.2, 0)
    bpy.ops.mesh.primitive_plane_add(size=60, location=(6, 0, 0)); bpy.context.object.data.materials.append(material("ground", (0.32, 0.15, 0.08), 0.95))
    bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
    sc = bpy.context.scene; w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.55, 0.65, 1)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.location = (7.2, -24, 11); cam.data.lens = 50
    cam.rotation_euler = (Vector((7.2, -2.6, 1.6)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24; sc.render.resolution_x, sc.render.resolution_y = 1800, 1100; sc.render.filepath = args[2]; bpy.ops.render.render(write_still=True)
