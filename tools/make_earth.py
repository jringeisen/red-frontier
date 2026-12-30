# Builds assets/models/earth.glb: what is seen on Earth before the flight: a city that people left, with ivy on its ruins and cars that rust in the street, oil pumps,
# dead trees and a ship on the bed of a lake that is gone. The rocket is in make_rocket.py.
# Run: Blender -b --factory-startup -P tools/make_earth.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
_a = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["", "--", _a[0], _a[1], "library"]
exec(compile(open(os.path.join(_a[0], "tools/make_real.py")).read().replace('argv[0], "library"]', 'argv[0], "library"]', 1), "make_real.py", "exec"))
wanted = _a[2].split(",") if len(_a) > 2 else None
R = random.Random(11); pi = math.pi
M["facade"] = material("team@concrete", (0.4, 0.38, 0.35), 0.88); M["plaster"] = material("team@stucco", (0.4, 0.38, 0.35), 0.88); M["cladding"] = material("team@panel", (0.4, 0.4, 0.4), 0.4)
M["paint"] = material("team@worn", (0.4, 0.4, 0.4), 0.7, 0.2)
mat("roof", (0.17, 0.165, 0.16), 0.95, 0, 0, "concrete"); mat("dirty", (0.27, 0.255, 0.235), 0.9, 0, 0, "concrete"); mat("tin", (0.30, 0.29, 0.28), 0.6, 0.2, 0, "ribs"); mat("tinrust", (0.23, 0.115, 0.065), 0.8, 0.1, 0, "ribs"); mat("tinblue", (0.10, 0.17, 0.24), 0.6, 0.1, 0, "ribs")
mat("night", (0.045, 0.05, 0.05), 0.25); mat("hole", (0.012, 0.011, 0.010), 0.95); mat("board", (0.16, 0.115, 0.075), 0.95, 0, 0, "soil"); mat("room1", (0.26, 0.24, 0.17), 0.95, 0, 0, "stucco"); mat("room2", (0.15, 0.21, 0.20), 0.95, 0, 0, "stucco"); mat("room3", (0.28, 0.19, 0.15), 0.95, 0, 0, "stucco")
mat("ivy1", (0.050, 0.082, 0.020), 0.75); mat("ivy2", (0.078, 0.115, 0.028), 0.75); mat("ivy3", (0.125, 0.150, 0.045), 0.75); mat("ivydry", (0.19, 0.115, 0.045), 0.85)
mat("glassy", (0.035, 0.038, 0.036), 0.35); mat("front", (0.42, 0.42, 0.38), 0.4); mat("back", (0.16, 0.02, 0.015), 0.5)
mat("rust", (0.25, 0.115, 0.055), 0.85, 0.55, 0, "worn"); mat("rustdark", (0.13, 0.065, 0.038), 0.9, 0.55, 0, "worn"); mat("oldblue", (0.115, 0.165, 0.20), 0.8, 0.52, 0, "worn"); mat("oldwhite", (0.42, 0.39, 0.34), 0.8, 0.52, 0, "worn"); mat("grease", (0.03, 0.028, 0.026), 0.6)
mat("deadwood", (0.155, 0.125, 0.10), 0.95, 0, 0, "soil"); mat("mud", (0.31, 0.245, 0.165), 0.97, 0, 0, "soil")

class Bulk: # thousands of plain boxes and faces as one mesh
    def __init__(s): s.v, s.f, s.m, s.names = [], [], [], []
    def face(s, pts, m):
        if m not in s.names: s.names.append(m)
        k = len(s.v); s.v += [tuple(p) for p in pts]; s.f.append(tuple(range(k, k + len(pts)))); s.m.append(s.names.index(m))
    def box(s, x0, x1, y0, y1, z0, z1, m, bottom=False):
        if x1 < x0: x0, x1 = x1, x0
        if y1 < y0: y0, y1 = y1, y0
        A, B, C, D = (x0, y0), (x1, y0), (x1, y1), (x0, y1)
        for p, q in ((A, B), (B, C), (C, D), (D, A)): s.face([(*p, z0), (*q, z0), (*q, z1), (*p, z1)], m)
        s.face([(*A, z1), (*B, z1), (*C, z1), (*D, z1)], m)
        if bottom: s.face([(*D, z0), (*C, z0), (*B, z0), (*A, z0)], m)
    def tank(s, x, y, z, r, h, m, n=10):
        p = [(x + r * math.cos(i * 2 * pi / n), y + r * math.sin(i * 2 * pi / n)) for i in range(n)]
        for i in range(n): s.face([(*p[i], z), (*p[(i + 1) % n], z), (*p[(i + 1) % n], z + h), (*p[i], z + h)], m)
        s.face([(*q, z + h) for q in p], m)
    def make(s):
        me = bpy.data.meshes.new("bulk"); me.from_pydata(s.v, [], s.f); o = bpy.data.objects.new("bulk", me); bpy.context.scene.collection.objects.link(o)
        for n in s.names: me.materials.append(M[n])
        for p, k in zip(me.polygons, s.m): p.material_index = k
        me.update(); return o

