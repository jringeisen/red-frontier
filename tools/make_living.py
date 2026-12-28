# Builds assets/models/living.glb: the rover, the dump truck, the space suit and the people in everyday clothes, as they would really look.
# They take the place of rover.glb, suit.glb (make_models.py), truck.glb (make_modern.py) and people.glb (make_city.py).
# Parts whose name says wheel, bed, leg, arm or tool are moved by shaders/mesh.vert.hlsl about their origin. Sizes and joints must
# agree with src/app/modern.cpp (the bed's hinge, where the load lies) and src/app/people.cpp. X is forward, Y here is -Z there.
# Run: Blender -b --factory-startup -P tools/make_living.py -- <repo dir> <preview dir> [rover,truck,suit,a,b: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; chosen = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
src = open(os.path.join(argv[0], "tools/make_port.py")).read(); exec(compile(src[:src.index("# ---- the fishing boat")], "make_port.py", "exec")) # its parts only
R = random.Random(83)
def worn(key, color, rough, metal=0.0): mat(key, color, rough, metal, 0, "worn")
worn("hullw", (0.56, 0.55, 0.52), 0.42); worn("ochre", (0.46, 0.265, 0.040), 0.5); worn("tubsteel", (0.26, 0.25, 0.24), 0.55, 0.7); worn("frame2", (0.050, 0.051, 0.055), 0.6); worn("greyw", (0.22, 0.225, 0.23), 0.55)
M["teamw"] = material("team@worn", (0.9, 0.35, 0.08), 0.38); mat("tyre2", (0.034, 0.033, 0.032), 0.88); mat("screen", (0.014, 0.019, 0.024), 0.05); mat("seal", (0.022, 0.022, 0.024), 0.7); mat("chrome", (0.55, 0.55, 0.55), 0.25, 0.9); mat("alloy", (0.34, 0.34, 0.35), 0.4, 0.8)
mat("cells2", (0.012, 0.020, 0.055), 0.16, 0.2, 0, "cells"); mat("goldfoil", (0.70, 0.40, 0.11), 0.34, 0.9, 0, "foil"); mat("headlamp", (1.0, 0.95, 0.85), 0.3, 0, 4.0); mat("taillamp", (0.9, 0.06, 0.03), 0.3, 0, 1.6); mat("amber", (1.0, 0.42, 0.05), 0.35, 0, 1.8); mat("plate", (0.70, 0.70, 0.66), 0.5); mat("amberoff", (0.60, 0.22, 0.03), 0.3)

