# Builds assets/models/town.glb: the buildings of the city as they would really look (the town houses are in make_real.py).
# A model here takes the place of the one with the same name in the older files, and stands on the same plot with its front
# door in the same place (see src/client/walks.cpp).
# Run: Blender -b --factory-startup -P tools/make_town.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; only = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_base.py")).read(), "make_base.py", "exec"))
R = random.Random(41)
mat("kerb", (0.36, 0.355, 0.34), 0.9, 0, 0, "concrete"); mat("stone", (0.50, 0.455, 0.37), 0.88, 0, 0, "stucco"); mat("stonepale", (0.56, 0.53, 0.46), 0.85, 0, 0, "concrete"); mat("plaster", (0.60, 0.575, 0.52), 0.9, 0, 0, "stucco"); mat("render", (0.33, 0.36, 0.365), 0.9, 0, 0, "stucco")
mat("tile", (0.27, 0.115, 0.07), 0.85, 0, 0, "slate"); mat("ribbarn", (0.24, 0.045, 0.035), 0.65, 0, 0, "ribs"); mat("asphalt", (0.075, 0.075, 0.078), 0.95, 0, 0, "soil"); mat("gritroof", (0.17, 0.168, 0.16), 0.97, 0, 0, "soil"); mat("pebbles", (0.27, 0.26, 0.24), 0.97, 0, 0, "soil")
mat("patina", (0.17, 0.33, 0.275), 0.65, 0.1, 0, "round"); mat("zinc", (0.42, 0.44, 0.45), 0.45, 0.5, 0, "round"); mat("skylight", (0.09, 0.13, 0.155), 0.08); mat("railglass", (0.20, 0.27, 0.28), 0.08); mat("hedge", (0.05, 0.085, 0.024), 0.95, 0, 0, "turf"); mat("clock", (0.80, 0.77, 0.68), 0.4, 0, 0.5); mat("black", (0.035, 0.036, 0.04), 0.45)
mat("leaveswheat", (0.43, 0.30, 0.10), 0.9, 0, 0, "leaves"); mat("leavesear", (0.56, 0.41, 0.17), 0.9, 0, 0, "leaves"); mat("leavescabbage", (0.17, 0.30, 0.13), 0.75, 0, 0, "leaves"); mat("leavesmaize", (0.20, 0.33, 0.05), 0.75, 0, 0, "leaves"); mat("leaveslettuce", (0.34, 0.47, 0.09), 0.75, 0, 0, "leaves"); mat("leavesbeet", (0.20, 0.13, 0.075), 0.75, 0, 0, "leaves"); mat("wheatbed", (0.26, 0.175, 0.062), 0.97, 0, 0, "soil"); mat("leavesred", (0.42, 0.045, 0.05), 0.8, 0, 0, "leaves"); mat("leavesgold", (0.55, 0.36, 0.05), 0.8, 0, 0, "leaves"); mat("straw", (0.40, 0.29, 0.11), 0.95, 0, 0, "soil"); mat("carglass", (0.02, 0.026, 0.032), 0.05); mat("ore", (0.20, 0.085, 0.05), 0.97, 0, 0, "soil"); mat("cable2", (0.03, 0.03, 0.035), 0.5); mat("porcelain", (0.19, 0.075, 0.05), 0.25)
T = G

# ---- parts --------------------------------------------------------------------------------------------
def spin(p, a, x=0.0, y=0.0, z=0.0): # turns parts about the upright axis, then moves them
    q = Matrix.Translation((x, y, z)) @ Matrix.Rotation(a, 4, "Z")
    for o in p: o.matrix_basis = q @ o.matrix_basis
    return p
def yard(h, top="paving", edge=.32): return [b(-h, h, -h, h, -2.0, T - .03, M["kerb"], .05), b(-h + edge, h - edge, -h + edge, h - edge, T - .08, T, M[top])]
def frame(h, m, t=.055, x=-.13): y0, y1, z0, z1 = h; return [b(x - .05, x + .03, *k, M[m]) for k in ((y0, y0 + t, z0, z1), (y1 - t, y1, z0, z1), (y0, y1, z0, z0 + t), (y0, y1, z1 - t, z1))]
def pane(h, lit=None, x=-.13): return b(x - .035, x - .012, *h, M["winlit" if (R.random() < .5 if lit is None else lit) else "win"])
# What fills an opening (y0, y1, z0, z1) of a wall that looks along +X at x = 0
def oldwin(h): return sash(1, 0, h, "stonepale")
def newwin(h, cols=0, m="black"): # dark aluminium, set deep in the wall
    y0, y1, z0, z1 = h; n = cols or max(1, round((y1 - y0) / .8)); return [pane(h)] + frame(h, m) + [b(-.18, -.105, y0 + (y1 - y0) * i / n - .025, y0 + (y1 - y0) * i / n + .025, z0, z1, M[m]) for i in range(1, n)] + [b(-.10, .05, y0 - .04, y1 + .04, z0 - .06, z0, M["zinc"])]
def gridwin(h): # a factory window of many small panes
    y0, y1, z0, z1 = h; n, k = round((y1 - y0) / .32), round((z1 - z0) / .42)
    return [pane(h)] + frame(h, "black", .05) + [b(-.16, -.12, y0 + (y1 - y0) * i / n - .012, y0 + (y1 - y0) * i / n + .012, z0, z1, M["black"]) for i in range(1, n)] + [b(-.16, -.12, y0, y1, z0 + (z1 - z0) * i / k - .012, z0 + (z1 - z0) * i / k + .012, M["black"]) for i in range(1, k)] + [b(-.10, .07, y0 - .1, y1 + .1, z0 - .12, z0, M["stonepale"], .01), b(-.2, .03, y0 - .12, y1 + .12, z1, z1 + .22, M["stonepale"], .01)]
def leafdoor(m="doorgreen", two=False, light=.5, surround="stonepale"):
    def f(h):
        y0, y1, z0, z1 = h; zt = z1 - light; p = frame((y0, y1, z0 - .05, z1), "timber", .07) + [b(-.19, -.14, y0 + .07, y1 - .07, z0, zt - .04, M[m], .008), b(-.18, -.09, y0, y1, zt - .04, zt + .04, M["timber"])]
        if light: p.append(b(-.17, -.145, y0 + .06, y1 - .06, zt + .04, z1 - .06, M["winlit"]))
        ks = [(y0 + .07, (y0 + y1) / 2 - .012), ((y0 + y1) / 2 + .012, y1 - .07)] if two else [(y0 + .07, y1 - .07)]
        for a, c in ks: p += [b(-.145, -.12, a + .10, c - .10, z0 + u, z0 + v, M[m], .01) for u, v in ((.18, .85), (1.02, zt - z0 - .2))]
        if two: p.append(b(-.142, -.135, ks[0][1], ks[1][0], z0, zt - .05, M["black"]))
        q = ks[0][1] - .06; p.append(b(-.13, -.07, q - .02, q + .02, z0 + .95, z0 + 1.12, M["yellow"]))
        return p + [b(-.2, .05, y0 - .16, y0, z0 - .05, z1, M[surround], .01), b(-.2, .05, y1, y1 + .16, z0 - .05, z1, M[surround], .01), b(-.2, .08, y0 - .2, y1 + .2, z1, z1 + .2, M[surround], .012)]
    return f
def gate(h): # a sectional door of steel, with a row of windows
    y0, y1, z0, z1 = h; n = round((z1 - z0) / .55); s = (z1 - z0) / n; p = [b(-.16, -.10, y0, y1, z0 + k * s, z0 + (k + 1) * s - .018, M["ribgrey" if k != 2 else "grey"]) for k in range(n)]; j = round((y1 - y0 - .3) / .55)
    p += [b(-.105, -.088, y0 + .2 + (y1 - y0 - .4) * i / j + .05, y0 + .2 + (y1 - y0 - .4) * (i + 1) / j - .05, z0 + 2 * s + .12, z0 + 3 * s - .14, M["winlit" if R.random() < .6 else "win"]) for i in range(j)]
    return p + [b(-.2, .04, y0 - .10, y0, z0, z1 + .1, M["steel"], .01), b(-.2, .04, y1, y1 + .10, z0, z1 + .1, M["steel"], .01), b(-.2, .05, y0 - .1, y1 + .1, z1, z1 + .12, M["steel"], .01)] + [b(.041, .052, a, c, z0, z0 + 1.0, M["markyellow"]) for a, c in ((y0 - .095, y0 - .005), (y1 + .005, y1 + .095))]
def shop(h): y0, y1, z0, z1 = h; n = 3; return [pane((y0, y1, z0 + .3, z1), True), b(-.18, -.10, y0, y1, z0, z0 + .32, M["black"], .01)] + frame((y0, y1, z0 + .3, z1), "black", .06) + [b(-.18, -.09, y0 + (y1 - y0) * i / n - .03, y0 + (y1 - y0) * i / n + .03, z0 + .3, z1, M["black"]) for i in range(1, n)] + [b(-.18, -.10, y0, y1, z1 - .5, z1 - .45, M["black"])]
def walls(x0, x1, y0, y1, z0, z1, m, holes={}, fit=newwin): # four walls; holes of a side: (y0, y1, z0, z1[, what fills it]) from its middle, seen from outside to the left
    p = []
    for s, a in (("+x", 0), ("+y", pi / 2), ("-x", pi), ("-y", -pi / 2)):
        w = (y1 - y0 if s[1] == "x" else x1 - x0 - .02) / 2; hs = holes.get(s, []); at = ((x1 if s == "+x" else x0), (y0 + y1) / 2) if s[1] == "x" else ((x0 + x1) / 2, y1 if s == "+y" else y0)
        p += spin(facade(m, 1, 0, -w, w, z0, z1, [h[:4] for h in hs]) + [q for h in hs for q in (h[4] if len(h) > 4 else fit)(h[:4])], a, *at)
    return p