class Side: # one wall: u along it, o outwards, z up
    def __init__(s, B, x, y, w, d, k): s.B = B; s.k = k; s.L = w if k % 2 == 0 else d; s.x, s.y, s.w, s.d = x, y, w, d
    def at(s, u, o):
        a = u - s.L / 2; hw, hd = s.w / 2 + o, s.d / 2 + o
        return ((s.x + a, s.y - hd), (s.x + hw, s.y + a), (s.x - a, s.y + hd), (s.x - hw, s.y - a))[s.k]
    def pane(s, u0, u1, z0, z1, o, m): a, c = s.at(u0, o), s.at(u1, o); s.B.face([(*a, z0), (*c, z0), (*c, z1), (*a, z1)], m)
    def box(s, u0, u1, o0, o1, z0, z1, m): a, c = s.at(u0, o0), s.at(u1, o1); s.B.box(a[0], c[0], a[1], c[1], z0, z1, m, z0 > 1)

thick = 1.15 # how much ivy
def broken(D): r = D.random(); return "night" if r < .34 else "hole" if r < .90 else "board"
def leaves(B, D, at, out, n, near): # n leaves; at(): where one grows; out: which way it looks
    n = int(n * thick)
    if not near: n = n // 5
    for _ in range(n):
        p = Vector(at()); q = (Vector(out) + Vector((D.gauss(0, .45), D.gauss(0, .45), D.gauss(.35, .35)))).normalized(); u = q.orthogonal().normalized(); v = q.cross(u); a = D.random() * 6.28; e = D.uniform(.13, .28) * (1 if near else 2.1)
        d, c = (u * math.cos(a) + v * math.sin(a)) * e, (v * math.cos(a) - u * math.sin(a)) * e * .72; B.face([p - d, p - c * .9, p + d, p + c * .9], D.choice(("ivy1", "ivy1", "ivy2", "ivy2", "ivy3", "ivydry")))
def chunk(B, D, x, y, z, e, m): # a lump of concrete, lying as it fell
    r = Matrix.Rotation(D.random() * 6.28, 3, "Z") @ Matrix.Rotation(D.gauss(0, .5), 3, "X") @ Matrix.Rotation(D.gauss(0, .5), 3, "Y"); h = (e * D.uniform(.5, 1.3), e * D.uniform(.4, 1), e * D.uniform(.12, .5)); c = [Vector((x, y, z)) + r @ Vector((h[0] * a, h[1] * b_, h[2] * c_)) for a in (-1, 1) for b_ in (-1, 1) for c_ in (-1, 1)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): B.face([c[i] for i in f], m)