# ---- shapes --------------------------------------------------------------------------------------------
def bent(v, e): return math.copysign(abs(v) ** e, v)
class Shell: # a body with a rounded cross-section that changes along X. rows: x, half its width, bottom, top, roundness (1 round, 0.3 nearly square)
    def __init__(s, rows, steps=1): s.rows = smoothly(rows, steps) if steps > 1 else rows
    def at(s, x):
        q = s.rows; i = max(0, min(len(q) - 2, next((i for i in range(len(q) - 1) if q[i + 1][0] >= x), len(q) - 2))); a, c = q[i], q[i + 1]; t = max(0, min(1, (x - a[0]) / (c[0] - a[0]))); return [p + (r - p) * t for p, r in zip(a, c)]
    def point(s, x, a, out=0.0): _, w, lo, hi, e = s.at(x); return Vector((x, bent(cos(a), e) * (w + out), (lo + hi) / 2 + bent(sin(a), e) * ((hi - lo) / 2 + out)))
    def body(s, m, n=28): return skin([[tuple(s.point(q[0], 2 * pi * k / n)) for k in range(n)] for q in s.rows], M[m])
    def patch(s, corners, m, out=0.012, nx=4, na=4): # a sheet that lies on the shell. corners: (x, degrees) of its four corners, going round
        c = [(x, math.radians(a)) for x, a in corners]; vs = []; xa, xb = c[0][0], c[1][0]
        us = sorted({0.0, 1.0} | {round((q[0] - xa) / (xb - xa), 4) for q in s.rows if 0.02 < (q[0] - xa) / (xb - xa) < 0.98}); nx = len(us) - 1
        for i in range(nx + 1):
            for j in range(na + 1):
                u, v = us[i], j / na; x, a = [(1 - u) * ((1 - v) * c[0][k] + v * c[3][k]) + u * ((1 - v) * c[1][k] + v * c[2][k]) for k in (0, 1)]; vs.append(tuple(s.point(x, a, out)))
        fs = [(i * (na + 1) + j, (i + 1) * (na + 1) + j, (i + 1) * (na + 1) + j + 1, i * (na + 1) + j + 1) for i in range(nx) for j in range(na)]; o = mesh(vs, fs, M[m], True)
        mid = o.data.polygons[len(fs) // 2]; q = s.at(mid.center.x)
        if mid.normal.dot(mid.center - Vector((mid.center.x - 0.2 * (1 if mid.center.x > 0 else 0), 0, (q[2] + q[3]) / 2))) < 0: o.data.flip_normals()
        return o
def lathe(profile, at, m, n=24, a0=0.0, a1=2 * pi): # turned about an axle along Y. profile: (radius, y)
    x, y, z = at; whole = abs(a1 - a0 - 2 * pi) < 1e-6; k = len(profile); g = n if whole else n + 1
    vs = [(x + r * cos(a0 + (a1 - a0) * i / n), y + q, z + r * sin(a0 + (a1 - a0) * i / n)) for i in range(g) for r, q in profile]
    return closed(vs, [(i * k + j, (i + 1) % g * k + j, (i + 1) % g * k + (j + 1) % k, i * k + (j + 1) % k) for i in range(n) for j in range(k)] + ([] if whole else [tuple(range(k)), tuple(range((g - 1) * k, g * k))]), M[m], True)
def tube(points, r, m, n=8): return [rod(a, c, r, M[m], n) for a, c in zip(points, points[1:])] + [ball(r, q, M[m], 6) for q in points[1:-1]]
def plate(poly, y0, y1, m, bevel=0.0): return finish(along_y(poly, y0, y1, M[m]), M[m], bevel, 1, False)
def mirrored(f): return [q for s in (1, -1) for q in f(s)]
def lod_of(l, *parts): return parts[min(l, len(parts) - 1)]

# ---- wheels ------------------------------------------------------------------------------------------------
def tread(at, r, w, m, lod, lugs, twin=False): # a tyre with its blocks
    h = w / 2; n = (20, 14, 8)[lod]
    if lod: return [cyl(r * .985, w, at, M[m], "Y", n)]
    p = [lathe([(r * .62, -h * .9), (r * .84, -h), (r * .975, -h * .80)] + ([(r * .975, -.05), (r * .84, 0), (r * .975, .05)] if twin else []) + [(r * .975, h * .80), (r * .84, h), (r * .62, h * .9)], at, m, n)]
    if lod == 0:
        for i in range(lugs):
            for s in (1, -1):
                a = 2 * pi * (i + (.5 if s > 0 else 0)) / lugs; o = box((r * 1.9 / lugs * 1.7, h * .84, r * .05), (0, 0, 0), M[m], 0, 1); o.rotation_euler = (0, pi / 2 - a, 0); o.location = (at[0] + cos(a) * r * .978, at[1] + s * h * .50, at[2] + sin(a) * r * .978); p.append(o)
    return p
def joined(p, name, origin): return join(p, name, origin)

def rover_wheel(x, s, name, lod): # an open wheel of sprung metal with cleats: no air, no rubber
    at = (x, s * 1.30, .62); r, w = .60, .48; out = s * w / 2; p = []
    if lod == 2: return join([cyl(r, w, at, M["frame2"], "Y", 8)], name, at)
    if lod: # from further off flat marks do for the spokes and cleats
        y = at[1] + s * (w / 2 + .012); pt = lambda a, q, yy: (x + cos(a) * q, yy, .62 + sin(a) * q)
        def flat(quads, m): # facing outward, whichever way round they were given
            vs = [Vector(v) for q in quads for v in q]; fs = []
            for k in range(0, len(vs), 4):
                a, b_, c, d = vs[k:k + 4]; mid = (a + b_ + c + d) / 4 - Vector((x, at[1], .62)); side = (b_ - a).cross(c - a).dot(mid); fs.append((k, k + 1, k + 2, k + 3) if side > 0 else (k + 3, k + 2, k + 1, k))
            return mesh([tuple(v) for v in vs], fs, M[m])
        spokes = [(pt(a - .16, .12, y), pt(a + .16, .12, y), pt(a + .50, .51, y), pt(a + .41, .51, y)) for a in [k * 2 * pi / 9 for k in range(9)]]
        cleats = [(pt(a - .035, r + .012, at[1]), pt(a + .035, r + .012, at[1]), pt(a + .185, r + .012, at[1] + q * w / 2), pt(a + .115, r + .012, at[1] + q * w / 2)) for a in [k * 2 * pi / 16 for k in range(16)] for q in (1, -1)]
        return join([cyl(r, w, at, M["greyw"], "Y", 16), cyl(.52, .01, (x, at[1] + out * 1.01, .62), M["seal"], "Y", 14), flat(spokes, "alloy"), flat(cleats, "frame2"), cyl(.15, .05, (x, at[1] + out, .62), M["frame2"], "Y", 8)], name, at)
    n = 24; p.append(lathe([(r * .90, -w / 2), (r * .985, -w / 2), (r, -w * .3), (r, w * .3), (r * .985, w / 2), (r * .90, w / 2), (r * .93, 0)], at, "greyw", n))
    p += [cyl(.505, .30, at, M["seal"], "Y", 14), cyl(.17, .40, at, M["alloy"], "Y", 12), cyl(.105, .05, (x, at[1] + s * .215, .62), M["frame2"], "Y", 10)]
    for i in range(18): # cleats, bent like an arrow
        a = i * 2 * pi / 18
        for q in (1, -1): o = box((.030, w * .54, .045), (0, 0, 0), M["alloy"], 0, 1); o.rotation_mode = "ZYX"; o.rotation_euler = (0, pi / 2 - a, 0); o.rotation_euler = (Matrix.Rotation(pi / 2 - a, 3, "Y") @ Matrix.Rotation(q * .32, 3, "Z")).to_euler("ZYX"); o.location = (at[0] + cos(a) * (r + .008), at[1] + q * w * .25, at[2] + sin(a) * (r + .008)); p.append(o)
    for i in range(9): # springs between hub and rim
        a = i * 2 * pi / 9; pts = [Vector((x + cos(a + t * .55) * q, at[1] + s * (.205 - .02 * t), .62 + sin(a + t * .55) * q)) for t, q in ((0, .14), (.5, .34), (1, .54))]; p += [rod(u, v, .024, M["alloy"], 4) for u, v in zip(pts, pts[1:])]
    p += [cyl(.018, .05, (x + cos(k * pi / 3) * .125, at[1] + s * .205, .62 + sin(k * pi / 3) * .125), M["chrome"], "Y", 6) for k in range(6)]
    return join(p, name, at)
AXLES, TR = (1.72, -.62, -1.90), .60
def truck_wheel(x, s, name, lod):
    at = (x, s * 1.05, TR); w = .52; twin = x < 0; p = tread(at, TR, w, "tyre2", lod, 14, twin)
    if lod == 2: return join(p, name, at)
    if lod == 1: return join(p + [cyl(.39, .01, (x, at[1] + s * .262, TR), M["alloy"], "Y", 12), cyl(.30, .01, (x, at[1] + s * .268, TR), M["seal" if twin else "alloy"], "Y", 10)] + ([] if twin else [cyl(.045, .012, (x + cos(k * pi / 3) * .22, at[1] + s * .270, TR + sin(k * pi / 3) * .22), M["seal"], "Y", 4) for k in range(6)]) + [cyl(.12, .10, (x, at[1] + s * .25, TR), M["frame2"], "Y", 8)], name, at)
    n = 16; deep = -.10 if twin else .02 # rear rims are hollow, the front ones bulge
    p += [cyl(.40, .36, at, M["seal"], "Y", n), lathe([(.30, s * .20), (.355, s * .225), (.365, s * .262), (.385, s * .262), (.385, s * .20)], at, "alloy", n), lathe([(.02, s * (.215 + deep)), (.17, s * (.215 + deep)), (.24, s * (.175 + deep * .6)), (.33, s * .21), (.33, s * .16), (.02, s * .08)], at, "alloy", n)]
    p.append(cyl(.115, .16, (x, at[1] + s * (.20 + deep * .5), TR), M["frame2"], "Y", (16, 8)[lod], .02 if lod == 0 else 0))
    if lod == 0: p += [cyl(.020, .05, (x + cos(k * pi / 4) * .20, at[1] + s * (.225 + deep), TR + sin(k * pi / 4) * .20), M["chrome"], "Y", 4) for k in range(8)] + [cyl(.042, .03, (x + cos(k * pi / 4 + .2) * .285, at[1] + s * (.205 + deep * .2), TR + sin(k * pi / 4 + .2) * .285), M["seal"], "Y", 5) for k in range(8)]
    return join(p, name, at)

# ---- the rover ---------------------------------------------------------------------------------------------
CABIN = Shell([(-.62, .90, 1.16, 2.36, .42), (-.56, .97, 1.10, 2.44, .42), (-.30, 1.00, 1.08, 2.48, .42), (1.25, 1.00, 1.06, 2.49, .42), (1.62, .99, 1.07, 2.46, .43), (1.95, .955, 1.10, 2.30, .46), (2.22, .88, 1.16, 2.02, .50), (2.38, .76, 1.24, 1.76, .56), (2.42, .64, 1.32, 1.66, .60)])
def rover_body(name, lod):
    near = lod == 0; b_ = (lambda v: v) if near else (lambda v: 0); n = (32, 20, 12)[lod]
    p = [CABIN.body("hullw", n), b(-2.30, 2.10, -.62, .62, .74, 1.10, M["frame2"], b_(.05)), b(-2.28, -.60, -.94, .94, 1.08, 1.18, M["greyw"], b_(.02))]
    # The windscreen goes round the nose; behind it a window and a door on each side
    if lod == 2: p += [CABIN.patch([(1.66, 40), (2.25, 28), (2.25, 152), (1.66, 140)], "screen", .015, 2, 5)]
    else:
        q = (4, 3)[lod]
        p += [CABIN.patch([(1.64, 28), (2.29, 16), (2.29, 164), (1.64, 152)], "seal", .008, q, (24, 12)[lod])]
        p += [CABIN.patch(c, "screen", .020, q, (6, 3)[lod]) for c in ([(1.70, 92), (2.25, 92), (2.25, 131), (1.70, 120)], [(1.70, 88), (2.25, 88), (2.25, 49), (1.70, 60)], [(1.70, 57), (2.24, 45), (2.22, 20), (1.70, 31)], [(1.70, 123), (2.24, 135), (2.22, 160), (1.70, 149)])]
    def side(s):
        A = (lambda a: a) if s > 0 else (lambda a: 180 - a); q = [CABIN.patch([(-.52, A(-9)), (1.92, A(-9)), (1.92, A(-1)), (-.52, A(-1))], "teamw", .010, 6 if lod < 2 else 2, 1)]
        if lod == 2: return q + [CABIN.patch([(.95, A(12)), (1.48, A(12)), (1.48, A(33)), (.95, A(33))], "screen", .014, 1, 2)]
        q += [CABIN.patch([(.90, A(9)), (1.53, A(9)), (1.53, A(35)), (.90, A(35))], "seal", .008, 2, 3), CABIN.patch([(.95, A(12)), (1.48, A(12)), (1.48, A(33)), (.95, A(33))], "screen", .016, 2, 3)]
        q += [rod((1.75, s * .98, .66), (.90, s * .74, 1.02), .070, M["alloy"], (10, 6)[lod]), rod((.90, s * .74, 1.02), (0, s * .98, .66), .070, M["alloy"], (10, 6)[lod]), rod((0, s * .98, .68), (-.92, s * .74, .98), .062, M["alloy"], (10, 6)[lod]), rod((-.92, s * .74, .98), (-1.75, s * .98, .66), .062, M["alloy"], (10, 6)[lod])]
        q += [cyl(.13, .16, (x, s * .76, z), M["frame2"], "Y", (14, 8)[lod], b_(.015)) for x, z in ((.90, 1.02), (-.92, .98))] + [cyl(.14, .22, (x, s * .99, .62), M["frame2"], "Y", (14, 8)[lod]) for x in (1.75, 0, -1.75)]
        q += [cyl(.25, 1.10, (-1.72, s * .64, 1.47), M["hullw"], "X", (20, 10)[lod], b_(.09))]
        if not near: return q + [CABIN.patch([(x, A(-24)), (x + w, A(-24)), (x + w, A(40)), (x, A(40))], "seal", .008, 1, 5) for x, w in ((-.05, .018), (.62, .018))] + [CABIN.patch([(.17, A(16)), (.42, A(16)), (.42, A(29)), (.17, A(29))], "screen", .014, 1, 1)] # the hatch, simply
        q += [CABIN.patch([(x, A(-24)), (x + w, A(-24)), (x + w, A(40)), (x, A(40))], "seal", .004, 1, 8) for x, w in ((-.05, .014), (.62, .014))] + [CABIN.patch([(-.05, A(a)), (.634, A(a)), (.634, A(a + 1.2)), (-.05, A(a + 1.2))], "seal", .004, 2, 1) for a in (-24, 40)] # the outline of the hatch
        q += [CABIN.patch([(.14, A(14)), (.45, A(14)), (.45, A(31)), (.14, A(31))], "seal", .008, 2, 2), CABIN.patch([(.17, A(16)), (.42, A(16)), (.42, A(29)), (.17, A(29))], "screen", .014, 2, 2)]
        q += tube([(.55, s * 1.01, 1.62), (.55, s * 1.075, 1.62), (.55, s * 1.075, 1.90), (.55, s * 1.01, 1.90)], .014, "yellow", 6) + tube([(-.13, s * 1.0, 1.42), (-.13, s * 1.08, 1.42), (-.13, s * 1.08, 2.10), (-.13, s * 1.0, 2.10)], .014, "yellow", 6)
        q += [b(.02, .56, s * 1.0 - .13, s * 1.0 + .13, .93, .955, M["alloy"], .008)] + [rod((x, s * .95, 1.10), (x, s * 1.02, .94), .014, M["alloy"], 5) for x in (.08, .50)] # the step
        for x in (-2.02, -1.45): q.append(lathe([(.262, -.03), (.262, .03), (.245, .03), (.245, -.03)], (0, 0, 0), "alloy", 18)); q[-1].rotation_euler = (0, 0, pi / 2); q[-1].location = (x, s * .64, 1.47)
        q += [cyl(.05, .10, (-1.14, s * .64, 1.52), M["chrome"], "X", 8)] + tube([(-1.10, s * .64, 1.52), (-.95, s * .64, 1.62), (-.95, s * .52, 1.80), (-.62, s * .50, 1.86)], .020, "seal", 6)
        for x in (1.75, 0, -1.75): # mudguards
            q.append(lathe([(.695, s * .02), (.705, s * .02), (.705, s * .50), (.695, s * .50)], (x, s * 1.06, .62), "frame2", 9, pi * .27, pi * .73)); q.append(rod((x, s * .99, .75), (x, s * 1.10, 1.31), .016, M["alloy"], 5))
        q += [cyl(.080, .05, (2.505, s * .54, 1.13), M["headlamp"], "X", 16), cyl(.098, .10, (2.465, s * .54, 1.13), M["frame2"], "X", 16), cyl(.045, .04, (2.49, s * .38, 1.10), M["amberoff"], "X", 12), b(-2.32, -2.29, s * .80 - .07, s * .80 + .07, 1.09, 1.17, M["taillamp"], .006)]
        return q
    p += mirrored(side)
    # Roof: a panel in the colour of the colony between two rails, lamps, radio
    p += [b(-.10, 1.22, -.60, .60, 2.475, 2.505, M["teamw"], b_(.012))]
    if lod < 2:
        p += [b(1.36, 1.46, -.56, .56, 2.50, 2.60, M["frame2"], b_(.02))] + [cyl(.045, .03, (1.468, y, 2.55), M["headlamp"], "X", (12, 6)[lod]) for y in (-.42, -.14, .14, .42)] + [rod((-.50, .62, 2.40), (-.50, .62, 3.36), .014, M["alloy"], 5), ball(.032, (-.50, .62, 3.38), M["taillamp"], 8)]
        p += [rod((x0, s * .70, 2.56), (x1, s * .70, 2.56), .018, M["alloy"], 6) for s in (1, -1) for x0, x1 in ((-.40, 1.25),)]
        # Behind the cabin: wrapped tanks and batteries, cooling fins, the solar panel on its stand
        p += [b(-1.02, -.62, -.80, .80, 1.18, 2.12, M["goldfoil"], b_(.06)), b(-2.18, -1.18, -.30, .30, 1.18, 1.60, M["greyw"], b_(.03))]
    tilt = lambda x0, x1, y0, y1, z0, z1, m, bev=0: spinY(b(x0, x1, y0, y1, z0, z1, M[m], bev), -.12, (-1.56, 2.34))
    p += [tilt(-2.32, -.80, -1.0, 1.0, 2.30, 2.335, "alloy", b_(.008)), tilt(-2.28, -.84, -.96, .96, 2.336, 2.345, "cells2")]
    if lod == 2: return join(p, name)
    p += [rod((-1.05, s * .62, 2.05), (-1.22, s * .62, 2.32), .026, M["alloy"], 6) for s in (1, -1)] + [rod((-2.05, s * .62, 1.70), (-2.0, s * .62, 2.24), .026, M["alloy"], 6) for s in (1, -1)]
    p += [lathe([(.02, 0), (.20, .05), (.21, .05), (.02, -.02)], (0, 0, 0), "hullw", (20, 10)[lod])]; p[-1].rotation_euler = (pi / 2 - .5, 0, .5); p[-1].location = (-.36, -.50, 2.78); p += [cyl(.035, .30, (-.36, -.50, 2.62), M["alloy"], "Z", 8)]
    if near:
        p += [b(-2.10 + i * .115, -2.085 + i * .115, -.31, .31, 1.60, 1.74, M["alloy"]) for i in range(8)] + [b(-.98, -.66, s * .30 - .012, s * .30 + .012, 1.16, 2.135, M["canvas"], .004) for s in (1, -1)]
        p += [rod((x, s * .70, 2.44), (x, s * .70, 2.56), .014, M["alloy"], 5) for s in (1, -1) for x in (-.38, .42, 1.22)] + [CABIN.patch([(x, -18), (x + .012, -18), (x + .012, 198), (x, 198)], "seal", .003, 1, 28) for x in (.76, 1.58)]
        p += [b(1.98, 2.50, -.66, .66, .92, 1.02, M["teamw"], .03), cyl(.075, .46, (2.40, 0, 1.09), M["alloy"], "Y", 14), b(2.28, 2.52, -.30, -.24, 1.0, 1.18, M["frame2"], .01), b(2.28, 2.52, .24, .30, 1.0, 1.18, M["frame2"], .01), torus((2.56, .05, 1.00), .045, .013, "yellow", "Y", 12)] # winch
        p += [cyl(.030, .34, (1.52, .40, 2.62), M["alloy"], "Z", 8), box((.16, .13, .11), (1.55, .40, 2.83), M["hullw"], .02), cyl(.035, .05, (1.645, .40, 2.83), M["screen"], "X", 12)] # camera
        p += [b(-2.34, -2.26, -.62, .62, .82, 1.02, M["frame2"], .02), b(-2.36, -2.33, -.20, .20, .86, .97, M["plate"], .004), b(.30, .85, -.30, .30, .66, .76, M["goldfoil"], .03)]
    else: p += [b(1.98, 2.50, -.66, .66, .92, 1.02, M["teamw"])] + [cyl(.085, .10, (2.47, s * .54, 1.13), M["headlamp"], "X", 8) for s in (1, -1)]
    return join(p, name)
def spinY(o, a, at): # turns a part about an axis along Y through (x, z)
    x, z = at; o.matrix_world = Matrix.Translation((x, 0, z)) @ Matrix.Rotation(a, 4, "Y") @ Matrix.Translation((-x, 0, -z)) @ o.matrix_world; return o

# ---- the dump truck: made a little larger, then all of it is scaled by 0.92 ----------------------------------
CAB = [(1.12, 1.02, 2.56, 1.10), (1.42, 1.00, 2.60, 1.135), (1.80, 1.00, 2.60, 1.14), (1.96, 1.00, 2.585, 1.135), (2.66, 1.02, 2.40, 1.055), (2.80, 1.06, 2.33, 1.02), (2.88, 1.16, 2.20, .93)] # height, back, front, half its width
def cab_at(z): i = next((i for i in range(len(CAB) - 1) if CAB[i + 1][0] >= z), len(CAB) - 2); a, c = CAB[i], CAB[i + 1]; t = max(0, min(1, (z - a[0]) / (c[0] - a[0]))); return [p + (q - p) * t for p, q in zip(a, c)]
def cab_ring(z, r=.13, k=4):
    _, x0, x1, w = cab_at(z); out = []
    for cx, cy, a0 in ((x1 - r, w - r, 0), (x0 + r, w - r, pi / 2), (x0 + r, r - w, pi), (x1 - r, r - w, 1.5 * pi)): out += [(cx + r * cos(a0 + pi / 2 * i / k), cy + r * sin(a0 + pi / 2 * i / k), z) for i in range(k + 1)]
    return out
def on_front(y0, y1, z0, z1, m, out=.012, slim=0.0): # a sheet on the front of the cab; slim: how much narrower at the top
    vs = []
    for z, f in ((z0, 1), (z1, 1 - slim)):
        for y in (y0 * f, (y0 + y1) / 2 * f, y1 * f): w = cab_at(z)[3]; vs.append((cab_at(z)[2] + out - max(0, abs(y) - (w - .13)) * .5, y, z))
    return closed(vs + [(x - .03, y, z) for x, y, z in vs], [(0, 1, 4, 3), (1, 2, 5, 4), (6, 7, 10, 9), (7, 8, 11, 10), (0, 1, 7, 6), (1, 2, 8, 7), (3, 4, 10, 9), (4, 5, 11, 10), (0, 3, 9, 6), (2, 5, 11, 8)], M[m])
def on_side(s, poly, m, out=.010): # poly: (x, z)
    vs = [(x, s * (cab_at(z)[3] + out), z) for x, z in poly] + [(x, s * (cab_at(z)[3] - .03), z) for x, z in poly]; n = len(poly)
    return closed(vs, [tuple(range(n)), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], M[m])
def truck_body(name, lod):
    near = lod == 0; b_ = (lambda v: v) if near else (lambda v: 0); k = (4, 2, 1)[lod]
    p = [skin([cab_ring(q[0], .13, k) for q in CAB], M["teamw"]), b(-2.42, 2.30, .34, .46, .84, 1.12, M["frame2"]), b(-2.42, 2.30, -.46, -.34, .84, 1.12, M["frame2"]), b(-2.40, 1.0, -.34, .34, .90, 1.02, M["frame2"])]
    p += [on_front(-.98, .98, 2.00, 2.66, "seal", .010, .07), on_front(-.93, .93, 2.05, 2.61, "screen", .022, .07), on_front(-.80, .80, 1.24, 1.84, "seal", .014), b(2.36, 2.72, -1.15, 1.15, .70, 1.12, M["greyw"], b_(.06))]
    win = [(1.36, 1.98), (2.40, 1.98), (2.27, 2.62), (1.36, 2.62)]; inner = [(1.41, 2.03), (2.33, 2.03), (2.22, 2.57), (1.41, 2.57)]
    p += [q for s in (1, -1) for q in ([on_side(s, win, "seal")] if lod < 2 else []) + [on_side(s, inner, "screen", .020), b(2.62, 2.765, s * .93 - .17, s * .93 + .17, .86, 1.06, M["headlamp"], b_(.015))]]
    if lod == 2: return join(p, name)
    for z in (1.34, 1.48, 1.62, 1.76): p.append(b(2.60, 2.638, -.76, .76, z - .022, z + .022, M["alloy"], b_(.008)))
    def side(s):
        q = [cyl(.30, 1.10, (.32, s * .84, .82), M["alloy"], "X", (22, 10)[lod], b_(.03))] if s < 0 else [b(-.02, .72, .52, 1.10, .58, 1.06, M["greyw"], b_(.03))]
        q += [lathe([(.68, -s * .27), (.70, -s * .27), (.70, s * .27), (.68, s * .27)], (x, s * 1.05, TR), "seal", (12, 6)[lod], pi * a0, pi * a1) for x, a0, a1 in ((1.72, .02, .98), (-.62, .20, .86), (-1.90, .14, .80))]
        q += tube([(2.36, s * 1.08, 2.62), (2.62, s * 1.32, 2.60), (2.62, s * 1.32, 2.02), (2.44, s * 1.12, 1.96)], .016, "seal", (6, 4)[lod]) + [b(2.56, 2.65, s * 1.33 - .10, s * 1.33 + .10, 2.10, 2.54, M["seal"], b_(.03)), b(2.548, 2.562, s * 1.33 - .08, s * 1.33 + .08, 2.13, 2.51, M["chrome"])]
        q += [b(-2.50, -2.42, s * .78 - .17, s * .78 + .17, .86, .98, M["taillamp"], b_(.01)), b(-2.45, -2.425, s * 1.05 - .24, s * 1.05 + .24, .30, .84, M["seal"])]
        if not near: return q
        line = lambda poly: on_side(s, poly, "seal", .003)
        q += [line([(1.30, 1.16), (1.312, 1.16), (1.312, 2.72), (1.30, 2.72)]), line([(2.425, 1.42), (2.437, 1.42), (2.437, 1.94), (2.425, 1.94)]), line([(1.30, 2.71), (2.27, 2.71), (2.27, 2.722), (1.30, 2.722)])] # the door
        q += [on_side(s, [(1.40, 1.72), (1.58, 1.72), (1.58, 1.80), (1.40, 1.80)], "seal", .004), rod((1.42, s * 1.165, 1.775), (1.56, s * 1.165, 1.775), .013, M["chrome"], 6), rod((1.22, s * 1.17, 1.45), (1.22, s * 1.14, 2.45), .014, M["chrome"], 6)]
        q += [b(2.12, 2.44, s * 1.12 - .13, s * 1.12 + .10, z, z + .035, M["alloy"], .006) for z in (.50, .80)] + [b(2.10, 2.13, s * 1.02, s * 1.2, .48, 1.10, M["frame2"]), cyl(.052, .03, (2.735, s * .60, .93), M["headlamp"], "X", 14), b(2.69, 2.735, s * 1.125 - .022, s * 1.125 + .032, .84, 1.02, M["amberoff"], .008), torus((2.70, s * .42, .80), .045, .014, "yellow", "Y", 10)]
        q += [b(x - .03, x + .03, s * .84 - .305, s * .84 + .305, .50, 1.13, M["frame2"], .008) for x in ((.0, .62) if s < 0 else ())] + [rod((2.50, s * .60, 1.94), (2.545, s * .12, 2.12), .010, M["seal"], 5), rod((2.555, s * .10, 2.06), (2.42, s * .52, 2.36), .009, M["seal"], 5)] # wipers
        q += [b(x - .04, x + .04, s * .28, s * .80, .52, .66, M["frame2"], .01) for x in AXLES] + [rod((-1.26, s * .52, .72), (x, s * .60, .70), .05, M["frame2"], 7) for x in (-.62, -1.90)]
        q += [cyl(.022, .05, (-2.0 + i * .8, s * 1.155, .98), M["amber"], "Y", 8) for i in range(0)] + [b(1.6, 1.68, s * .80, s * .88, 2.86, 2.93, M["amberoff"], .01)]
        return q
    p += mirrored(side)
    p += tube([(.945, .96, .95), (.945, .96, 1.55)], .05, "frame2", (8, 6)[lod]) + [cyl(.072, .95, (.945, .96, 1.98), M["alloy"], "Z", (16, 8)[lod], b_(.02)), rod((.945, .96, 2.40), (.945, .96, 2.98), .045, M["chrome"], (12, 6)[lod]), cyl(.075, .60, (.945, -.92, 1.85), M["frame2"], "Z", (16, 8)[lod], b_(.03))] # exhaust, air filter
    p += [rod((-.35, 0, 1.00), (.30, 0, 1.30), .10, M["chrome"], (12, 6)[lod]), cyl(.075, .13, (1.50, .45, 2.95), M["amber"], "Z", (14, 8)[lod], b_(.02)), cyl(.085, .03, (1.50, .45, 2.885), M["seal"], "Z", (14, 8)[lod])]
    visor = lambda y0, y1: closed([(cab_at(2.68)[2] + .02, y0, 2.70), (cab_at(2.68)[2] + .02, y1, 2.70), (2.62, y1 * .98, 2.60), (2.62, y0 * .98, 2.60)] + [(cab_at(2.68)[2] + .02, y0, 2.675), (cab_at(2.68)[2] + .02, y1, 2.675), (2.61, y1 * .98, 2.575), (2.61, y0 * .98, 2.575)], [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], M["seal"])
    p.append(visor(-1.0, 1.0))
    if near:
        p += [b(2.715, 2.73, -.26, .26, .76, .87, M["plate"], .004), on_front(-.30, .30, 1.87, 1.93, "chrome", .016), b(2.60, 2.66, -.50, .50, 1.14, 1.20, M["alloy"], .01)] + [b(2.64, 2.648, -.10, .10, 1.50, 1.60, M["chrome"], .01)]
        p += [cyl(.030, .40, (1.80, -.45, 2.93), M["chrome"], "X", 10), cyl(.06, .06, (2.03, -.45, 2.93), M["chrome"], "X", 12, 0, .035), b(1.25, 1.75, -.35, .20, 2.87, 2.92, M["frame2"], .015)] + [b(x - .05, x + .05, -.36, .36, .86, 1.10, M["frame2"]) for x in (-2.3, -1.26, 0, .8)]
        p += [cyl(.13, .40, (-1.26, 0, .80), M["frame2"], "X", 12), rod((-.35, 0, .72), (1.2, 0, .82), .05, M["alloy"], 8), b(-2.48, -2.40, -1.02, 1.02, .52, .62, M["greyw"], .01)] + [cyl(.012, .25, (.945, .96 + .068 * cos(a), 1.98 + .3 * sin(a)), M["seal"], "Z", 5) for a in (0, 2, 4)]
        p += [cyl(.012, .6, (1.15, -.95, 3.0), M["seal"], "Z", 4, 0, .006)]
    return join(p, name)
def truck_bed(name, lod): # turns about its hinge at the back
    near = lod == 0; b_ = (lambda v: v) if near else (lambda v: 0); x0, x1 = -2.56, .84; m = "ochre"
    U = lambda w, lo, hi, r: [(-w - .05, hi), (-w, lo + r)] + ([(-w + r * .3, lo + r * .3)] if lod < 2 else []) + [(-w + r, lo), (w - r, lo)] + ([(w - r * .3, lo + r * .3)] if lod < 2 else []) + [(w, lo + r), (w + .05, hi)]
    out, inn = U(1.12, 1.28, 2.26, .26), U(1.07, 1.40, 2.26, .24); tub = out + inn[::-1] # a trough with thick walls
    p = [along_x(tub, x0, x1, M[m]), skin([[(x, y, z) for y, z in [(q[0] * .998, q[1] + .004) for q in inn] + [(q[0] * .985, q[1] + .010 if q[1] < 2 else q[1]) for q in inn[::-1]]] for x in (x0 + .05, x1 - .05)], M["tubsteel"], False)]
    p += [b(x1 - .07, x1 + .01, -1.14, 1.14, 1.34, 2.56, M[m], b_(.015)), b(x1 - .085, x1 - .068, -1.06, 1.06, 1.42, 2.50, M["tubsteel"]), b(x0 - .06, x0 + .02, -1.10, 1.10, 1.36, 2.14, M[m], b_(.012)), b(x0 + .018, x0 + .034, -1.04, 1.04, 1.42, 2.10, M["tubsteel"])]
    p += [b(x0, x1, s * 1.17 - .06, s * 1.17 + .06, 2.22, 2.33, M[m], b_(.018)) for s in (1, -1)]
    if lod == 2: return join(p, name, (-2.45, 0, 1.28))
    ribs = [x0 + .08 + i * (x1 - x0 - .16) / 6 for i in range(7)]
    for s in (1, -1): p += [closed([(x + dx, s * y, z) for dx in (-.045, .045) for y, z in ((1.10, 1.56), (1.17, 1.60), (1.225, 2.23), (1.14, 2.23))], [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], M[m]) for x in ribs]
    p += [b(x - .04, x + .04, -.86, .86, 1.20, 1.29, M["frame2"]) for x in ribs[::1 if near else 2]] + [b(x0 - .02, x1 - .1, s * .40 - .05, s * .40 + .05, 1.14, 1.28, M["frame2"]) for s in (1, -1)]
    if near:
        p += [b(x0 - .10, x0 - .055, y - .035, y + .035, 1.38, 2.12, M[m], .008) for y in (-.98, -.50, 0, .50, .98)] + [b(x0 - .10, x0 - .055, -1.08, 1.08, z - .035, z + .035, M[m], .008) for z in (1.42, 2.08)]
        p += [cyl(.045, .16, (x0 - .03, s * 1.12, 2.22), M["alloy"], "Y", 12) for s in (1, -1)] + [b(x0 - .06, x0 + .10, s * 1.12 - .03, s * 1.12 + .03, 2.10, 2.30, M["frame2"], .01) for s in (1, -1)] + [cyl(.07, .24, (-2.45, s * .40, 1.20), M["alloy"], "Y", 14) for s in (1, -1)]
        p += [b(x1 - .0, x1 + .05, y - .04, y + .04, 1.36, 2.52, M[m], .01) for y in (-.95, -.32, .32, .95)] + [b(x1 - .10, x1 + .22, -1.14, 1.14, 2.53, 2.58, M[m], .012)] # a lip over the back of the cab
        for i in range(34): # what the last load left
            x, y, r = R.uniform(x0 + .2, x1 - .2), R.gauss(0, .42), R.uniform(.02, .055); bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r, location=(x, max(-.8, min(.8, y)), 1.415 + r * .4)); p.append(finish(bpy.context.object, M["earth"], 0, 1, False))
    return join(p, name, (-2.45, 0, 1.28))

