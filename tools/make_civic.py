# Builds assets/models/civic.glb: what a city needs besides homes and work: a school with its yard, a clinic with an ambulance and
# an orchard. Their fronts look along +X like those of all the others. The game itself lets children play in the yard, within
# x = 1.2 .. 6.6 and y = -6.4 .. 6.4 (src/app/residents.cpp).
# Run: Blender -b --factory-startup -P tools/make_civic.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; wanted = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_town.py")).read(), "make_town.py", "exec"))
R = random.Random(97)
mat("sand", (0.52, 0.40, 0.24), 0.97, 0, 0, "soil"); mat("playground", (0.33, 0.085, 0.055), 0.95, 0, 0, "soil"); mat("slideblue", (0.05, 0.17, 0.42), 0.35); mat("playred", (0.55, 0.05, 0.035), 0.45); mat("playyellow", (0.72, 0.42, 0.04), 0.45)
mat("crossgreen", (0.02, 0.36, 0.16), 0.4, 0, 0.35); mat("chalk", (0.72, 0.70, 0.66), 0.9); mat("leavesblossom", (0.80, 0.56, 0.60), 0.8, 0, 0, "leaves"); mat("apple", (0.55, 0.035, 0.025), 0.35); mat("applegreen", (0.42, 0.50, 0.06), 0.35); mat("beeblue", (0.20, 0.36, 0.48), 0.7)

def beads(points, r, m): # many small fruits as one part
    vs, fs = [], []
    for q in points:
        k = len(vs); vs += [(q[0], q[1], q[2] + r)] + [(q[0] + r * cos(a), q[1] + r * sin(a), q[2] + .1 * r) for a in [i * pi / 2.5 for i in range(5)]] + [(q[0], q[1], q[2] - r * .9)]
        fs += [t for i in range(5) for t in ((k, k + 1 + i, k + 1 + (i + 1) % 5), (k + 6, k + 1 + (i + 1) % 5, k + 1 + i))]
    return mesh(vs, fs, M[m], True)
def railing(a, c, h=1.05): # a low fence of steel bars
    a, c = Vector(a), Vector(c); d = c - a; n = max(1, round(d.length / .22)); p = [rod((*(a + d * i / n), T - .05), (*(a + d * i / n), T + h * (1 if i % 8 else 1.08)), .012 if i % 8 else .03, M["black"], 4 if i % 8 else 6) for i in range(n + 1)]
    return p + [rod((*a, T + z), (*c, T + z), .018, M["black"], 5) for z in (.14, h - .06)]