def ruin(B, D, w, d, N, fh, wall, near, eat=(), bay=3.4, balcony=0.0, shops=True, ivy=5, sill=1.05, pier=.9, lost=.05):
    """A building nobody looks after. eat: (x, y, how wide, how many floors) that have fallen in; behind them the rooms lie open"""
    nx, ny = max(2, round(w / bay)), max(2, round(d / bay)); bx, by = w / nx, d / ny; X, Y = (lambda i: -w / 2 + i * bx), (lambda j: -d / 2 + j * by); top = {}
    for i in range(nx):
        for j in range(ny): x, y = X(i + .5), Y(j + .5); top[i, j] = max(0, min(N, round(N - max([0] + [n * max(0, 1 - math.hypot(x - a, y - b_) / r) * 1.35 + D.uniform(-.7, .7) for a, b_, r, n in eat if math.hypot(x - a, y - b_) < r]))))
    get = lambda i, j: top.get((i, j), -1)
    for (i, j), t in top.items():
        x0, x1, y0, y1 = X(i), X(i + 1), Y(j), Y(j + 1); full = t == N; z = t * fh
        if t: B.box(x0, x1, y0, y1, z - .28, z + (.05 if full else 0), "roof" if full else "dirty", True)
        if not full and near: # what fell from above
            for _ in range(5): chunk(B, D, D.uniform(x0, x1), D.uniform(y0, y1), z + .15, D.uniform(.25, .8), D.choice(("dirty", "dirty", wall, "board")))
            for _ in range(3): a, c = D.uniform(x0, x1), D.choice((y0, y1)); B.box(a, a + .05, c, c + .05, z, z + D.uniform(.4, 1.5), "rust")
            if t and D.random() < .6: leaves(B, D, lambda: (D.uniform(x0, x1), D.uniform(y0, y1), z + abs(D.gauss(.1, .35))), (0, 0, 1), 90, near)
        for k, (di, dj) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
            o = get(i + di, j + dj)
            if o >= t: continue
            L = bx if k % 2 == 0 else by; s = Side(B, (x0 + x1) / 2, (y0 + y1) / 2, bx, by, k)
            for f in range(max(o, 0), t):
                a = f * fh
                if o >= 0: # a room without its wall: the floor's edge, a back wall in the colour somebody chose, a pillar
                    s.box(0, L, -.5, 0, a - .28, a, "dirty"); m = D.choice(("room1", "room2", "room3", "dirty")); s.pane(0, L, a, a + fh, -min(bx, by) * .8, m); s.box(0, .28, -.3, 0, a, a + fh, "dirty")
                    if near and D.random() < .5: leaves(B, D, lambda: (*s.at(D.uniform(0, L), .1), a - abs(D.gauss(0, .9))), (*(Vector(s.at(0, 1)) - Vector(s.at(0, 0))), 0), 40, near)
                    continue
                shop = shops and f == 0; hurt = D.random() < lost + (.35 if t < N and f >= t - 1 else 0)
                s.pane(0, L, a, a + fh, -.42, ("hole" if D.random() < .7 else "board") if shop else "hole" if hurt else broken(D))
                if not hurt: s.box(pier / 2, L - pier / 2, -.42, 0, a - (.4 if f else 0), a + (.45 if shop else sill), wall)
                s.box(0, pier / 2, -.42, .06, a, a + fh, wall); s.box(L - pier / 2, L, -.42, .06, a, a + fh, wall)
                if near and not shop and not hurt:
                    if D.random() < .55: s.box(L / 2 - .05, L / 2 + .05, -.42, -.34, a + sill, a + fh - .4, "timber")
                    if (i + j) % 2 and D.random() < balcony:
                        s.box(.2, L - .2, 0, 1.25, a - .14, a + .04, "dirty")
                        if D.random() < .75: s.box(.2, L - .2, 1.18, 1.25, a + .04, a + 1.0, D.choice((wall, "tinrust", "tinrust", "tinblue")))
                        if D.random() < .7: leaves(B, D, lambda: (*s.at(D.uniform(.2, L - .2), 1.3), a + 1.0 - abs(D.gauss(0, .8))), (*(Vector(s.at(0, 1)) - Vector(s.at(0, 0))), 0), 70, near)
                    elif D.random() < .12: u = D.uniform(.5, L - 1.4); s.box(u, u + .85, 0, .42, a + .25, a + .85, "tinrust")
            if o < 0 and t == N: s.box(0, L, -.42, .16, z - .5, z + .8, wall)
            if near and o < 0 and shops and t and D.random() < .45: s.box(.1, L - .1, 0, 1.6, fh - .35, fh - .22, D.choice(("tinrust", "tinblue", "tin"))) # what is left of an awning
    for a, b_, r, n in eat: # rubble at the foot of what fell
        if near:
            r = min(r, 10)
            for _ in range(int(34 * r)): q, e = D.random() * 6.28, r * .80 * D.random() ** .7; h = 1.7 * (1 - e / (r * .82)); chunk(B, D, a + math.cos(q) * e, b_ + math.sin(q) * e, h * D.random() + .05, .12 + .75 * D.random() ** 2.5, D.choice(("dirty", "dirty", "dirty", wall, "roof", "board")))
            leaves(B, D, lambda: (a + D.gauss(0, r * .36), b_ + D.gauss(0, r * .36), .15 + abs(D.gauss(0, .5))), (0, 0, 1), int(110 * r), near)
    for k in range(4): # ivy: from the ground up, and down from the roof
        s = Side(B, 0, 0, w, d, k); n_ = (*(Vector(s.at(0, 1)) - Vector(s.at(0, 0))), 0)
        def high(u): q = s.at(min(max(u, .1), s.L - .1), -.5); return fh * max(0, get(min(nx - 1, max(0, int((q[0] + w / 2) / bx))), min(ny - 1, max(0, int((q[1] + d / 2) / by)))))
        for _ in range(ivy):
            u0, wide, up = D.uniform(0, s.L), D.uniform(1.2, 3.4), D.uniform(.35, 1.1) * N * fh; down = D.random() < .35
            def at():
                f = D.random() ** 1.25; u = min(max(u0 + D.gauss(0, wide * (1 - .55 * f)) + 1.1 * math.sin(f * 5 + u0), .05), s.L - .05); h = high(u); z = max(.1, h + .9 - f * up * .7) if down else min(h + .8, f * up); return (*s.at(u, .10 + .28 * D.random()), z)
            leaves(B, D, at, n_, int(130 * wide * (.6 + up / 22)), near)
    for _ in range(ivy * 2): # bushes on the roof
        x, y = D.uniform(-w / 2 + 1, w / 2 - 1), D.uniform(-d / 2 + 1, d / 2 - 1); t = get(min(nx - 1, int((x + w / 2) / bx)), min(ny - 1, int((y + d / 2) / by))); r = D.uniform(.7, 1.8)
        leaves(B, D, lambda: (x + D.gauss(0, r * .6), y + D.gauss(0, r * .6), t * fh + abs(D.gauss(0, r * .55))), (0, 0, 1), int(120 * r), near)