# ---- all together ----------------------------------------------------------------------------------------
def vehicle(kind):
    out = []
    for lod in range(3):
        if kind == "rover": objs = [rover_body(f"rover_lod{lod}_body", lod)] + [rover_wheel(x, s, f"rover_lod{lod}_wheel{i}{'ab'[s > 0]}", lod) for i, x in enumerate((1.75, 0, -1.75)) for s in (1, -1)]
        else:
            objs = [truck_body(f"truck_lod{lod}_body", lod), truck_bed(f"truck_lod{lod}_bed", lod)] + [truck_wheel(x, s, f"truck_lod{lod}_wheel{i}{'ab'[s > 0]}", lod) for i, x in enumerate(AXLES) for s in (1, -1)]
            for o in objs:
                for v in o.data.vertices: v.co *= .92
                o.location *= .92
        out.append(objs)
    return out
def finished(groups, floor=.42): # triangles, and shade in the corners
    everything = [o for g in groups for o in g]
    for o in everything: q = o.modifiers.new("t", "TRIANGULATE"); q.keep_custom_normals = True; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
    sc = bpy.context.scene; bpy.ops.mesh.primitive_plane_add(size=60); ground = bpy.context.object
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32; w = bpy.data.worlds.get("w") or bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 1.2; sc.render.bake.target = "VERTEX_COLORS"
    for g in groups:
        for o in g:
            for q in bpy.data.objects: q.hide_render = q not in (g if "wheel" not in o.name and "leg" not in o.name and "arm" not in o.name else [o]) and q != ground
            at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
            bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
            for v in o.data.color_attributes["Color"].data: k = floor + (1 - floor) * v.color[0]; v.color = (k, k, k, 1)
        print("MODEL", g[0].name, sum(tris(o) for o in g), "triangles, of these the first part", tris(g[0]))
    bpy.data.objects.remove(ground)