def ringbox(x0, x1, y0, y1, z0, z1, t, m, bev=.01): return [b(x0, x1, y0, y0 + t, z0, z1, M[m], bev), b(x0, x1, y1 - t, y1, z0, z1, M[m], bev), b(x0, x0 + t, y0 + t, y1 - t, z0, z1, M[m], bev), b(x1 - t, x1, y0 + t, y1 - t, z0, z1, M[m], bev)]
def raker(a, c, y, m, wide=.10, high=.20): # a board along the slope of a gable, from a to c, both (x, z)
    d = Vector((c[0] - a[0], 0, c[1] - a[1])); o = box((d.length, wide, high), ((a[0] + c[0]) / 2, y, (a[1] + c[1]) / 2), M[m], 0); o.rotation_euler = (0, -math.atan2(d.z, d.x), 0); return o
def roof(w, d, h, m, wall, over=.35, end=.28, trim="timber", gutter=True): # two slopes, the ridge along Y, over a body w wide and d long, from z = 0
    k = 2 * h / w; X, Y = w / 2 + over, d / 2 + end; u = .11; p = []
    if wall: p.append(mesh([(-w / 2, -d / 2 + .01, -.02), (w / 2, -d / 2 + .01, -.02), (0, -d / 2 + .01, h), (-w / 2, d / 2 - .01, -.02), (w / 2, d / 2 - .01, -.02), (0, d / 2 - .01, h)], [(0, 1, 2), (5, 4, 3), (0, 3, 4, 1)], M[wall]))
    for s in (1, -1):
        v = [(s * X, -Y, u - over * k), (s * X, Y, u - over * k), (0, Y, h + u), (0, -Y, h + u)]; v += [(a, c, e - .10) for a, c, e in v]
        p.append(mesh(v, [f if s > 0 else f[::-1] for f in ((0, 1, 2, 3), (7, 6, 5, 4), (4, 5, 1, 0), (0, 3, 7, 4), (1, 5, 6, 2))], M[m]))
        for y in (-Y, Y): p.append(raker((s * X, u - over * k - .08), (0, h + u - .08), y, trim, .06))
        if gutter: p.append(cyl(.075, 2 * Y - .05, (s * (X + .05), 0, u - over * k - .06), M["lead"], "Y", 8))
    return p + [cyl(.085, 2 * Y, (0, 0, h + u + .01), M["lead"], "Y", 8)]
def hip(w, d, h, m, over=.3): # four slopes, the ridge along Y
    X, Y, r = w / 2 + over, d / 2 + over, d / 2 - w / 2; v = [(-X, -Y, 0), (X, -Y, 0), (X, Y, 0), (-X, Y, 0), (0, -r, h), (0, r, h)]
    return [mesh(v, [(0, 1, 4), (1, 2, 5, 4), (2, 3, 5), (3, 0, 4, 5), (3, 2, 1, 0)], M[m])] + [rod(v[a], v[c], .06, M["lead"], 6) for a, c in ((0, 4), (1, 4), (2, 5), (3, 5), (4, 5))]
def flatroof(x0, x1, y0, y1, z, cope="stonepale", low=.35): return [b(x0 + .2, x1 - .2, y0 + .2, y1 - .2, z - low - .1, z - low, M["gritroof"])] + ringbox(x0 - .06, x1 + .06, y0 - .06, y1 + .06, z, z + .10, .36, cope)
def quoins(x0, x1, y0, y1, z0, z1, m="stonepale", n=.40):
    p = []
    for i in range(int((z1 - z0) / n)):
        z = z0 + i * n; a, c = (.52, .32) if i % 2 else (.32, .52)
        for sx, x in ((1, x1), (-1, x0)):
            for sy, y in ((1, y1), (-1, y0)): p.append(b(min(x + sx * .035, x - sx * a), max(x + sx * .035, x - sx * a), min(y + sy * .035, y - sy * c), max(y + sy * .035, y - sy * c), z + .012, z + n - .012, M[m]))
    return p
def cornice(x0, x1, y0, y1, z, m="stonepale", teeth=True):
    p = [b(x0 - o, x1 + o, y0 - o, y1 + o, z + a, z + c, M[m], .01) for o, a, c in ((.08, 0, .12), (.16, .22, .32), (.28, .32, .44))] + [b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, z + .1, z + .24, M[m])]
    if teeth: p += [b(x1 + .04, x1 + .15, y - .06, y + .06, z + .12, z + .22, M[m]) for y in [y0 + .1 + i * .3 for i in range(int((y1 - y0) / .3))]] + [b(x - .06, x + .06, min(y, y + s * .1), max(y, y + s * .1), z + .12, z + .22, M[m]) for s, y in ((1, y1 + .04), (-1, y0 - .04)) for x in [x0 + .1 + i * .3 for i in range(int((x1 - x0) / .3))]]
    return p
def pillar(x, y, z, h, r=.18, m="stonepale"): return [lathe([(r * 1.32, .10), (r * 1.36, .16), (r * 1.12, .22), (r * 1.02, .27), (r, .34), (r * .97, h * .45), (r * .84, h - .30), (r * .94, h - .27), (r * .86, h - .23), (r * 1.18, h - .12)], (x, y, z), m, 18), b(x - r * 1.45, x + r * 1.45, y - r * 1.45, y + r * 1.45, z, z + .11, M[m]), b(x - r * 1.35, x + r * 1.35, y - r * 1.35, y + r * 1.35, z + h - .13, z + h, M[m])]
def portico(x, w, z, h, out, n=4, m="stonepale"): # columns, beam and pediment in front of a wall at x
    p = [q for i in range(n) for q in pillar(x + out - .3, -w / 2 + .3 + (w - .6) * (i + (0 if i < n / 2 else 0)) / (n - 1), z, h, .18, m)] + [b(x - .02, x + out, -w / 2, w / 2, z + h, z + h + .38, M[m], .012), b(x - .02, x + out + .1, -w / 2 - .1, w / 2 + .1, z + h + .38, z + h + .48, M[m], .012)]
    k = w * .17; p += [mesh([(x, -w / 2, z + h + .47), (x, w / 2, z + h + .47), (x, 0, z + h + .47 + k), (x + out - .16, -w / 2, z + h + .47), (x + out - .16, w / 2, z + h + .47), (x + out - .16, 0, z + h + .47 + k)], [(3, 4, 5), (2, 1, 0)], M["stone"])]
    e = w / 2 + .16
    for s in (1, -1):
        v = [(x - .02, s * e, z + h + .46), (x + out + .12, s * e, z + h + .46), (x + out + .12, 0, z + h + .62 + k), (x - .02, 0, z + h + .62 + k)]; v += [(a, c, d + .12) for a, c, d in v]; p.append(mesh(v, [f if s < 0 else f[::-1] for f in ((4, 5, 6, 7), (3, 2, 1, 0), (0, 1, 5, 4), (1, 2, 6, 5), (0, 4, 7, 3))], M[m]))
    return p + [b(x, x + out + .1 + i * .32, -w / 2 - .12 - i * .1, w / 2 + .12 + i * .1, T - .1, z - i * (z - T) / 3, M["stonepale"], .01) for i in range(3)]
def growth(x, y, z, h, r, m="leaves"): # a tree with fewer, larger leaves than tree(): a city has many
    top = Vector((x + R.uniform(-.15, .15), y + R.uniform(-.15, .15), z + h * .55)); p = [rod((x, y, z - .1), top, .085, M["bark"], 6)]
    for i in range(5):
        a = i * 1.257 + R.random(); q = top + Vector((cos(a) * r * .55, sin(a) * r * .55, h * R.uniform(.08, .28))); p += [rod(top - Vector((0, 0, h * R.uniform(0, .15))), q, .035, M["bark"], 4), leafage(q, 88, .185, M[m], r * .68, .85, .15)]
    return p + [leafage((top.x, top.y, z + h - r * .55), 150, .185, M[m], r * .82, .9, .15)]
def hedge(x0, x1, y0, y1, h): # a clipped hedge: a dark core with leaves all over it
    p = [b(x0 + .07, x1 - .07, y0 + .07, y1 - .07, T - .02, T + h - .06, M["hedge"])]; vs, fs, ns = [], [], []; dx, dy = x1 - x0, y1 - y0; top, sx, sy = dx * dy, dy * h, dx * h
    for _ in range(int((top + 2 * sx + 2 * sy) * 13)):
        u = R.random() * (top + 2 * sx + 2 * sy)
        if u < top: q, n = Vector((R.uniform(x0, x1), R.uniform(y0, y1), T + h)), Vector((0, 0, 1))
        elif u < top + 2 * sx: s = 1 if R.random() < .5 else -1; q, n = Vector((x1 if s > 0 else x0, R.uniform(y0, y1), T + R.uniform(.03, h))), Vector((s, 0, 0))
        else: s = 1 if R.random() < .5 else -1; q, n = Vector((R.uniform(x0, x1), y1 if s > 0 else y0, T + R.uniform(.03, h))), Vector((0, s, 0))
        q += n * R.uniform(-.09, .02); t = (n + Vector((R.gauss(0, .5), R.gauss(0, .5), R.gauss(.2, .5)))).normalized(); e = t.orthogonal().normalized(); e = Matrix.Rotation(R.random() * 6.28, 3, t) @ e; f = t.cross(e); g = R.uniform(.10, .17); k = len(vs)
        vs += [q - e * g, q - f * g * .6, q + e * g, q + f * g * .6]; fs += [(k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 1, k)]; ns += [(n * .8 + Vector((0, 0, .4))).normalized()] * 4
    o = mesh(vs, fs, M["leaves"]); o.data.normals_split_custom_set_from_vertices(ns); return p + [o]
def flowers(x0, x1, y0, y1): # a bed of flowers between low stones
    p = [b(x0, x1, y0, y1, T - .02, T + .07, M["earth"])] + ringbox(x0 - .06, x1 + .06, y0 - .06, y1 + .06, T - .02, T + .12, .08, "stonepale", 0); n = max(1, round((x1 - x0) / .38)); k = max(1, round((y1 - y0) / .38))
    for i in range(n):
        for j in range(k): x, y = x0 + (x1 - x0) * (i + .5) / n, y0 + (y1 - y0) * (j + .5) / k; p += [leafage((x, y, T + .17), 13, .10, M["leaves2"], .19, .7, .2), leafage((x, y, T + .27), 7, .065, M[("leavesred", "leavesgold")[(i + j) % 2]], .17, .5, .4)]
    return p