def rooftop(B, D, w, d, z, near, mast=0):
    q = lambda a, e: D.uniform(-a / 2 + e, a / 2 - e)
    hx, hy = q(w, 5), q(d, 5); B.box(hx - 2.6, hx + 2.6, hy - 2, hy + 2, z, z + 3.2, "dirty")
    for _ in range(3): a, c = q(w, 2), q(d, 2); B.tank(a, c, z + .7, D.uniform(.8, 1.2), D.uniform(1.4, 2.2), "tinrust", 10 if near else 6)
    if near:
        for _ in range(5): a, c, h = q(w, 1), q(d, 1), D.uniform(1.5, 4); B.box(a - .04, a + .04, c - .04, c + .04, z, z + h, "rust"); B.box(a - .7, a + .7, c - .03, c + .03, z + h - .4, z + h - .33, "rust")
    if mast: B.box(-.16, .16, -.16, .16, z, z + mast, "rust")
def tower(f): # f(B, D, near) draws the same building twice, once with less
    def g(near=True): B = Bulk(); f(B, random.Random(f.__name__), near); return [B.make()]
    g.__name__ = f.__name__; return g
@tower
def ruin_a(B, D, near): ruin(B, D, 27, 16, 7, 2.95, "facade", near, ((13, -7, 10, 5),), 3.4, .75, True, 6); rooftop(B, D, 14, 12, 20.65, near)
@tower
def ruin_b(B, D, near): ruin(B, D, 27, 22, 4, 3.5, "brick", near, ((-12, 10, 7, 3),), 3.0, .2, True, 7, 1.15, 1.25); rooftop(B, D, 14, 12, 14, near)
@tower
def ruin_c(B, D, near): ruin(B, D, 24, 21, 9, 3.6, "plaster", near, ((9, 8, 17, 7),), 3.5, 0, True, 5, .8, .6, .16)
@tower
def ruin_d(B, D, near): ruin(B, D, 23, 24, 5, 3.3, "plaster", near, ((2, -11, 9, 3.4),), 3.2, .45, True, 7)
@tower
def ruin_e(B, D, near):
    global thick; thick = .4; ruin(B, D, 22, 22, 19, 3.4, "facade", near, ((-10, -10, 21, 10),), 3.7, 0, True, 4, .8, .55, .2); thick = 1.15
@tower
def ruin_f(B, D, near): ruin(B, D, 27, 26, 2, 4.2, "brick", near, ((5, 4, 10, 2),), 4.4, 0, True, 6, 1.3, 1.1)

def shape(B, prof, hw, m): # a side view (y, z), as wide as hw says at each point
    n = len(prof)
    B.face([(hw[i], y, z) for i, (y, z) in enumerate(prof)], m); B.face([(-hw[i], y, z) for i, (y, z) in reversed(list(enumerate(prof)))], m)
    for i in range(n):
        j = (i + 1) % n; (y0, z0), (y1, z1) = prof[i], prof[j]; B.face([(hw[i], y0, z0), (-hw[i], y0, z0), (-hw[j], y1, z1), (hw[j], y1, z1)], m)
def vehicle(L, H, cabin, near): # its front looks along +Y
    B = Bulk(); l = L / 2
    shape(B, [(-l, .35), (l, .35), (l + .05, .62), (l - .25, .86), (-l + .1, .94), (-l - .03, .65)], [.86, .86, .84, .82, .82, .84], "paint")
    y0, y1, y2, y3 = cabin; shape(B, [(y0, .90), (y3, .84), (y2, H - .04), (y1, H - .04)], [.80, .80, .64, .64], "glassy"); shape(B, [(y1 - .05, H - .06), (y2 + .05, H - .06), (y2 - .1, H), (y1 + .1, H)], [.67, .67, .60, .60], "paint")
    for sx in (-1, 1):
        B.box(sx * .60 - .17, sx * .60 + .17, l + .0, l + .06, .58, .74, "front"); B.box(sx * .62 - .15, sx * .62 + .15, -l - .06, -l + .02, .66, .82, "back")
        for y in (-l + .85, l - .85):
            if near: # wheels
                p = [(sx * .80, y + .33 * math.cos(i * pi / 6), .33 + .33 * math.sin(i * pi / 6)) for i in range(12)]; q = [(sx * .90, b_, c_) for _, b_, c_ in p]
                B.face(q if sx > 0 else q[::-1], "rubber")
                for i in range(12): j = (i + 1) % 12; f = [p[i], q[i], q[j], p[j]]; B.face(f if sx < 0 else f[::-1], "rubber")
            else: B.box(sx * .84 - .05, sx * .84 + .05, y - .3, y + .3, .02, .6, "rubber")
    return [B.make()]
def car(near=True): return vehicle(4.3, 1.45, (-1.75, -1.0, .45, 1.25), near)
def van(near=True): return vehicle(5.4, 2.25, (-2.6, -2.5, 1.2, 1.9), near)