# ---- school -------------------------------------------------------------------------------------------
def school(): # a long house of brick with a bell turret, a lower hall beside it, and the yard in front
    x0, x1, y0, y1, e = -6.6, -1.5, -6.7, 2.9, T + 6.0; g, u = (T + 1.0, T + 2.75), (T + 3.75, T + 5.4)
    p = [b(-7.5, 7.5, -7.5, 7.5, -2.0, T - .03, M["kerb"], .05), b(-7.2, 7.2, -7.2, 7.2, T - .06, T, M["turf"]), b(-1.5, 7.45, -1.1, 1.1, T - .05, T + .025, M["paving"]), b(-1.4, 1.2, -6.9, 6.9, T - .05, T + .02, M["paving"])]
    c0 = (y0 + y1) / 2; hole = lambda qs, w, z: [(q - w, q + w, *z) for q in qs]
    front = hole((-3.9, -2.25, 2.25, 3.9), .62, g) + hole((-3.9, -2.25, 2.25, 3.9), .62, u) + hole((0,), .5, u)
    p += walls(x0, x1, y0, y1, T - .1, e, "brick", {"+x": front, "-x": hole((-3.9, -2.3, -.75, .75, 2.3, 3.9), .6, g) + hole((-3.9, -2.3, -.75, .75, 2.3, 3.9), .6, u), "-y": hole((-1.3, 1.3), .55, g) + hole((-1.3, 1.3), .55, u), "+y": hole((-1.3, 1.3), .55, u)}, oldwin)
    p += [b(x0 - .06, x1 + .06, y0 - .06, y1 + .06, T - .1, T + .38, M["stonepale"], .012), b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, T + 3.12, T + 3.32, M["stonepale"], .01)] + spin(roof(x1 - x0, y1 - y0, 2.35, "slate", "brick"), 0, (x0 + x1) / 2, c0, e)
    # The entrance under a gable of its own
    p += walls(x1 - .4, x1 + .85, c0 - 1.45, c0 + 1.45, T - .1, T + 3.35, "stone", {"+x": [(-.75, .75, T + .22, T + 2.75, leafdoor("doorred", True, .5))]}) + spin(roof(2.9, 1.5, 1.05, "slate", "stone", .16, .12), pi / 2, x1 + .3, c0, T + 3.35)
    p += [b(x1 + .8, x1 + 1.35, c0 - 1.2, c0 + 1.2, T - .05, T + .14, M["stonepale"], .012)] + clock(x1 + .02, c0, e + .78, 0)
    # Bell turret
    cx, z = (x0 + x1) / 2, e + 2.25; p += [b(cx - .62, cx + .62, c0 - .62, c0 + .62, z - .75, z + .35, M["timber"], .01), b(cx - .72, cx + .72, c0 - .72, c0 + .72, z + .33, z + .43, M["stonepale"], .012)]
    p += [b(cx + s * .5 - .06, cx + s * .5 + .06, c0 + k * .5 - .06, c0 + k * .5 + .06, z + .42, z + 1.35, M["timber"]) for s in (-1, 1) for k in (-1, 1)] + spin(hip(1.24, 1.26, .95, "patina", .16), 0, cx, c0, z + 1.35)
    p += [lathe([(.30, 0), (.25, .08), (.19, .30), (.12, .42), (0, .46)], (cx, c0, z + .68), "gold", 16), rod((cx, c0, z + 2.2), (cx, c0, z + 2.95), .02, M["steel"], 5)]
    # The hall: lower, with tall windows and a green roof
    a0, a1, h = 2.9, 7.0, T + 3.9; hx0, hx1 = -6.2, -1.9
    p += walls(hx0, hx1, a0, a1, T - .1, h, "plaster", {"+x": hole((-1.25, 0, 1.25), .5, (T + .55, T + 3.1)), "-x": hole((-1.25, 0, 1.25), .5, (T + 1.3, T + 3.1)), "+y": hole((-1.2, 0, 1.2), .48, (T + 1.3, T + 3.1))}, newwin) + flatroof(hx0, hx1, a0, a1, h, "zincflat", .3)
    p += [b(hx0 + .3, hx1 - .3, a0 + .3, a1 - .3, h - .32, h - .22, M["turf"])] + ringbox(hx0 - .05, hx1 + .05, a0 + .01, a1 + .05, h - .55, h - .2, .1, "teamplain", 0) + [b(-4.6 + k * 1.1, -4.0 + k * 1.1, 4.5, 5.6, h - .3, h + .12, M["skylight"], .02) for k in range(2)]
    # The yard. Left: a climbing frame with a slide on soft red ground. Right: swings, sand, hopscotch
    p += [b(2.6, 6.7, 2.3, 6.7, T - .05, T + .03, M["playground"]), b(2.5, 6.8, -6.8, -4.55, T - .05, T + .03, M["playground"])]
    tx, ty, d = 5.6, 5.4, T + 1.45; p += [b(tx - .65, tx + .65, ty - .65, ty + .65, d - .08, d, M["wood1"], .01)] + [b(tx + s * .6 - .06, tx + s * .6 + .06, ty + k * .6 - .06, ty + k * .6 + .06, T, d + 1.55, M["timber"], .01) for s in (-1, 1) for k in (-1, 1)]
    p += spin(roof(1.3, 1.3, .62, "playred", None, .14, .12, "timber", False), 0, tx, ty, d + 1.5) + [b(tx - .6, tx + .6, ty + .57, ty + .62, d + .1, d + .72, M["playyellow"], .01), b(tx + .57, tx + .62, ty - .6, ty + .6, d + .1, d + .72, M["slideblue"], .01)]
    s0, s1 = Vector((tx, ty - .66, d)), Vector((tx, ty - 2.75, T + .22)); w = Vector((.27, 0, 0)); up = Vector((0, 0, .22)) # the slide
    p += [mesh([s0 - w, s0 + w, s1 + w, s1 - w, s1 - w + Vector((0, -.42, -.03)), s1 + w + Vector((0, -.42, -.03))], [(0, 3, 2, 1), (3, 4, 5, 2), (0, 1, 2, 3), (3, 2, 5, 4)], M["playyellow"])]
    for s in (-1, 1): p += [mesh([s0 + w * s, s0 + w * s + up, s1 + w * s + up, s1 + w * s], [(0, 1, 2, 3), (3, 2, 1, 0)], M["playyellow"]), rod(s0 + w * s + up, s1 + w * s + up, .028, M["playyellow"], 6)]
    p += ladder(tx - .72, ty, T, d + .1, pi, .5, "timber") + [rod((3.5, 3.0 + k * 1.5, T), (3.5, 3.0 + k * 1.5, T + 2.0), .035, M["slideblue"], 8) for k in range(3)] + [rod((3.5, 3.0 + k * 1.5, T + z), (3.5, 4.5 + k * 1.5, T + z), .03, M["slideblue"], 8) for k, z in ((0, 1.95), (1, 1.35))]
    sy = -5.7; p += [rod((x, sy + s * .75, T), (x, sy, T + 2.3), .045, M["playred"], 8) for x in (2.9, 6.4) for s in (-1, 1)] + [rod((2.85, sy, T + 2.3), (6.45, sy, T + 2.3), .05, M["playred"], 8)] # swings
    for x, a in ((3.8, .22), (5.5, -.12)): c = Vector((x, sy + sin(a) * 1.75, T + 2.28 - cos(a) * 1.75)); p += [rod((x + s * .2, sy, T + 2.28), c + Vector((s * .2, 0, 0)), .010, M["steel"], 4) for s in (-1, 1)] + [box((.48, .2, .04), c, M["rubber"], .008)]
    p += [b(3.2, 5.0, -3.75, -2.1, T - .02, T + .06, M["sand"])] + ringbox(3.05, 5.15, -3.9, -1.95, T - .02, T + .16, .15, "wood1", .02) + [cyl(.09, .13, (4.5, -2.6, T + .12), M["playred"], "Z", 10, 0, .11), lathe([(.24, 0), (.13, .13), (0, .2)], (3.8, -3.1, T + .05), "sand", 10)]
    hop = [(0, 0), (1, 0), (2, -.5), (2, .5), (3, 0), (4, -.5), (4, .5), (5, 0)] # hopscotch, drawn with chalk
    for i, j in hop: q = (-.35 + j * .46, -6.3 + i * .46); p += [b(q[0] + u0, q[0] + u1, q[1] + v0, q[1] + v1, T + .018, T + .027, M["chalk"]) for u0, u1, v0, v1 in ((-.21, .21, -.21, -.18), (-.21, .21, .18, .21), (-.21, -.18, -.21, .21), (.18, .21, -.21, .21))]
    for x, y, h, r, m in ((6.4, 1.75, 4.4, 1.2, "leaves"), (6.4, -1.75, 4.0, 1.1, "leaves2"), (-.35, 4.9, 3.9, 1.1, "leaves2")): p += growth(x, y, T, h, r, m)
    p += bench(.55, 2.5, 0) + bench(.55, -3.2, 0) + parklamp(1.45, 1.45, 2.7) + parklamp(1.45, -1.45, 2.7) + flowers(-1.35, -.95, -6.2, -3.6) + flowers(-1.35, -.95, -.6, 2.2)
    p += [q for a, c in (((7.2, 1.2), (7.2, 7.2)), ((7.2, -7.2), (7.2, -1.2)), ((-1.4, 7.2), (7.2, 7.2)), ((-1.4, -7.2), (7.2, -7.2))) for q in railing(a, c)] + [b(7.08, 7.32, s * 1.2 - .12, s * 1.2 + .12, T - .1, T + 1.35, M["brick"], .01) for s in (-1, 1)] + [b(7.04, 7.36, s * 1.2 - .16, s * 1.2 + .16, T + 1.35, T + 1.44, M["stonepale"], .01) for s in (-1, 1)]
    p += [rod((2.0, -1.55, T), (2.0, -1.55, T + 5.2), .04, M["white"], 8), box((.02, 1.0, .58), (2.0, -1.03, T + 4.85), M["teamplain"], 0)]
    return p + pipe_down(x1 + .09, y0 + .15, T, e - .3) + pipe_down(x1 + .09, y1 - .15, T, e - .3), []