def bench(x, y, a): return spin([b(-.02 + k * .13, .09 + k * .13, -.8, .8, .42, .46, M["wood1"]) for k in range(3)] + [b(-.09, -.05, -.8, .8, .58 + k * .16, .69 + k * .16, M["wood1"]) for k in range(2)] + [b(-.10, .38, s * .6 - .025, s * .6 + .025, z0, z1, M["black"]) for s in (-1, 1) for z0, z1 in ((.37, .42),)] + [b(k, k + .05, s * .6 - .025, s * .6 + .025, 0, z, M["black"]) for s in (-1, 1) for k, z in ((-.10, .84), (.33, .40))], a, x, y, T)
def parklamp(x, y, h=3.1): return [cyl(.11, .22, (x, y, T + .1), M["black"], "Z", 10, 0, .08), cyl(.05, h, (x, y, T + h / 2), M["black"], "Z", 8, 0, .036), cyl(.10, .30, (x, y, T + h + .12), M["lampwarm"], "Z", 8, 0, .14), cyl(.20, .10, (x, y, T + h + .32), M["black"], "Z", 8, 0, .05), cyl(.12, .04, (x, y, T + h - .04), M["black"], "Z", 8)]
def bollard(x, y): return [cyl(.09, .85, (x, y, T + .42), M["markyellow"], "Z", 10, .02), cyl(.093, .12, (x, y, T + .62), M["black"], "Z", 10)]
def car(x, y, a, m): # a family car, 4.1 m long
    def solid(pts, w0, w1, mm, bev): n = len(pts); lo = min(z for _, z in pts); hi = max(z for _, z in pts); v = [(px, s * (w0 + (w1 - w0) * (z - lo) / (hi - lo)), z) for s in (-1, 1) for px, z in pts]; return mesh(v, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i + n, (i + 1) % n + n, (i + 1) % n, i) for i in range(n)], mm, False, bev)
    p = [solid([(-2.02, .30), (2.0, .30), (2.05, .52), (1.98, .74), (1.05, .90), (-1.72, .95), (-2.05, .88)], .88, .80, M[m], .045), solid([(-1.70, .92), (1.02, .88), (.28, 1.38), (-1.22, 1.42)], .78, .60, M["carglass"], .03), solid([(-1.30, 1.38), (.32, 1.35), (.20, 1.45), (-1.18, 1.48)], .62, .56, M[m], .02)]
    for s in (-1, 1):
        for q in (-1.28, 1.28): p += [cyl(.32, .20, (q, s * .80, .32), M["rubber"], "Y", 18, .03), cyl(.20, .22, (q, s * .80, .32), M["steel"], "Y", 12)]
        p += [box((.06, .34, .13), (2.0, s * .60, .66), M["lampwarm"], .02), box((.05, .30, .14), (-2.05, s * .62, .78), M["red"], .02), box((.10, .16, .10), (.62, s * .90, .98), M[m], .02), raker((.96, .90), (.26, 1.40), s * .70, m, .05, .05), raker((-1.68, .94), (-1.20, 1.44), s * .69, m, .05, .06), b(-.36, -.30, s * .69 - .03, s * .69 + .03, .92, 1.4, M[m]), b(-1.9, 1.9, s * .86 - .02, s * .86 + .02, .30, .36, M["rubber"])]
    return spin(p + [b(1.98, 2.06, -.42, .42, .42, .60, M["rubber"])], a, x, y, T)
def chimney(x, y, z0, z1, m="brick", pots=2): return [b(x - .32, x + .32, y - .42, y + .42, z0, z1, M[m]), b(x - .39, x + .39, y - .49, y + .49, z1, z1 + .12, M["stonepale"], .02)] + [cyl(.11, .38, (x, y - .2 + i * .4, z1 + .30), M["pot"], "Z", 12, 0, .085) for i in range(pots)]
def rail_fence(a, c): # posts and two rails of wood
    a, c = Vector(a), Vector(c); d = c - a; n = max(1, round(d.length / 1.6)); return [q for i in range(n + 1) for e in [a + d * i / n] for q in [b(e.x - .05, e.x + .05, e.y - .05, e.y + .05, T - .1, T + 1.0, M["wood" + str(i % 3)])]] + [rod((a.x, a.y, T + z), (c.x, c.y, T + z), .035, M["wood0"], 5) for z in (.42, .82)]
def picket(y0, y1, x): n = max(2, round((y1 - y0) / .16)); return [b(x - .012, x + .012, y0 + (y1 - y0) * (i + .5) / n - .042, y0 + (y1 - y0) * (i + .5) / n + .042, T, T + .82, M["timber"]) for i in range(n)] + [b(x - .05, x - .012, y0, y1, T + z, T + z + .07, M["timber"]) for z in (.2, .58)] + [b(x - .05, x + .05, y - .05, y + .05, T, T + .95, M["timber"]) for y in (y0, y1)]
def arcband(r, a0, a1, w, d, m, at, yaw, n=12): # a strip along a circle that stands upright
    v = [(rr * cos(a0 + (a1 - a0) * i / n), s * w / 2, rr * sin(a0 + (a1 - a0) * i / n)) for s, rr in ((-1, r), (-1, r + d), (1, r + d), (1, r)) for i in range(n + 1)]; k = n + 1
    return spin([mesh(v, [((j + 1) % 4 * k + i, (j + 1) % 4 * k + i + 1, j * k + i + 1, j * k + i) for i in range(n) for j in range(4)], M[m])], yaw, *at)
def clock(x, y, z, a): return spin([cyl(.60, .10, (.02, 0, 0), M["stonepale"], "X", 28, .02), cyl(.52, .05, (.06, 0, 0), M["clock"], "X", 28), box((.02, .045, .36), (.095, 0, .15), M["black"]), box((.02, .28, .05), (.095, .12, 0), M["black"])] + [box((.02, .03, .09), (.09, .43 * sin(i * pi / 6), .43 * cos(i * pi / 6)), M["black"], 0, 1, (-i * pi / 6, 0, 0)) for i in range(12)], a, x, y, z)

# ---- homes --------------------------------------------------------------------------------------------
def villa(y, wall, tiles, door, front):
    x0, x1, w, d = -4.5, .7, 5.2, 5.0; e = T + 5.25; g, u = (T + 1.15, T + 2.65), (T + 3.75, T + 5.0)
    hx = [(-.52, .52, T + .36, T + 2.85, leafdoor(door)), (-.45, .45, *u), (-2.25, -1.05, *u), (1.05, 2.25, *u), (-2.2, -1.0, *g)] + ([] if front else [(1.0, 2.2, *g)])
    p = walls(x0, x1, y - d / 2, y + d / 2, T - .1, e, wall, {"+x": hx, "-x": [(-2.1, -.2, T + .3, T + 2.5, lambda h: newwin(h, 2, "timber")), (.9, 2.0, *g), (-1.9, -.8, *u), (.8, 1.9, *u)], "+y": [(-1.6, -.5, *g), (-1.6, -.5, *u), (.8, 1.7, *u)], "-y": [(.5, 1.6, *g), (.5, 1.6, *u), (-1.7, -.8, *u)]}, oldwin)
    p += [b(x0 - .04, x1 + .04, y - d / 2 - .04, y + d / 2 + .04, T - .1, T + .30, M["stonepale"], .01), b(x1 - .03, x1 + .03, y - d / 2, y + d / 2, T + 3.12, T + 3.26, M["stonepale"])]
    p += spin(roof(d, w, 2.1, tiles, wall), pi / 2, (x0 + x1) / 2, y, e) if front else spin(roof(w, d, 1.95, tiles, wall), 0, (x0 + x1) / 2, y, e)
    p += chimney(x0 + 1.3, y + (1.2 if y > 0 else -1.2), e + .3, e + 2.75) + [b(x1, x1 + .75, y - .8, y + .8, T - .1, T + .33, M["stonepale"], .012), b(x1 + .75, x1 + 1.08, y - .8, y + .8, T - .1, T + .17, M["stonepale"], .012), b(x1, x1 + .02, y + .78, y + 1.0, T + 1.85, T + 2.07, M["team"])]
    p += spin(roof(1.9, 1.05, .55, tiles, "timber", .10, .06, "timber", False), pi / 2, x1 + .52, y, T + 3.0) + [b(x1 + .82, x1 + .94, y + s * .74 - .06, y + s * .74 + .06, T + .3, T + 3.0, M["timber"]) for s in (-1, 1)] # porch
    if front: # a bay window
        c = y + 1.65; p += [b(x1, x1 + .72, c - .85, c + .85, T - .1, T + 1.0, M[wall]), b(x1, x1 + .66, c - .78, c + .78, T + 1.0, T + 2.75, M["winlit"]), b(x1, x1 + .80, c - .93, c + .93, T + 2.75, T + 2.95, M["timber"], .01), b(x1, x1 + .74, c - .87, c + .87, T + 2.95, T + 3.05, M["lead"], .02), b(x1, x1 + .78, c - .91, c + .91, T + .95, T + 1.05, M["stonepale"], .01)] + [b(x1 + .62, x1 + .71, c + k - .045, c + k + .045, T + 1.0, T + 2.75, M["timber"]) for k in (-.77, -.26, .26, .77)] + [b(x1 + k, x1 + k + .08, c + s * .80 - .03, c + s * .80 + .03, T + 1.0, T + 2.75, M["timber"]) for s in (-1, 1) for k in (.0, .32)] + [b(x1 + .64, x1 + .70, c - .8, c + .8, T + 2.2, T + 2.26, M["timber"])]
    return p + pipe_down(x1 + .09, y - d / 2 + .15, T, e - .3) + pipe_down(x0 - .09, y + d / 2 - .15, T, e - .3)