def look(name, prefix, frm, at, lens=50, size=(1000, 700)): # a picture for checking by eye
    sc = bpy.context.scene; cam = bpy.data.objects.get("cam")
    if not cam:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; bpy.ops.object.light_add(type="SUN", rotation=(.75, .25, .7)); bpy.context.object.data.energy = 4; sc.world.use_nodes = True
        for q in sc.world.node_tree.nodes:
            if q.type == "BACKGROUND": q.inputs[0].default_value = (.45, .5, .58, 1); q.inputs[1].default_value = .9
        sc.cycles.samples = 16; sc.cycles.use_denoising = True; sc.view_settings.view_transform = "Standard"
    for o in bpy.data.objects:
        if o.type == "MESH": o.hide_render = not o.name.startswith(prefix)
    frm, at = Vector(frm), Vector(at); cam.data.lens = lens; cam.location = frm; cam.rotation_euler = (at - frm).to_track_quat("-Z", "Y").to_euler(); sc.render.resolution_x, sc.render.resolution_y = size; sc.render.filepath = f"{PRE}/{name}.png"; bpy.ops.render.render(write_still=True)

# ---- people: 1.95 m, the same joints for all, so that everyone walks, digs and carries alike ------------------
HIP, SHOULDER = .92, 1.46
mat("suit", (0.60, 0.59, 0.56), 0.85, 0, 0, "cloth"); mat("suitgrey", (0.30, 0.30, 0.30), 0.85, 0, 0, "cloth"); mat("shell", (0.62, 0.61, 0.59), 0.35); mat("glove", (0.16, 0.17, 0.19), 0.8); mat("gold", (0.62, 0.36, 0.09), 0.10, 0.9); mat("hose", (0.10, 0.12, 0.16), 0.6)
M["teamc"] = material("team@cloth", (0.9, 0.35, 0.08), 0.8); mat("jeans", (0.040, 0.060, 0.115), 0.92, 0, 0, "cloth"); mat("chino", (0.205, 0.160, 0.100), 0.92, 0, 0, "cloth"); mat("shirta", (0.40, 0.39, 0.36), 0.9, 0, 0, "cloth"); mat("shirtb", (0.10, 0.185, 0.21), 0.9, 0, 0, "cloth")
mat("skina", (0.27, 0.135, 0.075), 0.55); mat("skinb", (0.52, 0.31, 0.215), 0.55); mat("haira", (0.022, 0.015, 0.011), 0.6); mat("hairb", (0.13, 0.055, 0.022), 0.6); mat("shoe", (0.085, 0.055, 0.036), 0.7); mat("sole", (0.33, 0.32, 0.30), 0.8); mat("eye", (0.02, 0.016, 0.014), 0.2); mat("lip", (0.30, 0.13, 0.10), 0.6); mat("handle", (0.33, 0.21, 0.10), 0.7)
def limb(rows, m, n=12, steps=2, y=0.0): # a soft upright shape. rows: height, middle in x, half depth, half width, middle in y
    rows = [tuple(q) + (0.0,) * (5 - len(q)) for q in rows]; rows = smoothly(rows, steps) if steps > 1 else rows; return skin([[(x + a * cos(2 * pi * k / n), y + e + w * sin(2 * pi * k / n), z) for k in range(n)] for z, x, a, w, e in rows], M[m])