def bus(near=True): # left where it ran out of fuel
    B = Bulk(); D = random.Random(3); B.box(-1.25, 1.25, -5.6, 5.6, .42, 1.45, "paint"); B.box(-1.22, 1.22, -5.55, 5.5, 1.45, 2.45, "hole"); B.box(-1.25, 1.25, -5.6, 5.6, 2.45, 3.05, "paint")
    for y in [-5.6 + i * 1.4 for i in range(9)]:
        for s in (-1, 1): B.box(s * 1.25, s * 1.19, y - .07, y + .07, 1.45, 2.45, "paint")
    for i in range(8):
        for s in (-1, 1):
            if D.random() < .55: B.box(s * 1.225, s * 1.215, -5.5 + i * 1.4, -4.3 + i * 1.4, 1.5, 2.4, "glassy")
    for s in (-1, 1):
        B.box(s * .95 - .2, s * .95 + .2, 5.58, 5.66, .75, .95, "front")
        for y in (-3.4, 3.7): B.box(s * 1.08 - .17, s * 1.08 + .17, y - .42, y + .42, 0, .8, "rubber")
    for _ in range(5): y0 = D.uniform(-5, 5); leaves(B, D, lambda: (D.choice((-1, 1)) * abs(D.gauss(.9, .35)), y0 + D.gauss(0, .8), 3.1 - abs(D.gauss(0, .5))), (0, 0, 1), 130, near)
    return [B.make()]
def lamp_post(near=True): return [rod((0, 0, 0), (0, 0, 7.6), .09, M["rust"], 8), rod((0, 0, 7.55), (2.0, 0, 7.9), .055, M["rust"], 6), box((.75, .24, .13), (2.2, 0, 7.9), M["tin"], .03, 1), box((.36, .36, .7), (0, 0, .35), M["rustdark"], .03, 1)]
def tube(pts, radii, m, n=8): # a branch: rings along a line
    vs, fs = [], []; up = Vector((0.31, 0.17, 0.94))
    for i, (p, r) in enumerate(zip(pts, radii)):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); u = d.orthogonal().normalized() if abs(d.dot(up)) > .98 else d.cross(up).normalized(); v = d.cross(u)
        for k in range(n): a = k * 2 * pi / n; w = 1 + .16 * noise.noise(Vector((math.cos(a) * 2, math.sin(a) * 2, i * .5 + p.x))); vs.append(p + (u * math.cos(a) + v * math.sin(a)) * r * w)
    for i in range(len(pts) - 1):
        for k in range(n): j = (k + 1) % n; fs.append((i * n + k, i * n + j, (i + 1) * n + j, (i + 1) * n + k))
    fs.append(tuple(reversed(range(n)))); fs.append(tuple(range((len(pts) - 1) * n, len(pts) * n)))
    o = mesh(vs, fs, M[m], True); o.data.update(); return o
def dead_tree(near=True):
    D = random.Random(5); out = []
    def limb(a, d, L, r, lvl):
        n = 7 if lvl > 2 else 5; pts, rs, p, q = [a], [r * (1.7 if lvl == 5 else 1.0)], a, d.copy()
        for i in range(1, n):
            q = (q + Vector((D.gauss(0, .16), D.gauss(0, .16), D.gauss(.02 if lvl > 1 else -.08, .10)))).normalized(); p = p + q * (L / (n - 1)); pts.append(p); rs.append(r * (1 - .52 * i / (n - 1)))
        out.append(tube(pts, rs, "deadwood", (12, 8, 6, 5, 4)[5 - lvl] if near else (6, 5, 4, 3, 3)[5 - lvl]))
        if lvl == 1 or (not near and lvl == 2): return
        for k in range(D.randrange(3, 5) if lvl > 2 else 3):
            t = D.uniform(.45, 1.0) if k else 1.0; i = min(n - 2, int(t * (n - 1))); at = pts[i].lerp(pts[i + 1], t * (n - 1) - i); a = D.random() * 2 * pi; u = q.orthogonal().normalized(); v = q.cross(u); w = D.uniform(.45, 1.0) * (.55 if k == 0 else 1)
            limb(at, (q + (u * math.cos(a) + v * math.sin(a)) * w + Vector((0, 0, .10))).normalized(), L * D.uniform(.55, .82), rs[i + 1] * D.uniform(.62, .85), lvl - 1)
    limb(Vector((0, 0, -.3)), Vector((.12, .04, 1)).normalized(), 2.9, .26, 5)
    for k in range(5): a = k * 1.3 + .2; c, s = math.cos(a), math.sin(a); out.append(tube([Vector((c * .1, s * .1, .45)), Vector((c * .5, s * .5, .10)), Vector((c * 1.1, s * 1.1, -.10))], [.15, .11, .04], "deadwood", 6)) # roots
    return out

