# Builds assets/models/rocket.glb: the rocket that left Earth, with its tower, the ship that crossed to Mars, and what the ship to
# Titan needs once its first stage has gone: engines and opened wings. The places agree with src/app/voyage.cpp: the first stage is
# 36 m high and stands on its engines, the second stands on it. Y here is -Z there, so the white side faces the camera.
# Run: Blender -b --factory-startup -P tools/make_rocket.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
_a = sys.argv[sys.argv.index("--") + 1:]
_s = open(os.path.join(_a[0], "tools/make_launch.py")).read(); exec(compile(_s[:_s.index("\nALL = ")], "make_launch.py", "exec"))
wanted = _a[2].split(",") if len(_a) > 2 else None
R = random.Random(29); OLD = HULL
IN_THE_AIR = ("stage_one", "stage_two", "wings", "titan_engines", "titan_wings")
mat("cream", (0.62, 0.61, 0.585), 0.42, 0, 0, "round"); mat("blackpaint", (0.028, 0.028, 0.031), 0.45, 0, 0, "round"); mat("ribdark", (0.055, 0.056, 0.060), 0.55, 0.3, 0, "ribs"); mat("insul", (0.30, 0.145, 0.055), 0.85, 0, 0, "stucco")

def big(f): # the parts of make_launch.py take the radius of the hull from HULL
    def g(*a, **k):
        global HULL
        HULL = 4.5
        try: return f(*a, **k)
        finally: HULL = OLD
    g.__name__ = f.__name__; return g
def seam(z, m="steel", h=.09): return cyl(HULL + .03, h, (0, 0, z), M[m], "Z", 56)
def rivets(z, n=48): return [box((.05, .10, .10), (c * 1.0, s * 1.0, z), M["steel"], .02, 1, (0, 0, a)) for a, c, s in around(n, HULL + .02)]
def quarter(z0, z1, a0, m="blackpaint", o=.02): return [patch(a0, a0 + pi / 2, z0, z1, HULL + o, m, 12)]