def home_villas(): # two family houses with gardens
    p = [b(-7.5, 7.5, -7.5, 7.5, -2.0, T - .03, M["kerb"], .05), b(-7.15, 7.15, -7.15, 7.15, T - .06, T, M["turf"])] + villa(-3.5, "brick", "slate", "doorred", True) + villa(3.5, "plaster", "tile", "doorgreen", False)
    p += [b(1.7, 7.48, y - .55, y + .55, T - .05, T + .025, M["paving"]) for y in (-3.5, 3.5)] + [b(.75, 7.48, -.98, .98, T - .05, T + .02, M["asphalt"]), b(-7.0, -4.55, -5.6, -1.9, T - .05, T + .03, M["paving"]), b(-7.0, -4.55, 1.9, 5.6, T - .05, T + .03, M["paving"])] + car(3.7, 0, 0, "teamcar")
    p += growth(4.6, -5.6, T, 4.2, 1.25) + growth(4.7, 5.6, T, 3.5, 1.05, "leaves2") + growth(-5.9, .1, T, 4.8, 1.4, "leaves2")
    p += hedge(-7.2, 6.9, -7.2, -6.7, 1.15) + hedge(-7.2, 6.9, 6.7, 7.2, 1.15) + hedge(-7.2, -6.72, -6.7, 6.7, 1.5)
    for s in (-1, 1): p += picket(*sorted((s * 1.15, s * 2.85)), 7.1) + picket(*sorted((s * 4.15, s * 6.6)), 7.1) + flowers(.95 if s > 0 else 1.6, 2.2, *sorted((s * 4.5, s * 5.9))) + [cyl(.55, .05, (-5.8, s * 3.6, T + .72), M["wood1"], "Z", 18), cyl(.05, .7, (-5.8, s * 3.6, T + .35), M["black"], "Z", 8)] + [box((.42, .42, .06), (-5.8 + q, s * 3.6 + r, T + .44), M["wood2"], .01) for q, r in ((0, .85), (0, -.85))]
    return p + parklamp(6.75, 1.35, 2.5), []
def home_flats(): # five floors with balconies over two shops
    x0, x1, y0, y1 = -5.3, 2.7, -5.3, 5.3; h = T + 13.5; p = yard(7.5); fz = [T + .45 + k * 2.55 for k in range(5)]
    p += walls(x0 - .04, x1 + .04, y0 - .04, y1 + .04, T - .1, T + 2.98, "brickdark", {"+x": [(-5.0, -1.55, T + .1, T + 2.5, shop), (1.55, 5.0, T + .1, T + 2.5, shop), (-.75, .75, T + .08, T + 2.6, leafdoor("black", True, .45))], "-x": [(-.55, .55, T + .1, T + 2.3, leafdoor("doorgreen", False, 0)), (2.4, 4.2, T + 1.2, T + 2.3), (-4.2, -2.4, T + 1.2, T + 2.3)], "+y": [(-3.0, -1.4, T + 1.3, T + 2.3), (1.0, 2.6, T + 1.3, T + 2.3)], "-y": [(-2.6, -1.0, T + 1.3, T + 2.3), (1.4, 3.0, T + 1.3, T + 2.3)]})
    front, back, left, right = [], [], [], []
    for z in fz[1:]: front += [(-4.55, -2.25, z + .08, z + 2.1), (2.25, 4.55, z + .08, z + 2.1), (-.45, .45, z + .8, z + 2.1)]; back += [(-4.3, -2.7, z + .85, z + 2.1), (2.7, 4.3, z + .85, z + 2.1), (-.4, .4, z + .2, z + 1.5)]; left += [(-2.9, -1.6, z + .85, z + 2.1), (.9, 2.2, z + .85, z + 2.1)]; right += [(-2.2, -.9, z + .85, z + 2.1), (1.6, 2.9, z + .85, z + 2.1)]
    p += walls(x0, x1, y0, y1, T + 2.98, h, "plaster", {"+x": front, "-x": back, "+y": left, "-y": right}) + flatroof(x0, x1, y0, y1, h, "zincflat", .5)
    p += [b(x0 - .03, x1 + .03, y0 - .03, y1 + .03, z - .10, z + .02, M["stonepale"]) for z in fz[2:]] + [b(x0 - .07, x1 + .07, y0 - .07, y1 + .07, T + 2.92, T + 3.08, M["stonepale"], .01)]
    p += [b(x1, x1 + .05, s * (.60 + k * .13) - .045, s * (.60 + k * .13) + .045, T + 3.1, h - .12, M["wood" + str(k % 3)]) for s in (-1, 1) for k in range(8)] # strips of wood up the stairs
    for i, z in enumerate(fz[1:]):
        for s in (-1, 1):
            c = s * 3.4; X = x1 + 1.35; p += [b(x1, X, c - 1.65, c + 1.65, z - .14, z + .03, M["stonepale"], .012), b(X - .05, X - .035, c - 1.58, c + 1.58, z + .10, z + .95, M["railglass"]), b(X - .07, X - .015, c - 1.63, c + 1.63, z + .97, z + 1.02, M["black"])] + [b(x1, X - .05, c + q * 1.62 - .02, c + q * 1.62 + .02, z + .97, z + 1.02, M["black"]) for q in (-1, 1)] + [b(x1 + .05, X - .08, c + q * 1.62 - .008, c + q * 1.62 + .008, z + .10, z + .95, M["railglass"]) for q in (-1, 1)] + [b(X - .065, X - .02, c + q - .02, c + q + .02, z, z + 1.0, M["black"]) for q in (-1.6, -.53, .53, 1.6)]
            if (i + (s > 0)) % 2: p += [b(X - .42, X - .14, c - 1.4, c - .2, z + .03, z + .33, M["wood1"], .01), leafage((X - .28, c - 1.1, z + .5), 22, .10, M["leaves2"], .25), leafage((X - .28, c - .55, z + .5), 22, .10, M["leaves"], .25), leafage((X - .26, c - .8, z + .62), 9, .07, M["leavesred"], .28)]
            else: p += [cyl(.30, .04, (x1 + .7, c + .6, z + .68), M["timber"], "Z", 14), cyl(.03, .65, (x1 + .7, c + .6, z + .35), M["black"], "Z", 6), box((.42, .42, .05), (x1 + .65, c - .1, z + .45), M["black"], .01), box((.42, .05, .45), (x1 + .65, c - .3, z + .68), M["black"], .01)]
    for s in (-1, 1): # sign and awning of the shops
        o = box((1.25, 3.7, .05), (x1 + .62, s * 3.28, T + 2.44), M["teamplain"], 0); o.rotation_euler = (0, .33, 0); p += [o, b(x1 + 1.18, x1 + 1.21, s * 3.28 - 1.85, s * 3.28 + 1.85, T + 2.03, T + 2.24, M["teamplain"]), b(x1 + .04, x1 + .10, s * 3.28 - 1.8, s * 3.28 + 1.8, T + 2.64, T + 2.90, M["black"], .01)]
    p += [b(x1, x1 + 1.2, -1.05, 1.05, T + 2.72, T + 2.86, M["black"], .02), b(x1 + .05, x1 + .85, -1.0, 1.0, T - .05, T + .08, M["stonepale"], .01), b(x1 + .05, x1 + .07, .98, 1.22, T + 1.5, T + 1.74, M["team"])]
    # On the roof: the head of the stairs, solar cells, air conditioners, pipes
    r = h - .5; p += walls(-3.8, -.9, -1.4, 1.4, r, r + 2.35, "render", {"+x": [(-.45, .45, r + .02, r + 2.0, leafdoor("doorgreen", False, 0, "render"))]}) + [b(-3.95, -.72, -1.55, 1.55, r + 2.35, r + 2.48, M["zincflat"], .015)]
    for s in (-1, 1):
        for i in range(2):
            for j in range(2): o = box((1.7, 1.05, .04), (-.6 + i * 1.95, s * (2.35 + j * 1.15), r + .52), M["solar"], 0); o.rotation_euler = (0, .30, 0); f = box((1.76, 1.11, .03), (-.6 + i * 1.95, s * (2.35 + j * 1.15), r + .497), M["steel"], 0); f.rotation_euler = (0, .30, 0); p += [o, f] + [rod((-.6 + i * 1.95 + q, s * (2.35 + j * 1.15), r), (-.6 + i * 1.95 + q, s * (2.35 + j * 1.15), r + .5 - q * .3), .025, M["steel"], 5) for q in (-.6, .6)]
        p += [b(-4.6, -3.4, s * 3.3 - .5, s * 3.3 + .5, r, r + .85, M["white"], .02)] + fan(-4.0, s * 3.3, r + .85, .40) + [cyl(.09, .7, (-2.6, s * 2.3, r + .35), M["lead"], "Z", 10)]
        p += pipe_down(x0 - .08, s * 1.9, T + 3, h - .4) + growth(5.6, s * 4.7, T, 4.6, 1.3, "leaves" if s > 0 else "leaves2") + ringbox(5.0, 6.2, s * 4.7 - .6, s * 4.7 + .6, T - .02, T + .30, .12, "stonepale") + [b(5.1, 6.1, s * 4.7 - .5, s * 4.7 + .5, T, T + .24, M["earth"])] + bench(5.6, s * 2.6, 0) + parklamp(6.6, s * 1.35) + hedge(-6.6, 3.4, *sorted((s * 6.35, s * 6.9)), .85)
    return p, []