# ---- clinic -------------------------------------------------------------------------------------------
def cross(x, y, z, a, s, m="crossgreen"): return spin([b(0, .07, -s, s, -s * .34, s * .34, M[m], .01), b(0, .07, -s * .34, s * .34, -s, s, M[m], .01)], a, x, y, z)
def ambulance(x, y, a):
    side = [(-2.35, .42), (2.25, .42), (2.38, .62), (2.34, 1.02), (1.62, 1.18), (1.12, 1.98), (.75, 2.16), (-2.35, 2.16)]; n = len(side); half = .95
    p = [mesh([(q, s * half * (1 if z < 1.2 else .93), z) for s in (-1, 1) for q, z in side], [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)], M["white"], False, .04)]
    bpy.context.view_layer.objects.active = p[0]; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT")
    p += [mesh([(1.66, -.80, 1.21), (1.66, .80, 1.21), (1.17, .74, 1.94), (1.17, -.74, 1.94)], [(0, 1, 2, 3)], M["carglass"])]
    for s in (-1, 1):
        k = lambda q0, q1, z0, z1, m, o=.012: b(q0, q1, min(s * (half - .03), s * (half + o)), max(s * (half - .03), s * (half + o)), z0, z1, M[m]); p += [k(-2.33, 2.2, .86, 1.06, "crossgreen"), k(.55, 1.25, 1.22, 1.80, "carglass", -.012), k(-2.2, .2, 1.95, 2.0, "crossgreen", -.02)] + cross(-.9, s * (half - .07), 1.52, s * pi / 2, .26)
        for q in (-1.5, 1.45): p += [cyl(.37, .24, (q, s * .83, .37), M["rubber"], "Y", 18, .03), cyl(.21, .26, (q, s * .83, .37), M["steel"], "Y", 12)]
        p += [box((.06, .3, .16), (2.35, s * .68, .82), M["lampwarm"], .02), box((.05, .14, .4), (-2.36, s * .82, 1.0), M["red"], .02), box((.35, .3, .13), (.55, s * .5, 2.22), M["blue"], .03)]
    return spin(p + [b(2.3, 2.42, -.9, .9, .36, .56, M["rubber"], .03), b(-2.37, -2.35, -.015, .015, .6, 2.0, M["black"])], a, x, y, T)