def foot(y, m, sole, big=1.0): # shoe and sole, toes forward
    f = Shell([(-.105, .030, .035, .085, .7), (-.085, .046, .030, .125, .7), (-.02, .050, .030, .140, .75), (.05, .050, .030, .115, .75), (.12, .054, .030, .088, .75), (.175, .046, .030, .072, .8), (.200, .022, .035, .055, .9)]); q = [f.body(m, 10)]
    q.append(skin([[(x, w * 1.12 * k, z) for k, z in ((-1, 0), (1, 0), (1, .036), (-1, .036))] for x, w in ((-.11, .036), (-.085, .048), (.05, .050), (.12, .055), (.178, .046), (.205, .022))], M[sole], False))
    for o in q:
        for v in o.data.vertices: v.co = Vector((v.co.x * big, v.co.y * big * 1.02 + y, v.co.z * (big * 1.1)))
    return q
def hand(x, y, z, m, k=1.0, s=1): # hangs from the wrist at z, a little closed
    f = [limb([(z - .095 * k, x + .012, .034 * k, .016 * k), (z - .05 * k, x + .008, .040 * k, .018 * k), (z, x, .028 * k, .021 * k)], m, 8, 1, y)]
    for i in range(4): dx = (.026 - i * .017) * k; f += [rod((x + .012 + dx, y, z - .085 * k), (x + .020 + dx, y, z - .130 * k), .0095 * k, M[m], 6), rod((x + .020 + dx, y, z - .128 * k), (x + .024 + dx, y - s * .018 * k, z - .160 * k), .0085 * k, M[m], 6)]
    return f + [rod((x + .025 * k, y, z - .035 * k), (x + .058 * k, y - s * .010 * k, z - .080 * k), .0115 * k, M[m], 6)]