# ---- town hall ----------------------------------------------------------------------------------------
def old_ship(x, y, z, k): # the ship that brought the first people, small, on a stone
    p = [cyl(2.1, 1.3, (0, 0, 2.2), M["gold"], "Z", 8, .06), cyl(2.13, 2.35, (0, 0, 4.12), M["ring"], "Z", 28, .05), cyl(2.15, .24, (0, 0, 3.3), M["teamflat"], "Z", 28), lathe([(2.13, 5.28), (2.05, 5.52), (1.12, 6.75), (0, 6.9)], (0, 0, 0), "ring", 28), cyl(.9, .5, (0, 0, 7.0), M["frame"], "Z", 18, .03), lathe([(.95, .5), (.62, .9), (.38, 1.45)], (0, 0, 0), "scorched", 18)]
    for i in range(4): a = pi / 4 + i * pi / 2; c, s = cos(a), sin(a); p += [rod((c * 2.0, s * 2.0, 2.7), (c * 4.1, s * 4.1, .35), .16, M["steel"], 7), rod((c * 1.7 - s, s * 1.7 + c, 1.6), (c * 3.2, s * 3.2, 1.35), .08, M["steel"], 5), rod((c * 1.7 + s, s * 1.7 - c, 1.6), (c * 3.2, s * 3.2, 1.35), .08, M["steel"], 5), cyl(.6, .15, (c * 4.15, s * 4.15, .2), M["steel"], "Z", 12), box((.2, .6, .6), (2.12 * cos(a + .5), 2.12 * sin(a + .5), 4.6), M["win"], .12, 2, (0, 0, a + .5))]
    q = Matrix.Translation((x, y, z)) @ Matrix.Scale(k, 4)
    for o in p: o.matrix_basis = q @ o.matrix_basis
    return p
def city_lander():
    x0, x1, y0, y1 = -4.8, -.6, -4.7, 4.7; h = T + 5.7; p = yard(5.5); g, u = (T + 1.05, T + 2.75), (T + 3.75, T + 5.2)
    side = lambda qs: [(q - .45, q + .45, *z) for q in qs for z in (g, u)]
    p += walls(x0, x1, y0, y1, T - .1, h, "stone", {"+x": side((-3.68, -2.5, 2.5, 3.68)) + [(-.7, .7, T + .42, T + 3.1, leafdoor("doorgreen", True, .55))] + [(q - .42, q + .42, *u) for q in (-1.1, 0, 1.1)], "-x": side((-3.6, -1.2, 1.2, 3.6)), "+y": side((-1.0, 1.0)), "-y": side((-1.0, 1.0))}, oldwin)
    p += [b(x0 - .10, x1 + .10, y0 - .10, y1 + .10, T - .1, T + .42, M["stonepale"], .015), b(x0 - .06, x1 + .06, y0 - .06, y1 + .06, T + 3.22, T + 3.42, M["stonepale"], .012)] + quoins(x0, x1, y0, y1, T + .42, h - .1) + cornice(x0, x1, y0, y1, h - .02) + spin(hip(4.2, 9.4, 1.35, "slate", .18), 0, (x0 + x1) / 2, 0, h + .42)
    p += portico(x1, 3.9, T + .42, 3.15, 1.65)
    # The tower: clock, belfry, a dome of old copper, the flag
    cx, r, t = -2.0, .95, h + .3; p += [b(cx - r, cx + r, -r, r, t, t + 2.55, M["stone"]), b(cx - r - .14, cx + r + .14, -r - .14, r + .14, t + 2.5, t + 2.72, M["stonepale"], .015)] + quoins(cx - r, cx + r, -r, r, t + .9, t + 2.5, n=.32) + clock(cx + r, 0, t + 1.75, 0) + clock(cx, r, t + 1.75, pi / 2) + clock(cx, -r, t + 1.75, -pi / 2) + clock(cx - r, 0, t + 1.75, pi)
    p += [cyl(.80, 1.15, (cx, 0, t + 3.28), M["rubber"], "Z", 8)] + [q for i in range(8) for a in [i * pi / 4 + pi / 8] for q in (pillar(cx + .86 * cos(a), .86 * sin(a), t + 2.72, 1.15, .09))] + [cyl(1.08, .14, (cx, 0, t + 3.94), M["stonepale"], "Z", 24, .02), lathe([(1.02, 0), (.98, .28), (.82, .62), (.56, .90), (.26, 1.06), (.20, 1.10), (.20, 1.38), (.27, 1.40), (0, 1.72)], (cx, 0, t + 4.0), "patina", 24)] + [box((1.45, .04, .07), (cx, 0, t + 2.95 + k * .16), M["lead"], 0, 1, (0, 0, a)) for k in range(5) for a in (0, pi / 4, pi / 2, 3 * pi / 4)]
    p += [rod((cx, 0, t + 5.7), (cx, 0, t + 7.3), .025, M["steel"], 6), box((.02, 1.05, .60), (cx, .54, t + 6.95), M["teamplain"], 0)] + pipe_down(x1 + .09, -4.5, T, h - .1) + pipe_down(x1 + .09, 4.5, T, h - .1)
    # The square
    q = 3.25; p += [cyl(1.62, .16, (q, 0, T + .06), M["stonepale"], "Z", 32, .02), cyl(1.36, .34, (q, 0, T + .28), M["stone"], "Z", 32, .03)] + old_ship(q, 0, T + .42, .285) + [b(q + 1.28, q + 1.35, -.32, .32, T + .16, T + .38, M["yellow"], .01)]
    for s in (-1, 1): p += [b(1.6, 5.1, *sorted((s * 2.6, s * 5.1)), T - .05, T + .04, M["turf"])] + ringbox(1.55, 5.15, *sorted((s * 2.55, s * 5.15)), T - .02, T + .10, .10, "stonepale", 0) + growth(4.0, s * 4.1, T, 4.2, 1.15, "leaves" if s > 0 else "leaves2") + flowers(1.85, 2.6, *sorted((s * 3.0, s * 4.8))) + parklamp(4.9, s * 2.1) + bench(1.55, s * 1.65, 0)
    return p, []

# ---- farm ---------------------------------------------------------------------------------------------
def leafy(quads, m, up=1.4): # thin leaves given as strips of points, lit softly from above
    vs, fs, ns = [], [], []
    for strip in quads:
        k = len(vs); vs += [tuple(q) for q in strip]; c = sum(strip, Vector()) / len(strip); ns += [Vector(((q - c).x * 2, (q - c).y * 2, up)).normalized() for q in strip]
        for i in range(0, len(strip) - 2, 2): fs.append((k + i + 2, k + i + 3, k + i + 1, k + i) if i + 3 < len(strip) else (k + i + 2, k + i + 1, k + i)) # upper side out, or the baked shade makes them black
    o = mesh(vs, fs, M[m]); o.data.normals_split_custom_set_from_vertices(ns); return o
def wheat(x0, x1, y0, y1, n, z): # ears close together, leaning with the wind
    tufts = ([], [])
    for i in range(n):
        x, y = R.uniform(x0, x1), y0 + round(R.uniform(0, y1 - y0) / .17) * .17 + R.gauss(0, .025); gust = noise.noise(Vector((x * .6, y * .6, 4)))
        for _ in range(3):
            a = R.random() * pi; w = R.uniform(.020, .032); d = Vector((.07 + .10 * gust + R.gauss(0, .05), R.gauss(0, .06), R.uniform(.20, .34) + .05 * gust)); e = Vector((x + R.gauss(0, .03), y + R.gauss(0, .03), z)); q = Vector((cos(a) * w, sin(a) * w, 0)); tufts[i % 3 == 0].append([e + q, e - q, e + d])
    return [leafy(tufts[0], "leaveswheat"), leafy(tufts[1], "leavesear")]
def plant(x, y, z, n, long, wide, lift, bend): # leaves in a rosette, each one bent over at its middle
    turn = R.random() * 6.28; size = R.uniform(.82, 1.15); q = []
    for i in range(n):
        a = turn + i * 2.4 + R.uniform(-.2, .2); u = lift + (1 - i / n) * .15 - i % 2 * .25; l = long * size * R.uniform(.85, 1.15); d, s = Vector((cos(a), sin(a), 0)), Vector((-sin(a), cos(a), 0)) * wide * size; c = Vector((x, y, z))
        m = c + d * l * .55 * cos(u) + Vector((0, 0, l * .55 * sin(u))); e = m + d * l * .45 * cos(u - bend) + Vector((0, 0, l * .45 * sin(u - bend))); q.append([c - s * .25, c + s * .25, m - s, m + s, e])
    return q