def clinic():
    x0, x1, y0, y1, h = -4.9, .1, -4.9, 4.9, T + 6.3; p = [b(-5.5, 5.5, -5.5, 5.5, -2.0, T - .03, M["kerb"], .05), b(-5.25, 5.25, -5.25, 5.25, T - .06, T, M["turf"]), b(.1, 5.48, -5.0, -.6, T - .05, T + .02, M["asphalt"]), b(.1, 5.48, -.5, 2.0, T - .05, T + .03, M["paving"])]
    g, u = (T + .75, T + 2.6), (T + 3.8, T + 5.5); band = lambda z, *qs: [(a, c, *z) for a, c in qs]; wide = lambda k: newwin(k, 3, "frame")
    p += walls(x0, x1, y0, y1, T - .1, T + 3.2, "stone", {"+x": band(g, (2.3, 4.4)) + [(-.1, 1.7, T + .06, T + 2.6, lambda k: [pane(k, True)] + frame(k, "frame", .06) + [b(-.18, -.09, .77, .83, k[2], k[3], M["frame"])]), (-4.2, -1.3, T + .05, T + 2.75, gate)], "-x": band(g, (-4.2, -2.4), (-.9, .9), (2.4, 4.2)), "+y": band(g, (-1.9, -.4), (.4, 1.9)), "-y": band(g, (-1.9, -.4), (.4, 1.9))}, wide)
    p += walls(x0 - .12, x1 + .35, y0 - .12, y1 + .12, T + 3.2, h, "white", {"+x": band(u, (-4.3, -2.5), (-1.9, -.1), (.5, 2.3), (2.9, 4.4)), "-x": band(u, (-4.2, -2.4), (-.9, .9), (2.4, 4.2)), "+y": band(u, (-2.0, -.4), (.4, 2.0)), "-y": band(u, (-2.0, -.4), (.4, 2.0))}, wide)
    p += [b(x0 - .14, x1 + .37, y0 - .14, y1 + .14, T + 3.14, T + 3.30, M["zincflat"], .01)] + ringbox(x0 - .14, x1 + .37, y0 - .14, y1 + .14, h - .5, h - .3, .1, "teamplain", 0) + flatroof(x0 - .12, x1 + .35, y0 - .12, y1 + .12, h, "zincflat", .35)
    p += [b(x1, x1 + 2.2, -.45, 2.0, T + 2.85, T + 3.02, M["white"], .02)] + [cyl(.06, 2.85, (x1 + 2.0, y, T + 1.42), M["steel"], "Z", 10) for y in (-.3, 1.85)] + [b(x1, x1 + 1.3, -4.4, -1.1, T + 2.95, T + 3.08, M["zincflat"], .015)]
    p += [b(-.55, -.40, -.62, .62, h + .10, h + .22, M["steel"])] + [rod((-.48, s * .45, h - .1), (-.48, s * .45, h + .75), .03, M["steel"], 6) for s in (-1, 1)] + cross(-.52, 0, h + 1.05, 0, .72) + cross(x1 + .36, 4.72 - .02, T + 4.7, 0, .20)
    # On the roof: a place where drones set down, coolers
    r = h - .35; p += [cyl(1.45, .16, (-3.1, 2.8, r + .10), M["concretedark"], "Z", 32, .02), ring(1.22, r + .185, .035, "chalk", (-3.1, 2.8), 32), b(-3.55, -3.40, 2.35, 3.25, r + .18, r + .195, M["chalk"]), b(-2.80, -2.65, 2.35, 3.25, r + .18, r + .195, M["chalk"]), b(-3.42, -2.78, 2.73, 2.87, r + .18, r + .195, M["chalk"])]
    for y in (-3.6, -2.0): p += [b(-3.9, -2.5, y - .55, y + .55, r, r + .8, M["grey"], .02)] + fan(-3.55, y, r + .8, .30) + fan(-2.85, y, r + .8, .30)
    for i in range(3): o = box((1.5, 1.0, .04), (-1.35, -3.9 + i * 1.1, r + .42), M["solar"], 0); o.rotation_euler = (0, .28, 0); p.append(o)
    p += ambulance(2.95, -2.75, 0) + growth(3.9, 3.9, T, 4.3, 1.25) + flowers(.5, 2.5, 2.5, 3.0) + hedge(.5, 5.1, 4.85, 5.2, .7) + bench(1.25, 3.95, 0) + parklamp(4.9, 2.35, 2.7) + [q for y in (-.62, -4.95) for q in bollard(5.05, y)]
    return p + [b(4.4, 4.5, .55 - 1.55, .55 - 1.45, T, T + 1.7, M["steel"]), b(4.33, 4.57, -1.32, -.58, T + 1.2, T + 1.95, M["white"], .02)] + cross(4.57, -.95, T + 1.58, 0, .2), []