def pleats(z0, z1, a, w, x0, x1, n, deep=.012): # the bellows of a joint
    return [(z0 + (z1 - z0) * i / (2 * n), x0 + (x1 - x0) * i / (2 * n), a + (deep if i % 2 else 0), w + (deep if i % 2 else 0)) for i in range(2 * n + 1)]
def suit():
    body = [limb([(.80, 0, .10, .14), (.86, 0, .150, .205), (.96, 0, .165, .220), (1.06, 0, .160, .210), (1.18, 0, .170, .225), (1.32, 0, .180, .250), (1.42, 0, .165, .240), (1.49, 0, .125, .175), (1.53, 0, .115, .125)], "suit", 20)]
    body += [lathe([(.150, -.018), (.172, -.018), (.172, .018), (.150, .018)], (0, 0, 0), "chrome", 24), lathe([(.168, -.02), (.178, -.02), (.178, .02), (.168, .02)], (0, 0, 0), "seal", 20)]
    body[-2].rotation_euler = (pi / 2, 0, 0); body[-2].location = (.005, 0, 1.535); body[-1].rotation_euler = (pi / 2, 0, 0); body[-1].location = (0, 0, 1.04); body[-1].scale = (.96, 1.0, 1.26)
    body += [ball(.205, (.0, 0, 1.725), M["shell"], 24, (1, .97, 1.02)), ball(.192, (.040, 0, 1.728), M["gold"], 24, (1, .90, .80))]
    hood = Shell([(-.09, .197, 1.56, 1.915, 1.0), (.03, .212, 1.60, 1.945, 1.0), (.115, .192, 1.66, 1.925, 1.0)]) # shades the visor
    body.append(hood.patch([(-.08, 8), (.11, 30), (.11, 150), (-.08, 172)], "shell", .010, 2, 12)); o = body[-1]; q = o.modifiers.new("s", "SOLIDIFY"); q.thickness = .014; q.offset = 0; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="s")
    for s in (1, -1): body += [box((.07, .035, .055), (.075, s * .212, 1.80), M["shell"], .012), cyl(.020, .02, (.118, s * .212, 1.80), M["headlamp"], "X", 10)]
    # The pack that keeps them alive, with its hoses; controls on the chest
    body += [box((.22, .44, .66), (-.265, 0, 1.27), M["shell"], .05, 3), box((.05, .34, .30), (-.375, 0, 1.36), M["shell"], .02), b(-.404, -.398, -.13, .13, 1.40, 1.48, M["team"]), box((.18, .36, .10), (-.27, 0, 1.63), M["shell"], .03), b(-.382, -.370, -.19, .19, .985, 1.055, M["seal"], .004), cyl(.03, .06, (-.27, .12, 1.70), M["amberoff"], "Z", 10), cyl(.008, .28, (-.30, -.14, 1.80), M["seal"], "Z", 5)]
    body += [box((.10, .27, .17), (.195, 0, 1.27), M["suitgrey"], .025), b(.244, .250, -.105, .02, 1.28, 1.335, M["screen"]), cyl(.016, .02, (.25, .075, 1.31), M["taillamp"], "X", 8), cyl(.016, .02, (.25, .075, 1.245), M["amberoff"], "X", 8), cyl(.02, .025, (.25, -.06, 1.225), M["chrome"], "X", 10)]
    for s in (1, -1): body += tube([(.17, s * .10, 1.20), (.20, s * .19, 1.13), (.06, s * .262, 1.16), (-.16, s * .20, 1.20)], .017, "hose", 7) + [rod((.10, s * .13, 1.505), (.165, s * .125, 1.34), .022, M["suitgrey"], 6), rod((.10, s * .13, 1.505), (-.16, s * .15, 1.52), .022, M["suitgrey"], 6)]
    body += [b(.158, .175, -.12, -.04, 1.385, 1.43, M["team"]), box((.05, .10, .11), (.10, .205, .97), M["suitgrey"], .015), box((.05, .10, .11), (.10, -.205, .97), M["suitgrey"], .015)]
    parts = [("body", join(body, "body"))]
    for n, s in (("legL", 1), ("legR", -1)):
        y = s * .125; p = [limb([(.94, 0, .10, .09), (.90, 0, .125, .110), (.78, .005, .122, .108), (.64, .01, .108, .098)] + pleats(.60, .46, .098, .092, .014, .014, 3)[::1] + [(.42, .008, .100, .092), (.30, 0, .098, .088), (.18, -.004, .092, .082)], "suit", 14, 1, y)]
        p += [limb([(.70, .008, .116, .105), (.66, .008, .114, .103)], "teamc", 14, 1, y), limb([(.21, 0, .100, .090), (.19, 0, .108, .096), (.13, 0, .104, .090), (.08, 0, .095, .080)], "shell", 14, 1, y)] + foot(y, "shell", "seal", 1.42) + [box((.03, .15, .12), (.125, y, .53), M["suitgrey"], .012), b(-.02, .10, y - .076, y + .076, .125, .142, M["seal"])]
        parts.append((n, join(p, n, (0, y, HIP))))
    for n, s in (("armL", 1), ("armR", -1)):
        y = s * .315; p = [ball(.112, (0, y - s * .03, SHOULDER - .01), M["suit"], 14, (1.05, 1, 1.05)), limb(pleats(1.44, 1.34, .086, .084, 0, 0, 2) + [(1.30, 0, .088, .086), (1.24, .002, .084, .080)] + pleats(1.21, 1.10, .074, .072, .004, .014, 3, .010) + [(1.06, .018, .078, .074), (.96, .030, .070, .066), (.90, .034, .062, .060)], "suit", 14, 1, y)]
        p += [limb([(1.285, 0, .093, .091), (1.245, .002, .091, .088)], "teamc", 14, 1, y), limb([(.905, .034, .070, .068), (.875, .036, .070, .068)], "chrome", 16, 1, y)] + hand(.038, y, .875, "glove", 1.45, s) + [box((.055, .02, .075), (.03, y + s * .074, .985), M["seal"], .006), b(.012, .048, y + s * .083, y + s * .086, .965, 1.005, M["screen"])]
        parts.append((n, join(p, n, (0, y, SHOULDER))))
    return parts + [("tool", pick(-.315))]