def city_greenhouse():
    p = [b(-5.5, 5.5, -5.5, 5.5, -2.0, T - .03, M["kerb"], .05), b(-5.25, 5.25, -5.25, 5.25, T - .06, T, M["turf"]), b(-5.0, -1.4, .75, 5.0, T - .05, T + .02, M["pebbles"]), b(-1.25, 5.0, -5.0, 5.0, T - .05, T + .09, M["earth"])]
    p += [b(-1.1, 4.85, -4.85, -.30, T + .05, T + .40, M["wheatbed"], .03)] + wheat(-1.12, 4.87, -4.87, -.28, 1500, T + .36)
    cabbage, maize = (13, .34, .115, .95, .9, "leavescabbage"), (9, .74, .050, 1.35, 1.0, "leavesmaize"); kinds = [cabbage, cabbage, maize, maize, (13, .27, .100, .85, .6, "leaveslettuce"), (12, .28, .085, .95, .7, "leavesbeet"), cabbage]
    for i, (n, long, wide, lift, bend, m) in enumerate(kinds): # rows of vegetables on ridges: cabbage, maize, lettuce, beet
        y = .55 + i * .66; p += [b(-1.1, 4.85, y - .20, y + .20, T + .05, T + .15, M["earth"], .045)]; near = .27 if m == "leavesmaize" else .39; q = []
        for k in range(int(5.8 / near)): q += plant(-.95 + k * near + R.gauss(0, .02), y + R.gauss(0, .02), T + .14, n, long, wide, lift, bend)
        p.append(leafy(q, m))
    # The barn of painted sheet steel, its gate and loft
    x0, x1, y0, y1, e = -5.1, -1.6, -4.5, .6, T + 2.95; cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    p += walls(x0, x1, y0, y1, T + .3, e, "ribbarn", {"+x": [(-1.9, -1.1, T + 1.3, T + 2.2), (.6, 1.4, T + 1.3, T + 2.2)], "-x": [(-.4, .4, T + 1.3, T + 2.2)]}) + [b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, T - .1, T + .34, M["stonepale"], .012)] + spin(roof(3.5, 5.1, 1.75, "ribgrey", "ribbarn", .30, .25, "timber"), 0, cx, cy, e)
    f = y1; p += [b(cx - 1.0, cx + 1.0, f, f + .05, T + .05, T + 2.35, M["ribbarn"])] + [b(cx + k - .05, cx + k + .05, f + .02, f + .09, T + .05, T + 2.35, M["timber"]) for k in (-1.0, 0, 1.0)] + [b(cx - 1.0, cx + 1.0, f + .02, f + .09, T + z, T + z + .10, M["timber"]) for z in (.05, 1.15, 2.25)] + [box((1.35, .05, .09), (cx + s * .5, f + .06, T + .62 + q * 1.1), M["timber"], 0, 1, (0, s * (.80 if q else -.80), 0)) for s in (-1, 1) for q in (0, 1)] + [b(cx - 1.5, cx + 1.5, f + .03, f + .10, T + 2.42, T + 2.5, M["steel"]), b(cx - .42, cx + .42, f, f + .06, T + 3.1, T + 3.85, M["black"]), *ringboxy(cx - .48, cx + .48, T + 3.04, T + 3.91, f, .08)]
    p += [cyl(.30, .35, (cx, cy + q, e + 1.85), M["steel"], "Z", 14) for q in (-1.4, 1.2)] + [cyl(.40, .16, (cx, cy + q, e + 2.10), M["zinc"], "Z", 14, 0, .06) for q in (-1.4, 1.2)]
    for y, hh, lad in ((2.05, 4.6, 0), (3.95, 3.8, None)): # bins for grain
        p += [cyl(.92, .18, (-4.15, y, T + .06), M["stonepale"], "Z", 24, .02), lathe([(.80, 0), (.80, hh), (.86, hh), (.12, hh + .55), (.12, hh + .66), (0, hh + .68)], (-4.15, y, T + .15), "zinc", 28)] + [cyl(.812, .035, (-4.15, y, T + .35 + k * .45), M["steel"], "Z", 28) for k in range(int(hh / .45))] + [cyl(.815, .22, (-4.15, y, T + hh * .82), M["teamflat"], "Z", 28)] + (ladder(-4.15 + .92, y, T, T + hh, 0) if lad is not None else [])
    p += tube([(-4.15, 2.05, T + 5.35), (-4.15, 3.95, T + 4.55)], .06, "steel", 8, False)
    for a, c, z in ((-2.35, 2.3, 0), (-2.35, 3.35, 0), (-2.35, 2.82, .88)): p += [cyl(.48, .95, (a, c, T + .48 + z), M["straw"], "X", 20, .04)] + [cyl(.486, .03, (a + k, c, T + .48 + z), M["wood1"], "X", 20) for k in (-.3, 0, .3)]
    return p + [q for a, c in (((5.32, -5.32), (5.32, 5.32)), ((-1.3, 5.32), (5.32, 5.32)), ((-1.3, -5.32), (5.32, -5.32))) for q in rail_fence(a, c)] + [b(-3.0, -2.0, 4.4, 4.85, T, T + .5, M["steel"], .02), b(-2.95, -2.05, 4.45, 4.8, T + .4, T + .505, M["water"])], []
def ringboxy(x0, x1, z0, z1, y, t): return [b(x0, x1, y, y + .09, z0, z0 + t, M["timber"]), b(x0, x1, y, y + .09, z1 - t, z1, M["timber"]), b(x0, x0 + t, y, y + .09, z0, z1, M["timber"]), b(x1 - t, x1, y, y + .09, z0, z1, M["timber"])]

# ---- work ---------------------------------------------------------------------------------------------
def pallet(x, y, z=None, load="grey", h=.7):
    z = T if z is None else z; return [b(x - .5, x + .5, y - .42 + k * .24, y - .30 + k * .24, z + .10, z + .13, M["wood1"]) for k in range(4)] + [b(x - .5 + k * .45, x - .4 + k * .45, y - .42, y + .42, z, z + .10, M["wood0"]) for k in range(3)] + [b(x - .46, x + .46, y - .39, y + .39, z + .13, z + .13 + h, M[load], .025), b(x - .47, x + .47, y - .05, y + .05, z + .13, z + .14 + h, M["black"])]
def city_storage(): # a warehouse with three docks
    x0, x1, y0, y1, h = -3.3, 1.5, -3.2, 3.2, T + 3.65; p = yard(3.5, "asphalt", .22); d = lambda y: (y - .72, y + .72, T + .55, T + 2.65)
    p += walls(x0, x1, y0, y1, T + .55, h, "ribwhite", {"+x": [(*d(y), gate) for y in (-2.1, 0, 2.1)], "-x": [(-2.4, -1.2, T + 2.5, T + 3.1), (-.6, .6, T + 2.5, T + 3.1), (1.2, 2.4, T + 2.5, T + 3.1)], "-y": [(-1.9, -1.0, T + .56, T + 2.55, leafdoor("grey", False, 0, "steel")), (.2, 1.5, T + 1.4, T + 2.3)]}) + [b(x0 - .03, x1 + .03, y0 - .03, y1 + .03, T - .1, T + .57, M["stonepale"], .012)]
    p += [b(x0 - .025, x1 + .025, y0 - .025, y1 + .025, h - .55, h - .12, M["teamrib"])] + spin(roof(4.8, 6.4, .62, "ribgrey", "ribwhite", .16, .12, "steel"), 0, (x0 + x1) / 2, 0, h) + [raker((x, h + .16 + .02), (x + .0 + 1.5, h + .16 + .02 + 1.5 * .258), y, "skylight", .75, .05) for x in (-3.0,) for y in (-2, 0, 2)] + [raker((1.2, h + .18), (-.3, h + .18 + 1.5 * .258), y, "skylight", .75, .05) for y in (-2, 0, 2)]
    for y in (-2.1, 0, 2.1): # dock: rubber cushions, a plate that folds down, buffers
        p += [b(x1 + .04, x1 + .42, y + s * .92 - .13, y + s * .92 + .13, T + .55, T + 2.85, M["rubber"], .03) for s in (-1, 1)] + [b(x1 + .04, x1 + .42, y - 1.05, y + 1.05, T + 2.72, T + 3.0, M["rubber"], .03), b(x1 + .02, x1 + .45, y - .7, y + .7, T + .50, T + .56, M["steel"], .01), box((.22, .28, .05), (x1 + .28, y, T + 3.16), M["steel"], .01), box((.14, .2, .04), (x1 + .32, y, T + 3.12), M["lampwarm"], 0)] + [b(x1, x1 + .14, y + s * .5 - .1, y + s * .5 + .1, T + .15, T + .48, M["rubber"], .02) for s in (-1, 1)] + [b(1.95, 3.2, y + s * 1.02 - .035, y + s * 1.02 + .035, T, T + .012, M["mark"]) for s in (-1, 1)]
    p += pallet(2.75, -2.75, load="white") + pallet(2.75, 2.75, load="teamflat", h=.55) + pallet(2.75, 2.75, T + .7, "yellow", .4) + pipe_down(x1 + .08, -3.05, T, h - .1) + pipe_down(x0 - .08, 3.05, T, h - .1) + [q for y in (-1.05, 1.05) for q in bollard(1.85, y)]
    return p + [cyl(.20, .3, (-.9, 1.05, h + .85), M["zinc"], "Z", 14), cyl(.28, .14, (-.9, 1.05, h + 1.05), M["zinc"], "Z", 14, 0, .05), cyl(.20, .3, (-.9, -1.05, h + .85), M["zinc"], "Z", 14), cyl(.28, .14, (-.9, -1.05, h + 1.05), M["zinc"], "Z", 14, 0, .05), b(-1.7, -1.0, -3.42, -3.2, T + .3, T + .56, M["steel"]), b(-1.75, -.95, -3.44, -3.2, T, T + .28, M["stonepale"], .01)], []