# ---- orchard ------------------------------------------------------------------------------------------
def fruit_tree(x, y, kind): # low and round, as they are cut; kind 0 red apples, 1 green apples, 2 in blossom
    h, r = R.uniform(2.7, 3.1), R.uniform(1.02, 1.18); top = Vector((x + R.uniform(-.1, .1), y + R.uniform(-.1, .1), T + 1.05)); p = [rod((x, y, T - .1), top, .10, M["bark"], 6), cyl(.62, .05, (x, y, T + .02), M["earth"], "Z", 14)]; mid = Vector((x, y, T + h * .62))
    leaf = "leaves" if kind == 0 else "leaves2" if kind == 1 else "leavesblossom"
    for i in range(5): a = i * 1.257 + R.random(); q = mid + Vector((cos(a) * r * .52, sin(a) * r * .52, R.uniform(-.25, .2))); p += [rod(top, q, .045, M["bark"], 4), leafage(q, 62, .17, M[leaf], r * .60, .85, .15)] + ([leafage(q, 26, .17, M["leaves2"], r * .5, .8, .2)] if kind == 2 else [])
    p.append(leafage((x, y, T + h - r * .6), 95, .17, M[leaf], r * .72, .85, .15))
    if kind < 2:
        pts = []
        for _ in range(20): a, w = R.random() * 6.28, R.uniform(-.55, .5); pts.append(mid + Vector((cos(a) * cos(w) * r * 1.02, sin(a) * cos(w) * r * 1.02, sin(w) * r * .95)))
        p.append(beads(pts, .095, "apple" if kind == 0 else "applegreen"))
    return p
def fruit_crate(x, y, m, z=None, a=0.0):
    z = T if z is None else z; p = [b(-.36, .36, s * .25 - .012, s * .25 + .012, k, k + .10, M["wood1"]) for s in (-1, 1) for k in (.03, .16)] + [b(s * .36 - .012, s * .36 + .012, -.25, .25, k, k + .10, M["wood1"]) for s in (-1, 1) for k in (.03, .16)] + [b(-.35, .35, -.24, .24, .02, .20, M["wood0"])]
    return spin(p + [beads([(-.28 + i * .14, -.18 + j * .12, .23 + R.uniform(0, .05)) for i in range(5) for j in range(4)], .075, m)], a, x, y, z)