def pick(y): # held in the right hand; swung with it
    p = [limb([(-.14, 0, .017, .014), (.30, 0, .014, .012), (.70, 0, .017, .014)], "handle", 8, 1)]; p[0].rotation_euler = (0, pi / 2, 0); p[0].location = (0, y, .79)
    arc = [Vector((.70 - .05 * abs(t) ** 1.6, y, .79 + .27 * t)) for t in (-1, -.55, 0, .55, 1)]; p += [cyl((.012 + .010 * (1 - abs(i - 1.5) / 1.5)), (c - a).length, (0, 0, 0), M["alloy"], "Z", 6) for i, (a, c) in enumerate(zip(arc, arc[1:]))]
    for o, (a, c) in zip(p[1:], zip(arc, arc[1:])): o.rotation_euler = (c - a).to_track_quat("Z", "Y").to_euler(); o.location = (a + c) / 2
    return join(p + [box((.05, .045, .075), (.70, y, .79), M["frame2"], .008)], "tool", (0, y, SHOULDER))
def person(who):
    w = who == "b"; k = .90 if w else 1.0; top, legs, skinm, hair = "shirt" + who, "chino" if w else "jeans", "skin" + who, "hair" + who
    body = [limb([(.80, -.01, .07, .10), (.86, -.01, .108, .162 if w else .152), (.94, -.008, .112, .168 if w else .155), (1.00, 0, .100, .145)], legs, 16), limb([(1.00, 0, .104, .148 * (1 if w else 1.02)), (1.02, 0, .108, .150), (1.045, 0, .104, .146)], "seal", 16, 1), b(.100, .112, -.022, .022, 1.005, 1.04, M["chrome"])]
    body += [limb([(.985, 0, .102, .147), (1.08, .004, .100, .138 * k), (1.20, .010, .112, .165 * k), (1.32, .008, .118, .196 * k), (1.39, -.002, .102, .212 * k), (1.435, -.008, .080, .180 * k), (1.468, -.010, .062, .110 * k), (1.490, -.008, .054, .066)], top, 18)]
    vest = [(1.00, 0, .122, .164 * (1.02 if w else 1)), (1.08, .004, .120, .156 * k), (1.20, .010, .132, .182 * k), (1.32, .008, .137, .206 * k), (1.39, -.002, .120, .206 * k), (1.440, -.009, .094, .164 * k), (1.474, -.012, .076, .100 * k)] # a padded waistcoat, open in front
    rows = smoothly(vest, 3); n = 22; vs = [(x + a * cos(t), e * sin(t), z) for z, x, a, e in rows for t in [math.radians(17 + 326 * j / n) for j in range(n + 1)]]
    o = mesh(vs, [(i * (n + 1) + j, i * (n + 1) + j + 1, (i + 1) * (n + 1) + j + 1, (i + 1) * (n + 1) + j) for i in range(len(rows) - 1) for j in range(n)], M["teamc"], True); q = o.modifiers.new("s", "SOLIDIFY"); q.thickness = .016; q.offset = -1; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="s"); body.append(o)
    for z in (1.10, 1.22, 1.33): # quilted seams
        _, x, a, e = min(rows, key=lambda q: abs(q[0] - z)); body.append(mesh([(x + (a + .003) * cos(t), (e + .003) * sin(t), z + dz) for dz in (-.004, .004) for t in [math.radians(17 + 326 * j / n) for j in range(n + 1)]], [(j, j + 1, n + 2 + j, n + 1 + j) for j in range(n)], M["seal"], True))
    # Neck and head
    body += [limb([(1.44, -.012, .058, .062), (1.50, -.006, .050 * k, .050 * k), (1.60, .006, .050 * k, .048 * k)], skinm, 12), limb([(1.560, .042, .020, .024), (1.572, .036, .046, .044), (1.605, .022, .076, .062), (1.655, .012, .090, .073), (1.710, .006, .096, .077), (1.765, .000, .094, .075), (1.810, -.006, .070, .058), (1.832, -.008, .022, .020)], skinm, 16)]
    body += [limb([(1.655, .104, .010, .014), (1.668, .108, .013, .013), (1.70, .100, .008, .008), (1.72, .094, .004, .005)], skinm, 6, 1), b(.088, .0985, -.022, .022, 1.622, 1.630, M["lip"], .002)]
    for s in (1, -1): body += [ball(.010, (.094, s * .032, 1.712), M["eye"], 8), ball(.020, (.0, s * .078, 1.690), M[skinm], 8, (.8, .4, 1.4)), rod((.0965, s * .020, 1.735), (.088, s * .046, 1.737), .0045, M[hair], 4)]
    if w: body += [limb([(1.555, -.070, .030, .062), (1.62, -.052, .055, .082), (1.69, -.030, .078, .089), (1.75, -.014, .092, .088), (1.80, -.008, .092, .080), (1.838, -.010, .062, .055), (1.856, -.012, .018, .018)], hair, 16)] + [limb([(1.58, .012, .018, .010, s * .080), (1.68, .018, .026, .013, s * .080), (1.77, .024, .036, .016, s * .068)], hair, 8) for s in (1, -1)]
    else: body += [limb([(1.62, -.060, .034, .062), (1.68, -.036, .066, .079), (1.74, -.020, .082, .083), (1.79, -.012, .088, .078), (1.83, -.010, .058, .050), (1.845, -.010, .018, .018)], hair, 16), limb([(1.762, -.004, .104, .086), (1.80, -.006, .102, .084), (1.835, -.008, .082, .068), (1.855, -.010, .030, .026)], "teamc", 18), skin([[(x, e * j, 1.772 - .25 * max(0, x - .09) ** 1.3 - .012 * abs(j) + dz) for dz, js in ((0, (-1, -.5, 0, .5, 1)), (-.007, (1, .5, 0, -.5, -1))) for j in js] for x, e in ((.075, .072), (.125, .066), (.160, .045), (.172, .020))], M["teamc"])] # a cap
    parts = [("body", join(body, "body"))]
    for n, s in (("legL", 1), ("legR", -1)):
        y = s * .088; p = [limb([(.94, -.012, .070, .066), (.88, -.010, .094, .078), (.76, 0, .086, .075), (.62, .008, .070, .062), (.50, .012, .061, .056), (.44, .008, .060, .055), (.32, -.008, .059, .052), (.18, -.004, .052, .048), (.095, .004, .056, .050)], legs, 14, 2, y)] + foot(y, "shoe", "sole"); parts.append((n, join(p, n, (0, y, HIP))))
    for n, s in (("armL", 1), ("armR", -1)):
        y = s * (.190 * k + .020); p = [limb([(1.475, -.008, .030, .022, -s * .035), (1.455, -.006, .055, .050, -s * .015), (1.40, -.004, .060, .054), (1.30, 0, .053, .048), (1.20, .002, .049, .044), (1.17, .003, .050, .046)], top, 12, 2, y), limb([(1.19, .003, .036, .034), (1.12, .006, .038, .036), (1.05, .014, .037, .034), (.94, .028, .028, .025), (.89, .033, .023, .022)], skinm, 10, 1, y)] + hand(.035, y, .895, skinm, 1.0, s) + ([cyl(.031, .022, (.030, y, .925), M["seal"], "Z", 10)] if s > 0 else [])
        parts.append((n, join(p, n, (0, y, SHOULDER))))
    return parts + [("tool", pick(-(.190 * k + .020)))]