@big
def stage_one():
    p = [turnabout([(0, 3.2), (4.0, 3.2), (4.35, 2.6), (4.62, 2.6), (4.62, 5.9), (4.5, 6.1), (4.5, 35.6), (0, 35.6)], "cream", 56), cyl(4.66, .5, (0, 0, 2.95), M["soot"], "Z", 56), patch(0, 2 * pi, 3.3, 5.8, 4.64, "blackpaint", 56)]
    p += nozzle(0, 0, 2.9, 1.12, 2.75) + [q for a, x, y in around(6, 2.85) for q in nozzle(x, y, 2.9, 1.12, 2.75)]
    p += [seam(z) for z in (6.2, 12.0, 17.8, 23.6, 29.4)] + rivets(6.5) + rivets(35.2) + [cyl(HULL + .02, .05, (0, 0, z), M["steelwhite"], "Z", 56) for z in (9.1, 14.9, 20.7, 26.5)]
    for k, (z0, z1) in enumerate(((6.4, 11.8), (30.0, 33.2))): p += quarter(z0, z1, k * pi / 4) + quarter(z0, z1, k * pi / 4 + pi) # painted squares: they show how it rolls
    p += [patch(0, 2 * pi, 27.2, 28.8, HULL + .03, "teamgloss", 56), patch(0, 2 * pi, 27.05, 27.15, HULL + .032, "steelwhite", 56), patch(0, 2 * pi, 28.85, 28.95, HULL + .032, "steelwhite", 56)]
    p += [turnabout([(4.5, 35.6), (4.56, 35.65), (4.56, 39.1), (4.5, 39.2), (4.3, 39.2), (4.3, 35.6)], "ribdark", 56), cyl(4.62, .22, (0, 0, 35.75), M["steel"], "Z", 56), cyl(4.62, .22, (0, 0, 39.05), M["steel"], "Z", 56)] # round the engine of the second stage
    for a, c, s in around(12, 1, .13): p += [box((.14, .5, .9), (c * 4.60, s * 4.60, 37.4), M["black"], .05, 1, (0, 0, a))] # slots where the hot gas gets out
    for a in (-1.0, -2.15, 1.3): p += cable_duct(6.2, 35.4, a)
    for a, c, s in around(4, 1, pi / 4): # fins and the fairings of the outer engines
        w = Vector((-s, c, 0)); q = lambda r, u, o=0.0: tuple(Vector((c * r, s * r, u)) + w * o)
        p += [solid([q(4.5, 2.2, -.20), q(4.5, 10.4, -.14), q(7.7, 1.6, -.05), q(7.7, 4.6, -.05), q(4.5, 2.2, .20), q(4.5, 10.4, .14), q(7.7, 1.6, .05), q(7.7, 4.6, .05)], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "tiles"), rod(q(7.7, 1.55), q(7.7, 4.65), .09, M["inox"], 8), rod(q(4.55, 10.45), q(7.7, 4.65), .08, M["inox"], 8)]
        p += [box((1.0, 1.5, 3.6), q(4.35, 4.4), M["cream"], .30, 3, (0, 0, a)), box((.5, .9, .5), q(4.55, 34.5), M["steel"], .06, 1, (0, 0, a))]
    for a, c, s in around(4, 1, 0): # grids that steer it
        k = [box((.12, 1.7, 1.7), (c * 4.66, s * 4.66, 33.9), M["steel"], .03, 1, (0, 0, a))]; w = Vector((-s, c, 0))
        for i in range(-3, 4): k += [rod(tuple(Vector((c * 4.75, s * 4.75, 33.9 + i * .26)) - w * .85), tuple(Vector((c * 4.75, s * 4.75, 33.9 + i * .26)) + w * .85), .035, M["inox"], 4), rod(tuple(Vector((c * 4.75, s * 4.75, 33.05)) + w * i * .26), tuple(Vector((c * 4.75, s * 4.75, 34.75)) + w * i * .26), .035, M["inox"], 4)]
        p += k
    return p + [b(-.25, .25, -4.56, -4.50, 18.6 + i * 1.7, 19.7 + i * 1.7, M["blackpaint"]) for i in range(3)], [] # marks for the cameras