def derrick(near=True): # a pump jack that has stood still for years
    r = lambda a, c, w, m="rust", n=8: rod(a, c, w, M[m], n)
    p = [box((11.0, 3.0, .45), (0, 0, .2), M["dirty"], .06), box((9.6, .26, .34), (0, .85, .62), M["rustdark"], .02, 1), box((9.6, .26, .34), (0, -.85, .62), M["rustdark"], .02, 1)] + [box((.24, 1.9, .26), (x, 0, .60), M["rustdark"], .02, 1) for x in (-4.4, -2.6, -.9, 1.3, 3.0)]
    top = 6.35
    for s in (1, -1): # the frame that carries the beam
        p += [r((1.75, s * 1.05, .75), (.18, s * .32, top - .3), .13), r((-1.15, s * 1.05, .75), (-.10, s * .32, top - .3), .13), r((1.05, s * .74, 2.7), (-.70, s * .74, 2.7), .07), r((.62, s * .55, 4.4), (-.42, s * .55, 4.4), .06), r((1.6, s * 1.0, 1.0), (-.70, s * .74, 2.7), .045), r((1.05, s * .74, 2.7), (-.42, s * .55, 4.4), .045)]
    for z, x, w in ((2.7, 1.05, .74), (4.4, .62, .55), (2.7, -.70, .74), (4.4, -.42, .55)): p.append(r((x, -w, z), (x, w, z), .055))
    p += [box((.7, 1.0, .22), (.04, 0, top - .2), M["rustdark"], .03), cyl(.20, 1.0, (.04, 0, top + .06), M["steel"], "Y", 16, .02)]
    tilt = .17; dx = Vector((math.cos(tilt), 0, -math.sin(tilt))); up = Vector((math.sin(tilt), 0, math.cos(tilt))); c0 = Vector((.04, 0, top + .55))
    def beam(x0, x1, z0, z1, y, m="oldblue"): q = c0 + dx * (x0 + x1) / 2 + up * (z0 + z1) / 2; return box((x1 - x0, y, z1 - z0), tuple(q), M[m], .015, 1, (0, tilt, 0))
    p += [beam(-4.6, 4.3, -.30, -.22, .52), beam(-4.6, 4.3, .24, .32, .52), beam(-4.6, 4.3, -.24, .26, .09)] + [beam(x - .04, x + .04, -.24, .26, .46) for x in (-3.4, -1.2, 0, 1.2, 2.4, 3.6)]
    n = 14; hub = c0; Rh = 4.95; vs = [] # the horse's head: an arc round the bearing, so that the rod hangs straight
    for y in (-.28, .28):
        for i in range(n + 1): a = -.30 + .62 * i / n - tilt * 0; q = hub + dx * Rh * math.cos(a) + up * Rh * math.sin(a) - up * .35; vs.append((q.x, y, q.z))
        for i in range(n + 1): a = -.30 + .62 * i / n; k = 4.05 + .30 * (i / n) ** 2; q = hub + dx * k * math.cos(a * .85) + up * k * math.sin(a * .85) - up * .30; vs.append((q.x, y, q.z))
    m = n + 1; fs = []
    for i in range(n): fs += [(i, i + 1, 2 * m + i + 1, 2 * m + i), (m + i, 3 * m + i, 3 * m + i + 1, m + i + 1), (i, m + i, m + i + 1, i + 1), (2 * m + i, 2 * m + i + 1, 3 * m + i + 1, 3 * m + i)]
    fs += [(0, 2 * m, 3 * m, m), (n, m + n, 3 * m + n, 2 * m + n)]; o = mesh(vs, fs, M["oldblue"]); p.append(o)
    hang = max(v[0] for v in vs) + .04; low = min(v[2] for v in vs)
    for s in (-1, 1): p.append(r((hang, s * .13, low + 1.6), (hang, s * .13, 3.0), .022, "steel", 5))
    p += [box((.16, .46, .14), (hang, 0, 3.0), M["steel"], .02, 1), r((hang, 0, 3.0), (hang, 0, .4), .035, "steel", 8), cyl(.17, 1.5, (hang, 0, 1.1), M["rust"], "Z", 16, .02), cyl(.30, .12, (hang, 0, .55), M["rustdark"], "Z", 16), cyl(.27, .12, (hang, 0, 1.35), M["rustdark"], "Z", 16), cyl(.10, 1.1, (hang, 0, 1.62), M["rust"], "Y", 12), cyl(.26, .05, (hang, .62, 1.62), M["rust"], "Y", 16), r((hang, .3, 1.2), (hang, 2.6, 1.2), .07), r((hang, 2.6, 1.2), (hang, 2.6, .1), .07)]
    g = Vector((-3.1, 0, 2.25)) # gearbox, cranks with their weights, and the rods up to the beam
    p += [box((1.7, 1.0, 1.35), (-3.1, 0, 2.05), M["oldblue"], .10, 2), box((2.2, 1.7, .6), (-3.1, 0, 1.05), M["rustdark"], .04), cyl(.16, 2.5, tuple(g), M["steel"], "Y", 14)]
    ca = -.75; e = Vector((math.cos(ca), 0, math.sin(ca)))
    for s in (1, -1):
        y = s * 1.12; q = g + e * .85; p.append(box((3.0, .16, .44), (q.x, y, q.z), M["rust"], .03, 1, (0, -ca, 0)))
        for t in (1.25, 1.85): w = g + e * t; p.append(cyl(.74, .24, (w.x, y + s * .20, w.z), M["rustdark"], "Y", 24, .04))
        j = g + e * .72; k = c0 - dx * 4.35 - up * .35; p.append(r((j.x, y * .82 + s * .30, j.z), (k.x, s * .80, k.z), .065))
    k = c0 - dx * 4.35 - up * .35; p += [r((k.x, -.95, k.z), (k.x, .95, k.z), .10)]
    p += [cyl(.36, .95, (-4.75, 0, 1.28), M["rust"], "X", 18, .03), box((.9, .7, .22), (-4.75, 0, .90), M["rustdark"], .02), cyl(.62, .20, (-3.95, .78, 2.0), M["rust"], "Y", 24, .02), cyl(.20, .22, (-4.75, .78, 1.28), M["rust"], "Y", 14)]
    p += [r((1.92, -.24, .8), (.42, -.24, 5.8), .025, "steel", 5), r((1.92, .24, .8), (.42, .24, 5.8), .025, "steel", 5)] + [r((1.92 - 1.5 * i / 15, -.24, .8 + 5 * i / 15), (1.92 - 1.5 * i / 15, .24, .8 + 5 * i / 15), .016, "steel", 4) for i in range(1, 15)]
    for (x0, y0), (x1, y1) in (((-5.6, 1.7), (-1.6, 1.7)), ((-5.6, -1.7), (-1.6, -1.7)), ((-5.6, -1.7), (-5.6, 1.7))): # a guard rail
        p += [r((x0, y0, z), (x1, y1, z), .024, "rust", 5) for z in (.95, 1.45)] + [r((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, .3), (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 1.5), .03, "rust", 5) for t in (0, .5, 1)]
    return p