def walker(k):
    near = suit() if k == "suit" else person(k); far = []
    for n, o in near: o.name = o.data.name = f"{k}_lod0_{n}"
    for n, o in near:
        q = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
        q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = f"{k}_lod1_{n}"; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q; m = q.modifiers.new("d", "DECIMATE"); m.ratio = .19; bpy.ops.object.modifier_apply(modifier="d"); far.append(q)
    return [[o for _, o in near], far]
PEOPLE = {k: (lambda k=k: walker(k)) for k in ("suit", "a", "b")}
groups = []
for k in chosen or ["rover", "truck", "suit", "a", "b"]: groups += PEOPLE[k]() if k in PEOPLE else vehicle(k)
finished(groups)
if not chosen: export(OUT + "living.glb")
else:
    for k in chosen:
        if k in ("rover", "truck"): look(k + "_front", k + "_lod0", (6.6, -5.6, 3.9), (0, 0, 1.2)); look(k + "_back", k + "_lod0", (-6.2, -6.0, 5.2), (0, 0, 1.2)); look(k + "_lod1", k + "_lod1", (6.6, -5.6, 3.9), (0, 0, 1.2)); look(k + "_lod2", k + "_lod2", (-6.2, -6.0, 5.2), (0, 0, 1.2))
        else: look(k + "_front", k + "_lod0", (2.9, -1.9, 1.7), (0, 0, .95), 55, (700, 900)); look(k + "_back", k + "_lod0", (-2.6, -2.3, 1.9), (0, 0, .95), 55, (700, 900)); look(k + "_lod1", k + "_lod1", (2.9, -1.9, 1.7), (0, 0, .95), 55, (700, 900))