def big_nose(t): return 4.5 * math.sqrt(max(0, 1 - t ** 2.1)) * (1 - .04 * t)
@big
def stage_two(): # the ship that crosses, with the lander inside its nose
    z0, z1, L = 3.0, 13.5, 10.2
    prof = [(0, z0 + .5), (3.6, z0 + .5), (4.1, z0), (4.5, z0), (4.5, z1)] + [(big_nose(k / 22), z1 + L * k / 22) for k in range(1, 22)] + [(big_nose(.985), z1 + L * .985), (0, z1 + L)]
    p = [turnabout(prof, "cream", 56), cyl(4.53, .8, (0, 0, z0 + .42), M["blackpaint"], "Z", 56)] + nozzle(0, 0, 3.4, 1.75, 3.3) + [q for a, x, y in around(4, 3.05, pi / 4) for q in nozzle(x, y, 3.2, .42, 1.1)]
    p += [torus_at((c * 2.6, s * 2.6, 3.45), .75, .10, "copper", 14) for a, c, s in around(4, 1)] + [torus_at((0, 0, 3.4), 3.5, .10, "silver", 40)]
    p += [seam(z) for z in (4.0, 8.9, 13.4)] + rivets(4.3) + rivets(13.1) + [cyl(HULL + .02, .05, (0, 0, 6.4), M["steelwhite"], "Z", 56)]
    p += [patch(0, 2 * pi, 11.7, 12.7, HULL + .03, "teamgloss", 56), patch(0, 2 * pi, 11.56, 11.64, HULL + .032, "steelwhite", 56), patch(0, 2 * pi, 12.76, 12.84, HULL + .032, "steelwhite", 56)]
    at = lambda a, t, o: (cos(a) * (big_nose(t) + o), sin(a) * (big_nose(t) + o), z1 + L * t)
    def cap(a0, a1, t0, t1, m, o=.03, n=10, k=8): return mesh([at(a0 + (a1 - a0) * i / n, t0 + (t1 - t0) * j / k, o) for j in range(k + 1) for i in range(n + 1)], [(j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i) for j in range(k) for i in range(n)], M[m], True)
    p += [cap(0, 2 * pi, .80, .985, "tiles", .03, 48, 8), cyl(big_nose(.45) + .03, .09, (0, 0, z1 + L * .45), M["steel"], "Z", 56)] + [cap(a - .012, a + .012, .02, .80, "steel", .02, 1, 12) for a in (0, pi)] # the nose opens in two halves
    for i in range(12): # round windows of the four, some lit
        a = .26 + i * pi / 6; c, s = cos(a), sin(a); p += [rod((c * 4.4, s * 4.4, 10.3), (c * 4.57, s * 4.57, 10.3), .46, M["steel"], 20), rod((c * 4.4, s * 4.4, 10.3), (c * 4.59, s * 4.59, 10.3), .35, M["winlit" if i % 3 else "cockpit"], 20)]
    a = -pi / 2 - .26 - pi / 6 * .5; p += [patch(a - .15, a + .15, 7.0, 9.4, HULL + .035, "steel", 4), patch(a - .125, a + .125, 7.12, 9.28, HULL + .055, "steelwhite", 4)] # the hatch
    for a, c, s in around(4, 1, pi / 4): # small engines that turn it, dishes, tanks
        w = Vector((-s, c, 0)); p += [box((.36, .9, .9), (c * 4.5, s * 4.5, 5.3), M["steel"], .08, 2, (0, 0, a))] + [cyl(.14, .30, tuple(Vector((c * 4.78, s * 4.78, 5.3 + v)) + w * u), M["nozzle"], "Z", 10, 0, .07) for u, v in ((-.25, .3), (.25, .3), (-.25, -.3), (.25, -.3))]
    for a in (-1.15, -2.0): p += cable_duct(4.2, 8.8, a)
    p += [box((.05, .05, 1.2), (cos(a) * 4.52, sin(a) * 4.52, 7.7), M["red"], 0, 1, (0, 0, a)) for a in (-.75, -2.4)]
    for s in (1, -1): p += [box((.22, 1.1, 1.1), (s * 4.55, 0, 6.6), M["steel"], .06, 2), cyl(.42, .5, (s * 4.75, 0, 6.6), M["inox"], "X", 20, .04)] # the joints of the wings
    return p + [patch(-pi / 2 + .20, -pi / 2 + .62, 4.6, 8.3, HULL + .03, "solar", 5)], []

def wing(x0, n, w, d, z, m="solar"): # panels in a row along +X and -X, in a frame, with hinges
    p = []
    for s in (1, -1):
        p += truss((s * (x0 - 1.0), 0, z), (s * (x0 + n * w), 0, z), .34, .22, "steelwhite", 5 * n, .035, 3, .016)
        for k in range(n):
            x = s * (x0 + (k + .5) * w)
            p += [box((w - .24, .07, d), (x, -.24, z), M["steelwhite"], .02, 1), box((w - .36, .05, d - .14), (x, -.285, z), M[m], 0, 1)]
            p += [box((.05, .10, d), (x - (w - .24) / 2 + (w - .24) * j / 4, -.25, z), M["steel"], 0, 1) for j in range(5)] + [box((w - .24, .10, .05), (x, -.25, z + u * d / 2), M["steel"], 0, 1) for u in (-1, 1)]
            p += [cyl(.11, .5, (x - s * w / 2, -.22, z + u * d * .32), M["inox"], "Z", 10) for u in (-1, 1)] + [rod((x - w * .4, -.18, z - d * .45), (x, 0, z), .025, M["steelwhite"], 4), rod((x + w * .4, -.18, z + d * .45), (x, 0, z), .025, M["steelwhite"], 4)]
        p += [cyl(.10, .16, (s * (x0 + n * w), -.1, z), M["red"], "Z", 10)]
    return p