def orchard():
    p = [b(-7.5, 7.5, -7.5, 7.5, -2.0, T - .03, M["kerb"], .05), b(-7.25, 7.25, -7.25, 7.25, T - .06, T, M["turf"]), b(1.6, 7.45, -.75, .75, T - .05, T + .025, M["gravel"]), b(-7.2, 1.7, -.55, .55, T - .05, T + .015, M["pebbles"])]
    for y, k in ((-5.95, 2), (-3.75, 0), (-1.75, 1), (1.75, 0), (3.85, 1), (6.0, 2)): # rows, with watering pipes along them
        xs = [-6.05, -3.75, -1.45, .85, 3.15, 5.55] if y < 0 else [-6.05, -3.75, -1.45, .85]
        for x in xs:
            if y == -1.75 and x > 4: continue
            p += fruit_tree(x + R.uniform(-.12, .12), y + R.uniform(-.08, .08), k)
        p.append(rod((xs[0] - .6, y + .3, T + .05), (xs[-1] + .6, y + .3, T + .05), .025, M["black"], 5))
    # The shed for the harvest
    x0, x1, y0, y1, e = 2.5, 6.4, 2.9, 6.5, T + 2.7
    p += walls(x0, x1, y0, y1, T - .05, e, "wood1", {"-y": [(-1.15, .75, T + .03, T + 2.3, lambda k: [b(-.18, -.14, k[0], k[1], k[2], k[3], M["black"])]), (1.05, 1.6, T + 1.2, T + 2.0)], "+x": [(-.5, .5, T + 1.1, T + 2.0)], "-x": [(-.5, .5, T + 1.1, T + 2.0)]}, oldwin)
    p += [b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, T - .1, T + .22, M["stonepale"], .01)] + spin(roof(y1 - y0, x1 - x0, 1.45, "tile", "wood1", .3, .25), pi / 2, (x0 + x1) / 2, (y0 + y1) / 2, e) + [b(x0 - .02, x1 + .02, y0 - .06, y0 - .015, e - .28, e - .02, M["teamplain"])]
    p += [b((x0 + x1) / 2 + s, (x0 + x1) / 2 + s + .95, y0 - .10, y0 - .04, T + .05, T + 2.3, M["doorgreen"], .01) for s in (-2.12, .78)] # its doors slide aside
    for i, (x, y, m) in enumerate(((3.0, 2.35, "apple"), (3.85, 2.3, "applegreen"), (3.0, 1.7, "apple"))): p += fruit_crate(x, y, m, None, .1 * i) + (fruit_crate(x, y, "apple", T + .30, .15) if i == 0 else [])
    p += [b(5.35, 6.75, 1.45, 2.25, T + .42, T + .50, M["wood1"], .01), rod((5.35, 1.6, T + .46), (4.55, 1.6, T + .75), .03, M["timber"], 6), rod((5.35, 2.1, T + .46), (4.55, 2.1, T + .75), .03, M["timber"], 6)] + [cyl(.28, .07, (6.05, y, T + .28), M["rubber"], "Y", 14) for y in (1.38, 2.32)] + fruit_crate(5.8, 1.85, "apple", T + .50) + fruit_crate(6.45, 1.85, "applegreen", T + .50, .1) # a cart
    p += ladder(-3.75, -2.72, T, T + 2.1, pi / 2, .42, "timber") # against a tree
    for k in range(3): p += [b(-6.95 + k * .85, -6.4 + k * .85, .85, 1.25, T + .12, T + .75, M["beeblue" if k % 2 else "timber"], .01), b(-7.0 + k * .85, -6.35 + k * .85, .8, 1.3, T + .75, T + .82, M["zinc"], .01)] # bees
    return p + [q for a, c in (((7.3, .9), (7.3, 7.3)), ((7.3, -7.3), (7.3, -.9)), ((-7.3, 7.3), (7.3, 7.3)), ((-7.3, -7.3), (7.3, -7.3)), ((-7.3, -7.3), (-7.3, 7.3))) for q in rail_fence(a, c)], []

ALL = ["school", "clinic", "orchard"]
build(wanted or ALL, (PRE + "/" if wanted else OUT) + "civic.glb")