def bushing(x, y, z, h, r=.075): n = int(h / .09); return [cyl(r * .55, h, (x, y, z + h / 2), M["porcelain"], "Z", 8)] + [cyl(r * (1.25 if i % 2 else 1.05), .035, (x, y, z + .05 + i * .09), M["porcelain"], "Z", 10) for i in range(n)] + [cyl(.03, .12, (x, y, z + h + .05), M["steel"], "Z", 6)]
def city_battery(): # a substation
    p = [b(-3.5, 3.5, -3.5, 3.5, -2.0, T - .03, M["kerb"], .05), b(-3.25, 3.25, -3.25, 3.25, T - .06, T, M["pebbles"])]
    for y in (-1.95, .35): # transformers with cooling ribs, an oil tank on top, three high-voltage leads
        x = 1.0; p += [b(x - 1.15, x + 1.15, y - .95, y + .95, T - .05, T + .16, M["stonepale"], .02), b(x - .78, x + .78, y - .42, y + .42, T + .26, T + 1.72, M["grey"], .03), b(x - .84, x + .84, y - .48, y + .48, T + 1.70, T + 1.78, M["steel"], .01), b(x - .795, x + .795, y - .435, y + .435, T + 1.38, T + 1.52, M["teamflat"])] + [b(x + s * .5 - .08, x + s * .5 + .08, y - .5, y + .5, T + .14, T + .28, M["steel"]) for s in (-1, 1)]
        for s in (-1, 1): p += [b(x - .68 + k * .15, x - .64 + k * .15, min(y + s * .46, y + s * .84), max(y + s * .46, y + s * .84), T + .42, T + 1.52, M["grey"]) for k in range(10)] + [rod((x - .7, y + s * .65, T + 1.54), (x + .72, y + s * .65, T + 1.54), .05, M["steel"], 8), rod((x - .7, y + s * .65, T + .42), (x + .72, y + s * .65, T + .42), .05, M["steel"], 8)]
        p += [cyl(.19, 1.25, (x - .05, y - .30, T + 2.28), M["grey"], "X", 16, .03)] + [rod((x - .05 + q, y - .3, T + 1.75), (x - .05 + q, y - .3, T + 2.15), .035, M["steel"], 6) for q in (-.45, .45)]
        for k in range(3): a = x - .5 + k * .5; p += bushing(a, y + .22, T + 1.76, .68) + [rod((a, y + .22, T + 2.56), (a, 2.55, T + 4.28), .013, M["cable2"], 4)]
        p += [b(x + .80, x + .98, y - .22, y + .22, T + .5, T + 1.25, M["white"], .015)]
    for x in (-.55, 2.55): p += truss((x, 2.55, T), (x, 2.55, T + 4.75), .42, .30, "steel", 8, .030, 4, .014) + [b(x - .3, x + .3, 2.25, 2.85, T - .05, T + .14, M["stonepale"], .02)] # the gantry where the lines come in
    p += truss((-.75, 2.55, T + 4.6), (2.75, 2.55, T + 4.6), .30, .30, "steel", 7, .026, 4, .013) + [q for k in range(3) for i in range(5) for q in [cyl(.065 if i % 2 else .045, .05, (.5 + k * .5, 2.55, T + 4.42 - i * .05), M["porcelain"], "Z", 8)]] + [rod((.5 + k * .5, 2.55, T + 4.28), (.5 + k * .5, 3.2, T + 4.6), .013, M["cable2"], 4) for k in range(3)]
    # The house for the switches
    p += walls(-3.05, -1.25, -2.75, .75, T - .1, T + 2.45, "brick", {"+x": [(-1.35, -.45, T + .1, T + 2.05, leafdoor("grey", False, 0, "stonepale")), (.35, 1.25, T + 1.2, T + 2.0)], "-x": [(-1.0, 0, T + 1.3, T + 2.0)]}) + flatroof(-3.05, -1.25, -2.75, .75, T + 2.45, "stonepale", .15) + [b(-1.24, -1.215, -2.2, -1.85, T + 1.45, T + 1.8, M["yellow"])] + fan(-2.4, -.2, T + 2.3, .28)
    p += [b(-2.9, -1.4, 1.35 + k * .55, 1.75 + k * .55, T, T + 1.45, M["white"], .02) for k in range(2)] + [b(-1.405, -1.39, 1.42 + k * .55, 1.68 + k * .55, T + .35, T + 1.25, M["frame"]) for k in range(2)] + [b(-1.3, .1, .9, 1.1, T, T + .05, M["steel"])]
    e = 3.32
    for a, c in (((-e, -e), (e, -e)), ((e, -e), (e, e)), ((e, e), (-e, e)), ((-e, e), (-e, -e))): # wire fence: posts, rails, woven wire
        a, c = Vector((*a, T)), Vector((*c, T)); d = c - a; up = Vector((0, 0, 1)); p += [rod(a + d * i / 4, a + d * i / 4 + up * 1.85, .032, M["steel"], 6) for i in range(4)] + [rod(a + up * z, c + up * z, .018, M["steel"], 4) for z in (.08, 1.75)]
        n = 17; p += [rod(a + d * i / n + up * .08, a + d * (i + s) / n + up * 1.75, .0065, M["steel"], 3) for i in range(n + 1) for s in (-2, 2) if 0 <= i + s <= n]
    return p + [box((.02, .42, .42), (e + .02, -1.6, T + 1.2), M["yellow"], 0), box((.02, .42, .42), (e + .02, 1.6, T + 1.2), M["yellow"], 0)], []
def city_refinery(): # a factory: halls with north light, and a chimney
    x0, x1, y0, y1, h = -4.7, 2.1, -5.05, 3.05, T + 3.65; p = yard(5.5, "asphalt"); u = (T + 1.05, T + 2.95)
    row = [(q - .75, q + .75, *u) for q in (-2.2, 0, 2.2)]
    p += walls(x0, x1, y0, y1, T - .1, h, "brick", {"+x": [(-3.6, -1.4, T + .02, T + 2.8, gate), (-.65, .25, T + .05, T + 2.5, leafdoor("doorgreen", False, .4)), (.75, 2.0, *u), (2.4, 3.65, *u)], "-y": row, "-x": [(q - .75, q + .75, *u) for q in (-2.7, 0, 2.7)]}, gridwin) + [b(x0 - .04, x1 + .04, y0 - .04, y1 + .04, T - .1, T + .02, M["stonepale"]), b(x0 - .07, x1 + .07, y0 - .07, y1 + .07, h - .12, h + .06, M["stonepale"], .012)]
    p += [b(x - .16, x + .16, y0 - .10, y0 + .02, T - .1, h - .12, M["brick"]) for x in (x0 + .18, -2.4, -.2, x1 - .18)] + [b(x0 - .10, x0 + .02, y - .16, y + .16, T - .1, h - .12, M["brick"]) for y in (y0 + .18, -2.35, .35, y1 - .18)] + [b(x1, x1 + .06, -.55 - .0, 2.95, h - .66, h - .20, M["teamflat"], .01)]
    for i in range(3): # each roof rises to a wall of glass
        a = y0 + .05 + i * 2.68; c = a + 2.55; z, zz = h + .05, h + 1.75; v = [(x, y, w) for x in (x0 + .1, x1 - .1) for y, w in ((a, z), (c, z), (c, zz))]
        p += [mesh(v, [(0, 2, 1), (3, 4, 5), (1, 2, 5, 4)], M["brick"])]; w = [(x0 - .05, a - .04, z + .02), (x1 + .05, a - .04, z + .02), (x1 + .05, c + .16, zz + .14), (x0 - .05, c + .16, zz + .14)]; w += [(q, r, s - .09) for q, r, s in w]; p.append(mesh(w, [(0, 1, 2, 3), (7, 6, 5, 4), (4, 5, 1, 0), (6, 7, 3, 2), (5, 6, 2, 1), (7, 4, 0, 3)], M["slate"]))
        p += [b(x0 + .35, x1 - .35, c, c + .02, z + .3, zz - .12, M["winlit"])] + [b(x0 + .35 + (x1 - x0 - .7) * k / 12 - .02, x0 + .35 + (x1 - x0 - .7) * k / 12 + .02, c, c + .05, z + .3, zz - .12, M["black"]) for k in range(13)] + [b(x0 + .33, x1 - .33, c, c + .05, z + q, z + q + .05, M["black"]) for q in (.27, .85, 1.56)] + [cyl(.17, .5, (x0 + 1.2 + k * 2.3, a + 1.2, z + 1.05), M["zinc"], "Z", 12) for k in range(2)] + [cyl(.25, .14, (x0 + 1.2 + k * 2.3, a + 1.2, z + 1.36), M["zinc"], "Z", 12, 0, .05) for k in range(2)]
    cx, cy = -3.9, 4.35; p += [b(cx - .95, cx + .95, cy - .85, cy + .85, T - .05, T + .75, M["brick"]), b(cx - 1.0, cx + 1.0, cy - .9, cy + .9, T + .75, T + .87, M["stonepale"], .015), cyl(.70, 8.6, (cx, cy, T + 5.1), M["brick"], "Z", 20, 0, .46), cyl(.56, .35, (cx, cy, T + 9.45), M["brickdark"], "Z", 20), cyl(.60, .10, (cx, cy, T + 9.66), M["stonepale"], "Z", 20, .01), cyl(.40, .03, (cx, cy, T + 9.72), M["rubber"], "Z", 16)] + [cyl(.70 - .24 * (z / 8.6) + .015, .07, (cx, cy, T + .8 + z), M["steel"], "Z", 20) for z in (1.6, 3.2, 4.8, 6.4, 7.8)] + ladder(cx + .80, cy, T + .9, T + 9.3, 0, .36)
    for k, a in enumerate((-1.7, .05)): p += vessel(a, 4.35, T, .74, 3.0, "zinc", "teamflat", pi / 2 if k else None)
    p += tube([(-1.7, 4.35, T + 3.35), (.05, 4.35, T + 3.35), (.05, 4.35, T + 3.75), (.05, 2.9, T + 3.75)], .10, "steel", 10) + tube([(-2.35, 4.35, T + 1.0), (-3.2, 4.35, T + 1.0)], .14, "steel", 10)
    # Ore in a bay of concrete, a belt into the hall, finished metal on pallets
    p += [b(2.3, 5.1, 5.0, 5.15, T, T + 1.25, M["stonepale"], .01), b(4.98, 5.13, 3.0, 5.0, T, T + 1.25, M["stonepale"], .01)]; heap = lathe([(1.18, 0), (.95, .28), (.62, .62), (.28, .92), (0, 1.02)], (3.75, 4.0, T), "ore", 14)
    for v in heap.data.vertices: v.co += Vector((noise.noise(v.co * 2.3), noise.noise(v.co * 2.3 + Vector((7, 0, 0))), noise.noise(v.co * 2.3 + Vector((0, 9, 0))))) * .16
    p += [heap]; u0, w0 = Vector((3.2, 3.75, T + .55)), Vector((1.2, 2.7, T + 3.15)); d = w0 - u0; sd = Vector((-d.y, d.x, 0)).normalized() * .24; up = Vector((0, 0, .1))
    p += [mesh([u0 - sd, u0 + sd, w0 + sd, w0 - sd, u0 - sd - up, u0 + sd - up, w0 + sd - up, w0 - sd - up], [(3, 2, 1, 0), (4, 5, 6, 7), (0, 4, 7, 3), (1, 2, 6, 5), (0, 1, 5, 4)], M["rubber"])] + [rod(u0 + sd * s * 1.15 + up * k, w0 + sd * s * 1.15 + up * k, .03, M["yellow"], 5) for s in (-1, 1) for k in (.6, -1.6)] + [rod(u0 + d * .45 + sd * s, Vector((*(u0 + d * .45 + sd * s * 1.6).xy, T)), .04, M["steel"], 6) for s in (-1, 1)]
    for y in (-.1, 1.0): p += [b(3.3, 4.4, y - .42, y + .42, T, T + .1, M["wood1"])] + [box((.26, .74, .15), (3.5 + i * .33, y, T + .19 + k * .16), M["ingot"], .03) for k in range(3) for i in range(3)]
    return p + mast_light(4.95, -4.95), []