def wings(): return wing(7.4, 3, 5.6, 5.6, 6.6) + [rod((s * 4.6, 0, 6.6), (s * 7.5, 0, 6.6), .16, M["inox"], 12) for s in (1, -1)], []

def tower_old(): # the launch pad on Earth: the rocket stands in the middle, 3 m up
    p = [lathe([(0, -.3), (56, -.3), (56, .12), (55.4, .16), (0, .16)], (0, 0, 0), "kerb", 96)][:0]
    p += [b(-7.4, 7.4, -13, -4.9, 0, 1.2, M["concrete"], .15), b(-7.4, 7.4, 4.9, 13, 0, 1.2, M["concrete"], .15), b(-10.2, -4.8, -4.9, 4.9, 0, 2.4, M["concrete"], .12), b(4.9, 7.4, -4.9, 4.9, 0, 1.6, M["concrete"], .12), b(-4.8, 4.9, -4.9, 4.9, .02, .12, M["scorched"])]
    p += [lathe([(6.3, .1), (6.3, 2.3), (6.0, 2.7), (5.0, 2.75), (4.8, 2.6), (4.8, 1.6)], (0, 0, 0), "concrete", 48), torus_at((0, 0, 2.85), 5.5, .11, "ring", 48)] + rail([(cos(a) * 6.15, sin(a) * 6.15) for a in [.2 + i * .42 for i in range(15)]], 2.65, 1.0, "yellow")
    for a, c, s in around(4, 1, 0): p += [box((1.1, 1.3, 2.6), (c * 5.35, s * 5.35, 3.5), M["steelred"], .08, 1, (0, 0, a)), box((.5, .9, .7), (c * 4.95, s * 4.95, 4.6), M["steel"], .06, 1, (0, 0, a)), rod((c * 6.3, s * 6.3, 2.5), (c * 5.2, s * 5.2, 4.6), .12, M["steelwhite"], 8)] # what holds it until the engines burn
    x, w, H, m = -13.0, 2.6, 64.0, "steelred"; n = 16; h = H / n
    p += [b(x - 4, x + 4, -4, 4, 0, .8, M["concrete"], .08)] + [box((.46, .46, H), (x + a * w, c * w, H / 2), M[m], .03) for a in (-1, 1) for c in (-1, 1)]
    for k in range(n):
        z0, z1 = k * h, k * h + h
        for (a, c), (d, e) in (((1, 1), (-1, 1)), ((-1, 1), (-1, -1)), ((-1, -1), (1, -1)), ((1, -1), (1, 1))): p += [rod((x + a * w, c * w, z1), (x + d * w, e * w, z1), .15, M[m], 6), rod((x + a * w, c * w, z0 if k % 2 else z1), (x + d * w, e * w, z1 if k % 2 else z0), .09, M[m], 5)]
        p += [b(x - w, x + w, -w, w, z1 - .04, z1 + .04, M["steel"])] + [rod((x + a * w, c * w, z1 + 1), (x + d * w, e * w, z1 + 1), .035, M["yellow"], 4) for (a, c), (d, e) in (((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1)), ((-1, -1), (1, -1)))]
        if k % 2: p += [box((.3, .6, .35), (x + w + .2, c * (w - .5), z1 - .5), M["flood"], .03) for c in (-1, 1)]
    p += [b(x - 1.1, x + 1.1, -1.1, 1.1, .8, H + 2.8, M["ribgrey"], .02)] + ladder(x - w - .3, 1.0, .8, H, pi, .5, "yellow") + [b(x - w - .4, x + w + .4, -w - .4, w + .4, H, H + .3, M["steel"], .03)]
    for z, g in ((17.0, .6), (37.2, .6), (48.2, 1.0)): # arms with pipes, and the bridge for the crew
        x0, x1 = x + w, -4.75 if g < 1 else -4.62; n2 = 4
        p += [b(x0, x1, -g, g, z - .14, z, M["steel"])] + [rod((x0, s * g, z + u), (x1, s * g, z + u), .08, M[m], 6) for s in (-1, 1) for u in (-1.0, 0, 1.15)] + [rod((x0 + (x1 - x0) * i / n2, s * g, z - (i % 2)), (x0 + (x1 - x0) * (i + 1) / n2, s * g, z - (i + 1) % 2), .05, M[m], 5) for s in (-1, 1) for i in range(n2)]
        if g < 1: p += tube([(x0, 0, z + .3), (x1 + .1, 0, z + .3)], .20, "silver", 10) + tube([(x0 - .6, 2.0, 1), (x0 - .6, 2.0, z + .3), (x0, 0, z + .3)], .20, "silver", 8)
        else: p += [b(x0 + .3, x1 - 2.2, -g + .04, g - .04, z + 2.4, z + 2.5, M["steelwhite"], .02), b(x1 - 2.2, x1, -1.3, 1.3, z - .05, z + 2.8, M["white"], .06), b(x1 - 1.6, x1 - .6, -1.33, 1.33, z + 1.2, z + 2.1, M["winlit"])]
    p += [rod((x, 0, H + 2.6), (x, 0, H + 11), .14, M["steel"], 8), cyl(.4, .6, (x, 0, H + 11), M["redlamp"], "Z", 10)] + truss((x, 0, H + .3), (x, 0, H + 5), 2.0, 1.2, "yellow", 4, .09, 4, .04)
    for sx in (1, -1): # floodlights on masts
        for sy in (1, -1):
            u, v = sx * 34, sy * 30; a = math.atan2(-v, -u); p += truss((u, v, 0), (u, v, 15), 1.3, .7, "steelwhite", 9, .06, 4, .026) + [b(u - 1.1, u + 1.1, v - 1.1, v + 1.1, -.05, .4, M["concretedark"], .05)]
            p += spin([b(-.15, .05, -2.2, 2.2, -.2, 1.9, M["steel"], .02)] + [box((.22, .72, .68), (.16, -1.75 + i * .875, .3 + j * .85), M["flood"], .03, 1, (0, .35, 0)) for i in range(5) for j in range(2)], a, u, v, 15.0)
    for y in (-13.3, -3.8): p += [q for q in lying(24, y, 3.3, 2.3, 12, "tankwhite", "X", "teamflat")]
    p += [lathe([(0, 0), (3.6, 0), (3.6, 7.5), (3.2, 8.4), (0, 9.4)], (26, 12, .3), "tankwhite", 40), cyl(3.64, .5, (26, 12, 6.2), M["blackpaint"], "Z", 40)] + ladder(29.8, 12, .3, 8.4, 0, .5) + tube([(26, 8.4, .8), (18, 6.0, .8), (8.0, 3.0, .8)], .28, "silver", 8) + tube([(18, -3.8, .8), (8.0, -2.5, .8)], .22, "silver", 8)
    return p, []
def tower_model(): return tower_old()
def titan_engines(): # under the fourth piece of the rocket, where the first stage was
    z = CUTS[3]; return [turnabout([(0, z - .35), (2.2, z - .35), (2.52, z + .05), (2.52, z + .2), (0, z + .2)], "soot")] + nozzle(0, 0, z - .1, .95, 2.4) + [q for a, x, y in around(3, 1.55, .5) for q in nozzle(x, y, z - .2, .5, 1.2)] + [torus_at((0, 0, z - .3), 2.1, .09, "silver", 32)], []
def titan_wings(): return wing(4.2, 3, 4.4, 4.6, 24.7) + [rod((s * 2.5, 0, 24.7), (s * 4.3, 0, 24.7), .13, M["inox"], 12) for s in (1, -1)], []

tower = tower_model; tower.__name__ = "tower"
ALL = ["stage_one", "stage_two", "wings", "tower", "titan_engines", "titan_wings"]
build(wanted or ALL, (PRE + "/" if wanted else OUT) + "rocket.glb")