def wreck(near=True): # a fishing ship aground; the bow looks along +X, and it leans
    L, n, m = 34.0, 44 if near else 18, 14 if near else 7; vs, fs = [], []
    def rib(t): # half the hull at t (0 stern, 1 bow), from the keel up
        wide = 4.3 * min(1, (.70 + t * 1.6)) * (1 - max(0, (t - .55) / .45) ** 2.1); deck = 5.2 + 2.7 * max(0, t - .45) ** 1.5 * 2.2 + .7 * max(0, .25 - t) * 2; keel = 0 + 2.6 * max(0, (t - .86) / .14) ** 2 + 1.6 * max(0, (.10 - t) / .10); pts = []
        for i in range(m + 1): a = i / m; f = math.sin(min(1, a * 1.35) * pi / 2) ** (.55 + .9 * max(0, t - .5) * 2); pts.append((wide * f * (.86 + .14 * a) + .05, keel + (deck - keel) * a ** 1.15))
        return pts
    for i in range(n + 1):
        t = i / n; q = rib(t); dent = lambda y, z: .10 * noise.noise(Vector((t * 9, z * .7, 1.0 if y > 0 else 7.0)))
        rake = lambda z: 2.6 * max(0, (t - .8) / .2) * (z / 7) ; vs += [((t - .5) * L + rake(z), -y - dent(-1, z), z) for y, z in reversed(q)] + [((t - .5) * L + rake(z), y + dent(1, z), z) for y, z in q]
    w = 2 * (m + 1); lowf, highf = [], []
    for i in range(n):
        for k in range(w - 1): f = (i * w + k, (i + 1) * w + k, (i + 1) * w + k + 1, i * w + k + 1); (lowf if m - 1 - m * .52 < k < m + 1 + m * .52 else highf).append(f)
    lowf.append(tuple(range(w)))
    p = [mesh(vs, lowf, M["rustdark"], True), mesh(vs, highf, M["oldblue"], True)]
    deckv = []; deckf = []
    for i in range(n + 1): t = i / n; y, z = rib(t)[-1]; deckv += [((t - .5) * L + 2.6 * max(0, (t - .8) / .2) * (z / 7), -y, z - .9), ((t - .5) * L + 2.6 * max(0, (t - .8) / .2) * (z / 7), y, z - .9)]
    for i in range(n): deckf.append((2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1))
    p.append(mesh(deckv, deckf, M["rust"]))
    for i in range(n): # the rim
        for s in (0, 1): a, c = [Vector(vs[(i + j) * w + (0 if s == 0 else w - 1)]) for j in (0, 1)]; p.append(rod(a, c, .09, M["rust"], 5)) if (a - c).length > .01 else 0
    p += [box((9.5, 6.4, 2.9), (-9.5, 0, 6.2), M["oldwhite"], .12, 2), box((6.4, 5.4, 2.6), (-8.6, 0, 8.9), M["oldwhite"], .12, 2), box((7.4, 6.6, .16), (-8.5, 0, 10.25), M["rust"], .03, 1), box((10.4, 7.2, .14), (-9.4, 0, 7.66), M["rust"], .03, 1)]
    p += [box((.06, .78, .95), (-5.38, y, 9.25), M["glassy"], .02, 1) for y in (-2.0, -1.0, 0, 1.0, 2.0)] + [box((.85, .06, .9), (x, s * 2.71, 9.25), M["glassy"], .02, 1) for x in (-6.4, -7.7, -9.2, -10.6) for s in (-1, 1)] + [cyl(.24, .06, (x, s * 3.22, 6.5), M["glassy"], "Y", 14) for x in (-6, -7.6, -9.2, -10.8, -12.4) for s in (-1, 1)]
    p += [cyl(1.05, 3.2, (-11.6, 0, 11.6), M["oldwhite"], "Z", 24, .05), cyl(1.08, .7, (-11.6, 0, 12.4), M["rustdark"], "Z", 24), cyl(.9, .1, (-11.6, 0, 13.2), M["grease"], "Z", 24)]
    p += [rod((-7.4, 0, 10.2), (-7.9, 0, 17.0), .14, M["rust"], 10), rod((-7.8, -1.6, 14.6), (-7.8, 1.6, 14.6), .06, M["rust"], 6), rod((3.0, 0, 5), (2.6, 0, 15.2), .20, M["rust"], 12), rod((2.9, 0, 7.2), (9.6, .8, 12.0), .11, M["rust"], 8), rod((2.9, 0, 7.2), (-3.0, -.9, 10.6), .10, M["rust"], 8), rod((2.6, 0, 15.0), (9.6, .8, 12.0), .025, M["grease"], 4), rod((2.6, 0, 15.1), (17.6, 0, 8.4), .025, M["grease"], 4), rod((2.6, 0, 15.1), (-7.9, 0, 16.8), .025, M["grease"], 4), rod((-7.9, 0, 16.9), (-16.6, 0, 6.6), .025, M["grease"], 4)]
    p += [box((3.6, 3.0, 1.0), (6.2, 0, 5.5), M["rust"], .06), box((2.0, 2.6, 1.3), (11.6, 0, 6.6), M["rustdark"], .10), cyl(.6, 2.2, (-1.2, 0, 5.4), M["rustdark"], "Y", 18, .04)]
    for i in range(12): # what is left of the railing
        x = -16 + i * 1.0
        for s in (-1, 1): p.append(rod((x, s * 3.5, 7.7), (x, s * 3.5, 8.65), .03, M["rust"], 5)) if (i * 7 + s) % 5 and x < -4.5 else 0
    p += [rod((-14.2, s * 3.5, z), (-5.0, s * 3.5, z), .028, M["rust"], 5) for s in (-1, 1) for z in (8.2, 8.65)]
    lean = Matrix.Translation((0, 0, -1.0)) @ Matrix.Rotation(-.19, 4, "X") @ Matrix.Rotation(.035, 4, "Y")
    for o in p: o.matrix_world = lean @ o.matrix_world
    vs, fs, k = [], [], 40; vs.append((0, 0, 1.0)) # mud the wind has piled against it
    for ring, (rx, ry, h) in enumerate(((14.5, 4.6, .9), (17.5, 6.6, .45), (22.5, 10.5, .0))):
        for i in range(k): a = i * 2 * pi / k; w = 1 + .16 * noise.noise(Vector((math.cos(a) * 1.7, math.sin(a) * 1.7, ring * .3))); vs.append((rx * w * math.cos(a), ry * w * math.sin(a), h + (.25 * noise.noise(Vector((math.cos(a) * 3, math.sin(a) * 3, 5))) if ring < 2 else 0)))
    for i in range(k): j = (i + 1) % k; fs += [(0, 1 + i, 1 + j)] + [(1 + c * k + i, 1 + (c + 1) * k + i, 1 + (c + 1) * k + j, 1 + c * k + j) for c in (0, 1)]
    return p + [mesh(vs, fs, M["mud"], True)]