def mast_light(x, y, h=4.6): return [cyl(.17, .3, (x, y, T + .1), M["stonepale"], "Z", 12, .02), cyl(.065, h, (x, y, T + h / 2), M["steel"], "Z", 8, 0, .045), box((.55, .22, .10), (x - .2, y, T + h), M["black"], .02), box((.42, .16, .03), (x - .22, y, T + h - .06), M["lampwarm"], 0)]
def city_garage(): # the truck depot
    x0, x1, y0, y1, h = -5.2, 1.2, -4.8, 4.8, T + 4.75; p = yard(5.5, "asphalt")
    p += walls(x0, x1, y0, y1, T + .9, h, "ribsand", {"+x": [(y - 1.3, y + 1.3, T + .9, T + 3.45, lambda k: []) for y in (-3.1, 0, 3.1)], "-x": [(q - 1.1, q + 1.1, T + 2.7, T + 3.6) for q in (-3.1, 0, 3.1)], "+y": [(-2.4, -.6, T + 1.3, T + 2.5), (.6, 2.4, T + 1.3, T + 2.5)], "-y": [(-2.4, 2.4, T + 2.7, T + 3.6)]})
    p += walls(x0 - .05, x1 + .05, y0 - .05, y1 + .05, T - .1, T + .92, "stonepale", {"+x": [(y - 1.3, y + 1.3, T - .1, T + .92, lambda k: []) for y in (-3.1, 0, 3.1)]}) + [q for y in (-3.1, 0, 3.1) for q in spin(gate((-1.3, 1.3, T + .02, T + 3.45)), 0, x1, y)]
    p += ringbox(x0 - .16, x1 + .16, y0 - .16, y1 + .16, h - .62, h + .12, .25, "teamflat", .015) + flatroof(x0, x1, y0, y1, h, "zincflat", .3) + [b(x1 + .1, x1 + 1.15, y0 + .2, y1 - .2, T + 3.78, T + 3.90, M["zincflat"], .015)] + [rod((x1 + .1, y, h - .5), (x1 + 1.05, y, T + 3.9), .025, M["steel"], 5) for y in (-4.4, -1.55, 1.55, 4.4)] + [box((.14, .9, .05), (x1 + .7, y, T + 3.76), M["lampwarm"], .01) for y in (-3.1, 0, 3.1)]
    for y in (-3.1, 0, 3.1): p += [b(-.6, 1.0, y - .62, y + .62, h - .32, h - .06, M["zincflat"], .02), b(-.52, .92, y - .54, y + .54, h - .06, h - .03, M["skylight"])] + [cyl(.24, .55, (-4.1, y, h), M["zinc"], "Z", 14), cyl(.34, .16, (-4.1, y, h + .34), M["zinc"], "Z", 14, 0, .06)] + [b(1.6, 5.0, y + s * 1.42 - .05, y + s * 1.42 + .05, T, T + .012, M["mark"]) for s in (-1, 1)]
    p += [b(-2.9, -1.5, -.6, .6, h - .3, h + .55, M["white"], .02)] + fan(-2.5, 0, h + .55, .36) + fan(-1.85, 0, h + .55, .28) + [q for y in (-4.55, -1.55, 1.55, 4.55) for q in bollard(1.75, y)] + pipe_down(x0 - .10, -4.5, T, h - .6) + pipe_down(x0 - .10, 4.5, T, h - .6)
    p += [b(3.9, 5.1, 4.1, 5.0, T, T + .14, M["stonepale"], .02), b(4.25, 4.75, 4.25, 4.85, T + .14, T + 1.65, M["white"], .04), b(4.235, 4.765, 4.24, 4.86, T + 1.40, T + 1.67, M["teamflat"], .02), b(4.21, 4.25, 4.36, 4.74, T + 1.0, T + 1.3, M["clock"]), b(4.18, 4.26, 4.3, 4.38, T + .7, T + .95, M["black"], .01)] + tube([(4.2, 4.34, T + .85), (4.02, 4.34, T + .45), (4.1, 4.34, T + 1.35), (4.26, 4.34, T + 1.45)], .022, "rubber", 6, False)
    for k in range(4): p += [lathe([(.26, .02), (.48, 0), (.54, .07), (.54, .27), (.48, .34), (.26, .32)], (4.6, -4.65, T + k * .345), "rubber", 20)]
    return p + pallet(3.4, -4.75, load="grey", h=.5) + mast_light(5.0, -3.6), []

# ---- university ---------------------------------------------------------------------------------------
def city_lab():
    x0, x1, y0, y1, h = -4.4, -.4, -4.9, 4.9, T + 5.55; p = [b(-5.5, 5.5, -5.5, 5.5, -2.0, T - .03, M["kerb"], .05), b(-5.2, 5.2, -5.2, 5.2, T - .06, T, M["turf"]), b(.8, 5.48, -1.0, 1.0, T - .05, T + .025, M["paving"]), b(2.1, 3.2, -5.2, 5.2, T - .05, T + .02, M["paving"])]
    g, u = (T + 1.0, T + 2.7), (T + 3.5, T + 5.0); side = lambda qs, w=.45: [(q - w, q + w, *z) for q in qs for z in (g, u)]
    p += walls(x0, x1, y0, y1, T - .1, h, "brick", {"+x": side((-3.82, -2.62, 2.62, 3.82)), "-x": side((-3.85, -2.31, -.77, .77, 2.31, 3.85)), "+y": side((-1.0, 1.0)), "-y": side((-1.0, 1.0))}, oldwin) + [b(x0 - .08, x1 + .08, y0 - .08, y1 + .08, T - .1, T + .45, M["stonepale"], .015), b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, T + 3.0, T + 3.16, M["stonepale"], .012)] + quoins(x0, x1, y0, y1, T + .45, h - .25) + cornice(x0, x1, y0, y1, h - .3, teeth=False) + flatroof(x0, x1, y0, y1, h + .45, "stonepale", .4) + walls(x0, x1, y0, y1, h + .1, h + .46, "brick")
    p += walls(x1 - .5, .55, -2.0, 2.0, T - .1, T + 5.0, "stone", {"+x": [(-.62, .62, T + .42, T + 2.95, leafdoor("doorred", True, .5)), (-1.65, -1.0, *g), (1.0, 1.65, *g), (-.45, .45, T + 3.45, T + 4.75), (-1.65, -1.0, T + 3.45, T + 4.75), (1.0, 1.65, T + 3.45, T + 4.75)]}, oldwin) + portico(.55, 4.3, T + .42, 4.35, 1.45)
    # The observatory on the roof
    cx, z = -2.4, h + .05; p += [cyl(1.78, 1.05, (cx, 0, z + .5), M["stone"], "Z", 36), cyl(1.86, .14, (cx, 0, z + 1.06), M["stonepale"], "Z", 36, .02), lathe([(1.72 * cos(t), 1.72 * sin(t)) for t in [i * pi / 24 for i in range(13)]], (cx, 0, z + 1.14), "zinc", 36)] + arcband(1.725, .12, pi * .60, .62, .02, "black", (cx, 0, z + 1.14), .5, 14) + [q for s in (-1, 1) for q in arcband(1.73, .05, pi * .64, .07, .07, "steel", (cx - sin(.5) * s * .34, cos(.5) * s * .34, z + 1.14), .5, 14)] + [cyl(1.76, .10, (cx, 0, z + 1.17), M["steel"], "Z", 36)]
    a, up = .5, .75; d = Vector((cos(a) * cos(up), sin(a) * cos(up), sin(up))); c = Vector((cx, 0, z + 1.35)); p += [rod(c + d * 1.2, c + d * 1.95, .20, M["white"], 16), rod(c + d * 1.93, c + d * 1.99, .22, M["steel"], 16), rod(c + d * 1.985, c + d * 1.995, .18, M["carglass"], 16)]
    for y in (-3.4, 3.4): p += [b(cx - .5, cx + .5, y - .4, y + .4, h + .05, h + .8, M["white"], .02)] + fan(cx, y, h + .8, .30) + [box((.03, .95, 2.1), (x1 + .08, y, T + 3.05 - .0), M["teamplain"], 0), rod((x1 + .08, y - .55, T + 4.12), (x1 + .08, y + .55, T + 4.12), .022, M["steel"], 5)]
    for s in (-1, 1): p += growth(4.2, s * 3.9, T, 4.6, 1.3, "leaves" if s > 0 else "leaves2") + parklamp(4.9, s * 1.35) + bench(3.6, s * 1.75, pi / 2 if s > 0 else -pi / 2) + hedge(-.1, 1.9, *sorted((s * 4.75, s * 5.15)), .7) + flowers(.0, .75, *sorted((s * 2.5, s * 4.2)))
    return p, []
def street_lamp(): # its arm reaches out along -Y, over the street
    return [cyl(.12, 1.0, (0, 0, .15), M["steel"], "Z", 10), cyl(.07, 4.5, (0, 0, 2.6), M["steel"], "Z", 8, 0, .045)] + [rod(u, v, .036, M["steel"], 6) for u, v in (((0, 0, 4.8), (0, -.35, 5.02)), ((0, -.35, 5.02), (0, -.95, 5.08)))] + [box((.24, .66, .07), (0, -1.22, 5.08), M["black"], .02), box((.17, .50, .02), (0, -1.24, 5.038), M["lampwarm"], 0), box((.13, .07, .34), (0, .06, 1.1), M["grey"], .01)], []
mat("zincflat", (0.36, 0.37, 0.38), 0.5, 0.4, 0, "panel"); M["teamcar"] = material("team", (0.9, 0.35, 0.08), 0.3)

ALL = ["home_villas", "home_flats", "city_lander", "city_storage", "city_battery", "city_refinery", "city_garage", "city_lab", "street_lamp", "city_greenhouse"]
if only != ["library"]: build(only or ALL, (PRE + "/" if only else OUT) + "town.glb")