ALL = "ruin_a ruin_b ruin_c ruin_d ruin_e ruin_f car van bus lamp_post derrick dead_tree wreck".split()
def simple(n): return n.startswith("ruin") or n in ("car", "van", "bus", "dead_tree")
made = []
for n in wanted or ALL:
    f = globals()[n]; o = join(f(), n + "_lod0"); q = join(f(False), n + "_lod1") if simple(n) else None; made.append([n, o, q])
for k in made: # the ground of Earth is painted behind everything: nothing may reach below it
    for o in k[1:]:
        if o:
            for v in o.data.vertices: v.co.z = max(v.co.z, 0.0)
sc = bpy.context.scene; bpy.ops.mesh.primitive_plane_add(size=300); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 16; w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 3; sc.render.bake.target = "VERTEX_COLORS"
for k in made:
    n = k[0]
    for o in k[1:]:
        if not o: continue
        m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
        for x in bpy.data.objects: x.hide_render = x != o and x != plane
        at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
        for v in o.data.color_attributes["Color"].data: a = .45 + .55 * v.color[0]; v.color = (a, a, a, 1)
    if not k[2]:
        q = k[1].copy(); q.data = k[1].data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q; m = q.modifiers.new("d", "DECIMATE"); m.ratio = .35; bpy.ops.object.modifier_apply(modifier="d"); k[2] = q
    print("MODEL", n, tris(k[1]), tris(k[2]), "height %.1f" % max(v.co.z for v in k[1].data.vertices))
bpy.data.objects.remove(plane)
export((OUT if not wanted else _a[1] + "/") + "earth.glb")
