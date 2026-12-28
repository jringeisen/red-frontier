# Builds assets/models/base.glb: the buildings of the Mars base (all but dome and storage, which are in make_real.py), as they
# would really look. A model here takes the place of the one with the same name in the older files.
# Run: Blender -b --factory-startup -P tools/make_base.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; some = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_real.py")).read(), "make_real.py", "exec"))
pi, cos, sin = math.pi, math.cos, math.sin
mat("gold", (0.72, 0.43, 0.13), 0.3, 0.9, 0, "foil"); mat("silver", (0.55, 0.55, 0.56), 0.3, 0.9, 0, "foil"); mat("deck", (0.27, 0.255, 0.24), 0.9, 0, 0, "scorch"); mat("scorched", (0.10, 0.095, 0.09), 0.6, 0.6)
mat("dirt", (0.22, 0.105, 0.06), 0.97, 0, 0, "soil"); mat("mark", (0.55, 0.53, 0.49), 0.85); mat("markyellow", (0.50, 0.31, 0.05), 0.85); mat("cable", (0.05, 0.05, 0.055), 0.6); mat("copper", (0.42, 0.20, 0.11), 0.4, 0.8)
mat("leavescrop", (0.115, 0.22, 0.045), 0.8, 0, 0, "leaves"); mat("leavesfresh", (0.17, 0.27, 0.05), 0.8, 0, 0, "leaves"); mat("purple", (0.95, 0.50, 0.88), 0.4, 0, 1.5); mat("green", (0.2, 1.0, 0.45), 0.4, 0, 1.6); mat("blue", (0.35, 0.75, 1.0), 0.35, 0, 1.4); mat("ingot", (0.50, 0.42, 0.33), 0.35, 0.9); mat("water", (0.06, 0.20, 0.24), 0.05); mat("gravel", (0.17, 0.125, 0.10), 0.95, 0, 0, "soil"); mat("aqua", (0.14, 0.34, 0.42), 0.45, 0, 0, "panel")

# ---- parts -------------------------------------------------------------------------------------------
def lathe(prof, at, m, n=28): # turns a line of (radius, height) about an upright axis
    vs = [(r * cos(2 * pi * i / n), r * sin(2 * pi * i / n), z) for i in range(n) for r, z in prof]; k = len(prof)
    o = mesh(vs, [(i * k + j, (i + 1) % n * k + j, (i + 1) % n * k + j + 1, i * k + j + 1) for i in range(n) for j in range(k - 1)], M[m], True); o.location = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.transform_apply(location=True); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=.0005); bpy.ops.object.mode_set(mode="OBJECT"); return o
def ring(r, z, rad, m, at=(0, 0), n=32): bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=rad, major_segments=n, minor_segments=6, location=(at[0], at[1], z)); return finish(bpy.context.object, M[m])
def tube(pts, r, m, n=10, joints=True): # a pipe through points, with elbows and a flange on every long piece
    pts = [Vector(q) for q in pts]; p = [rod(u, v, r, M[m], n) for u, v in zip(pts, pts[1:])]
    for q in pts[1:-1]: bpy.ops.mesh.primitive_uv_sphere_add(segments=n, ring_count=max(4, n // 2), radius=r * 1.02, location=q); p.append(finish(bpy.context.object, M[m]))
    if joints:
        for u, v in zip(pts, pts[1:]):
            d = v - u
            if d.length > r * 6:
                for t in (.5,) if d.length < 3 else (.25, .75): c = u + d * t; p.append(rod(c - d.normalized() * r * .22, c + d.normalized() * r * .22, r * 1.38, M["steel"], n))
    return p
def rail(pts, z=0.0, h=1.0, m="yellow"): # handrail with posts
    p = []
    for u, v in zip(pts, pts[1:]):
        u, v = Vector((*u, z)), Vector((*v, z)); L = (v - u).length; k = max(1, round(L / 1.1))
        p += [rod(u + Vector((0, 0, q)), v + Vector((0, 0, q)), .022, M[m], 5) for q in (h, h * .52)] + [rod(u + (v - u) * i / k, u + (v - u) * i / k + Vector((0, 0, h)), .024, M[m], 5) for i in range(k + 1)]
    return p
def ladder(x, y, z0, z1, a, w=.42, m="steel"): # leans on what is in direction a + pi
    s, c = sin(a), cos(a); f = lambda k: (x - s * k, y + c * k); p = [rod((*f(k), z0), (*f(k), z1), .022, M[m], 5) for k in (-w / 2, w / 2)]
    return p + [rod((*f(-w / 2), z0 + .2 + i * .32), (*f(w / 2), z0 + .2 + i * .32), .014, M[m], 4) for i in range(int((z1 - z0 - .2) / .32) + 1)]
def truss(u, v, w0, w1, m="steel", n=6, r=.045, legs=4, thin=.022): # lattice mast from u to v, w: its width
    u, v = Vector(u), Vector(v); d = v - u; e = d.normalized(); a = e.orthogonal().normalized() if abs(e.z) < .9 else Vector((1, 0, 0)); c = e.cross(a); p = []
    at = lambda i, t: u + d * t + (a * cos(2 * pi * (i + .5) / legs) + c * sin(2 * pi * (i + .5) / legs)) * (w0 + (w1 - w0) * t) * .707
    for i in range(legs):
        p.append(rod(at(i, 0), at(i, 1), r, M[m], 6))
        for k in range(n): t, tt = k / n, (k + 1) / n; p += [rod(at(i + k % 2, t), at(i + (k + 1) % 2, tt), thin, M[m], 4), rod(at(i, tt), at(i + 1, tt), thin, M[m], 4)]
    return p
def vents(x0, x1, y, z0, z1, side, m="grey", axis="x"): # a louvred opening in a wall across Y (or, with axis y, across X)
    n = max(3, int((z1 - z0) / .09)); q = (lambda a, c, d, e, f, g, mm: b(a, c, min(d, e), max(d, e), f, g, mm)) if axis == "x" else (lambda a, c, d, e, f, g, mm: b(min(d, e), max(d, e), a, c, f, g, mm))
    p = [q(x0, x1, y, y + side * .012, z0, z1, M["rubber"])]
    for a, c, f, g in ((x0 - .04, x0, z0 - .04, z1 + .04), (x1, x1 + .04, z0 - .04, z1 + .04), (x0, x1, z0 - .04, z0), (x0, x1, z1, z1 + .04)): p.append(q(a, c, y, y + side * .04, f, g, M[m]))
    for i in range(n): z = z0 + (z1 - z0) * (i + .3) / n; p.append(q(x0, x1, y, y + side * .035, z, z + .035, M[m]))
    return p
def fan(x, y, z, r, m="grey"): # looks up, behind a guard
    p = [cyl(r, .16, (x, y, z + .08), M[m], "Z", 20), cyl(r * .88, .02, (x, y, z + .165), M["rubber"], "Z", 20), cyl(r * .22, .06, (x, y, z + .18), M["steel"], "Z", 10)]
    return p + [box((r * 1.7, .022, .015), (x, y, z + .20), M["steel"], 0, 1, (0, 0, k * pi / 4)) for k in range(4)] + [ring(r * .55, z + .20, .010, "steel", (x, y), 16)]
def vessel(x, y, z, r, h, m="ring", band="teamflat", lad=None, feet=True): # a pressure tank standing up
    k = r * .45; p = [lathe([(0, h), (r * .45, h - k * .10), (r * .8, h - k * .42), (r, h - k), (r, k), (r * .8, k * .42), (r * .45, k * .1), (0, 0)][::-1], (x, y, z + (.22 if feet else 0)), m)]; t = z + (.22 if feet else 0)
    if band: p.append(cyl(r + .012, min(.26, h * .1), (x, y, t + h * .70), M[band], "Z", 28))
    p += [cyl(r + .018, .05, (x, y, t + q), M["steel"], "Z", 28) for q in (k, h - k)] + [cyl(r * .16, .16, (x, y, t + h + .05), M["steel"], "Z", 10)]
    if feet: p += [rod((x + cos(a) * r * .8, y + sin(a) * r * .8, z), (x + cos(a) * r * .8, y + sin(a) * r * .8, t + k), max(.035, r * .07), M["steel"], 6) for a in (.785, 2.356, 3.927, 5.498)]
    return p + (ladder(x + cos(lad) * (r + .13), y + sin(lad) * (r + .13), z, t + h - k * .4, lad) if lad is not None else [])
def lying(x, y, z, r, L, m="white", axis="X", band="teamflat"): # a tank on two saddles
    bpy.ops.mesh.primitive_uv_sphere_add(segments=22, ring_count=12, radius=r); o = bpy.context.object
    for v in o.data.vertices: s = 1 if v.co.x > 0 else -1; v.co.x = v.co.x * .55 + s * (L / 2 - r * .55) if abs(v.co.x) > 1e-4 else v.co.x
    bpy.data.objects.remove(o); a, k = (L / 2 - r * .4), r * .4; prof = [(0, 0), (r * .5, .10 * k), (r * .85, .45 * k), (r, k), (r, L - k), (r * .85, L - .45 * k), (r * .5, L - .1 * k), (0, L)]
    o = lathe(prof, (0, 0, -L / 2), m, 24); o.rotation_euler = (0, pi / 2, 0) if axis == "X" else (pi / 2, 0, 0); o.location = (x, y, z + r + .25); bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.transform_apply(location=True, rotation=True)
    p = [o]; put = lambda d, w: (x + d, y + w) if axis == "X" else (x + w, y + d)
    for d in (-L * .27, L * .27): c = put(d, 0); p += [box((.16, r * 1.5, .25 + r * .7) if axis == "X" else (r * 1.5, .16, .25 + r * .7), (*c, z + (.25 + r * .7) / 2), M["steel"], .01), cyl(r + .015, .08, (*c, z + r + .25), M["steel"], axis, 24)]
    if band: p.append(cyl(r + .012, .20, (x, y, z + r + .25), M[band], axis, 24))
    return p + [cyl(.09, .2, (x, y, z + 2 * r + .3), M["steel"], "Z", 10)]
def shed(x0, x1, y0, y1, z0, z1, wall="white", roof="grey"): # an equipment cabin: feet, corner posts, roof with an edge
    p = [b(x0 + .04, x1 - .04, y0 + .04, y1 - .04, z0 + .12, z1 - .06, M[wall]), b(x0 - .05, x1 + .05, y0 - .05, y1 + .05, z1 - .10, z1, M[roof], .012), b(x0, x1, y0, y1, z0 + .02, z0 + .16, M["steel"], .01)]
    return p + [b(x - .05, x + .05, y - .05, y + .05, z0, z1 - .06, M["frame"], .008) for x in (x0 + .04, x1 - .04) for y in (y0 + .04, y1 - .04)]
def door(x, y, z, a, m="white", w=.95, h=2.0, lit=True): # looks towards angle a
    q = lambda d, k, u, s, mm, bev=0.0: box(s, (x + cos(a) * d - sin(a) * k, y + sin(a) * d + cos(a) * k, z + u), M[mm], bev, 1, (0, 0, a))
    return [q(.02, 0, h / 2, (.07, w + .16, h + .10), "frame", .01), q(.05, 0, h / 2, (.06, w, h), m, .012), q(.075, 0, h * .72, (.05, w * .5, h * .22), "winlit" if lit else "win"), q(.10, w * .36, h * .48, (.05, .05, .18), "steel"), q(.16, 0, h + .16, (.34, w + .3, .05), "steel"), q(.14, 0, h + .09, (.10, .36, .06), "lampwarm"), q(.35, 0, -.05, (.7, w + .3, .10), "steel", .01)]
def window(x, y, z, a, w, h, lit=True):
    q = lambda d, k, u, s, mm: box(s, (x + cos(a) * d - sin(a) * k, y + sin(a) * d + cos(a) * k, z + u), M[mm], 0, 1, (0, 0, a))
    return [q(.015, 0, 0, (.03, w, h), "winlit" if lit else "win")] + [q(.03, k, 0, (.06, .05, h + .1), "frame") for k in (-w / 2, w / 2)] + [q(.03, 0, k, (.06, w + .1, .05), "frame") for k in (-h / 2, h / 2)]
def corners(e, T): return [q for sx in (1, -1) for sy in (1, -1) for q in lamp_low(sx * e, sy * e, T)]
def beacon(x, y, z): return [cyl(.05, .10, (x, y, z), M["steel"], "Z", 8), cyl(.07, .12, (x, y, z + .10), M["red"], "Z", 10)]
def crate(x, y, z, sx, sy, sz, m="grey", a=0.0): # a case with a lid and corners
    return [box((sx, sy, sz), (x, y, z + sz / 2), M[m], .03, 1, (0, 0, a)), box((sx + .03, sy + .03, .05), (x, y, z + sz * .78), M["steel"], .008, 1, (0, 0, a)), box((sx + .02, .06, sz + .01), (x, y, z + sz / 2), M["steel"], 0, 1, (0, 0, a))]
def arch(r, x0, x1, y, z, m, n=26, both=False): # half a tube along X
    q = [(r * cos(pi * i / n), r * sin(pi * i / n)) for i in range(n + 1)]; vs = [(x, y + c, z + s) for x in (x0, x1) for c, s in q]; k = n + 1
    return mesh(vs, [(i, i + 1, k + i + 1, k + i) for i in range(n)][::1] + ([(k + i, k + i + 1, i + 1, i) for i in range(n)] if both else []), M[m], True)
def hoop(r, x, y, z, w, d, m, n=26): # a flat rib over an arch: w along X, d thick
    vs, k = [], n + 1
    for xx, rr in ((x - w / 2, r), (x - w / 2, r + d), (x + w / 2, r + d), (x + w / 2, r)): vs += [(xx, y + rr * cos(pi * i / n), z + rr * sin(pi * i / n)) for i in range(k)]
    return mesh(vs, [(j * k + i, j * k + i + 1, (j + 1) % 4 * k + i + 1, (j + 1) % 4 * k + i) for i in range(n) for j in range(4)], M[m], True)
def gable(pts, x, m, side): # a flat piece of wall across X, from points (y, z)
    return mesh([(x, a, c) for a, c in pts], [tuple(range(len(pts))) if side > 0 else tuple(range(len(pts)))[::-1]], M[m])

# ---- power -------------------------------------------------------------------------------------------
def solar():
    T = .06; p = [slab(3.5, T), drift(3.5, T, M["drift"], 1.6)]; t = .42; ct, st = cos(t), sin(t); H = 1.32
    for y in (-2.35, 0, 2.35):
        at = lambda x, v, up=0.0: (x, y + v * ct - up * st, H + v * st + up * ct)
        p += [rod((-3.3, y, H - .10), (3.3, y, H - .10), .065, M["steel"], 8)] # it turns about this tube
        for x in (-2.45, 0, 2.45): p += [box((.11, .15, H - .1), (x, y, (H - .1) / 2 + T), M["steel"], .008), box((.40, .40, .05), (x, y, T + .025), M["steel"], .01), box((.18, .24, .22), (x, y, H - .10), M["grey"], .02), rod(at(x, -.62, -.06), (x, y - .06, .55), .022, M["steel"], 5), rod(at(x, .62, -.06), (x, y + .06, .75), .022, M["steel"], 5)]
        for v in (-.55, .55): p.append(box((6.7, .06, .05), at(0, v, -.045), M["steel"], 0, 1, (t, 0, 0)))
        for i in range(6):
            for v in (-.49, .49): x = -2.80 + i * 1.12; p += [box((1.09, .95, .045), at(x, v), M["frame"], 0, 1, (t, 0, 0)), box((1.03, .89, .012), at(x, v, .024), M["solar"], 0, 1, (t, 0, 0))]
        p += tube([(-3.1, y - .1, H - .22), (-3.1, y - .1, T + .05), (-3.1, min(y + 1.2, 3.1), T + .05)], .022, "cable", 5, False)
    p += shed(2.55, 3.40, 2.82, 3.40, T, 1.15) + vents(2.68, 3.05, 2.86, .35, .80, -1) + [b(3.12, 3.30, 2.835, 2.86, .55, .80, M["green"]), b(2.52, 3.43, 2.80, 3.43, 1.00, 1.05, M["teamflat"])]
    return p, []
def battery():
    T = .15; p = [slab(3.5, T), drift(3.5, T, M["drift"], 1.2)]
    for x in (-2.05, 0, 2.05):
        for y in (-1.75, 1.15): # cabinets full of cells: doors on both long sides, coolers on the roof
            x0, x1, y0, y1 = x - .72, x + .72, y - 1.25, y + 1.25; p += [b(x0, x1, y0, y1, T + .02, T + .16, M["steel"], .01), b(x0 + .02, x1 - .02, y0 + .02, y1 - .02, T + .16, 2.02, M["white"], .015), b(x0 - .02, x1 + .02, y0 - .02, y1 + .02, 2.00, 2.07, M["frame"], .01), b(x0 + .012, x1 - .012, y0 + .012, y1 - .012, 1.74, 1.86, M["teamflat"])]
            for s, xx in ((-1, x0 + .02), (1, x1 - .02)):
                for k in range(4):
                    c = y0 + .32 + k * .62; p += [b(min(xx, xx + s * .022), max(xx, xx + s * .022), c - .285, c + .285, .38, 1.70, M["white"], .006), b(min(xx, xx + s * .05), max(xx, xx + s * .05), c + .20, c + .235, .95, 1.15, M["steel"])]
                    p += vents(c - .2, c + .2, xx + s * .022, .46, .82, s, "frame", "y")
                p.append(b(min(xx, xx + s * .03), max(xx, xx + s * .03), y1 - .30, y1 - .24, 1.40, 1.58, M["green"]))
            p += fan(x, y - .62, 2.07, .40) + fan(x, y + .45, 2.07, .40) + [b(x - .3, x + .3, y1 - .34, y1 - .1, 2.07, 2.20, M["grey"], .01)]
        p += tube([(x, -.5, .30), (x, -.1, .30)], .07, "cable", 8, False) + [b(x - .16, x + .16, 2.4, 2.86, T, T + .10, M["steel"])]
    p += [b(-2.7, 2.4, 2.72, 3.0, T + .05, T + .17, M["steel"], .01)] + [rod((-2.7, 2.79 + k * .07, T + .20), (2.4, 2.79 + k * .07, T + .20), .03, M["cable" if k else "copper"], 6) for k in range(3)] # cable tray
    p += shed(2.45, 3.35, 2.45, 3.30, T, 1.55, "grey") + vents(2.58, 3.2, 2.49, .5, 1.1, -1, "frame") + [cyl(.055, .30, (2.65 + k * .25, 2.9, 1.68), M["pot"], "Z", 8, 0, .035) for k in range(3)]
    return p + corners(3.28, T)[:9], []
def reactor():
    T = .3; X = -.6; p = [slab(5.5, T), drift(5.5, T, M["drift"], 1.3), cyl(3.35, .30, (X, 0, T + .15), M["concrete"], "Z", 48, .05)]
    p += [cyl(2.9, 2.5, (X, 0, T + 1.55), M["stuccowall"], "Z", 48), lathe([(2.96, 0), (2.96, .22), (2.86, .30), (2.72, .85), (2.35, 1.45), (1.7, 1.95), (.9, 2.24), (0, 2.32)], (X, 0, T + 2.75), "stuccowall", 48)]
    p += [box((.30, .55, 2.75), (X + 2.98 * cos(a), 2.98 * sin(a), T + 1.5), M["concrete"], .04, 1, (0, 0, a)) for a in [i * pi / 5 + .314 for i in range(10)]] + [cyl(2.925, .20, (X, 0, T + 2.35), M["teamflat"], "Z", 48)] # buttresses hold it in
    p += [cyl(.42, .30, (X, 0, T + 5.10), M["steel"], "Z", 18, .03)] + beacon(X, 0, T + 5.28) + rail([(X + .8 * cos(a), .8 * sin(a)) for a in [i * pi / 4 for i in range(9)]], T + 4.95, .55) + ladder(X - 3.0, 0, T, T + 3.0, pi) + [rod((X - 2.95 + .0, k, T + 3.0), (X - .8, k, T + 5.0), .022, M["yellow"], 5) for k in (-.21, .21)]
    for s in (1, -1): # radiators: in thin air heat leaves only as light
        for k in range(9):
            x = -4.45 + k * .98; p += [b(x - .035, x + .035, s * 4.4 - .72, s * 4.4 + .72, .62, 3.05, M["white"]), b(x - .055, x + .055, s * 4.4 - .74, s * 4.4 + .74, 3.02, 3.10, M["frame"]), b(x - .055, x + .055, s * 4.4 - .74, s * 4.4 + .74, .56, .66, M["frame"])] + [rod((x - .05, s * 4.4 + q, .66), (x - .05, s * 4.4 + q, 3.02), .018, M["copper"], 4) for q in (-.45, -.15, .15, .45)]
        p += [cyl(.13, 8.3, (X + .07, s * 4.4, 3.24), M["silver"], "X", 14), cyl(.13, 8.3, (X + .07, s * 4.4, .46), M["silver"], "X", 14)] + tube([(X, s * 2.7, 2.0), (X, s * 3.55, 2.0), (X, s * 3.55, 3.24), (X, s * 4.4, 3.24)], .16, "silver", 12)
        p += [cyl(.17, .10, (X + q, s * 4.4, 3.24), M["steel"], "X", 14) for q in (-3, -1, 1, 3)]
    p += shed(2.95, 5.05, -1.6, 1.6, T, 2.35, "ribwhite") + [b(2.97, 5.07, -1.62, 1.62, 1.98, 2.10, M["teamflat"])] + door(5.02, -.95, T + .1, 0) + window(5.02, .6, 1.35, 0, 1.2, .55) + fan(3.6, .7, 2.35, .42) + fan(3.6, -.6, 2.35, .42) + tube([(2.2, 0, 1.4), (3.1, 0, 1.4)], .38, "silver", 16)
    x = 4.2
    p += [b(3.6, 4.9, 2.35, 3.35, T, T + .12, M["steel"], .01), b(3.75, 4.75, 2.5, 3.2, T + .12, 1.45, M["grey"], .02)] + [b(3.70 + k * .12, 3.74 + k * .12, 2.38, 2.5, .6, 1.3, M["grey"]) for k in range(9)] + [cyl(.07, .42, (3.95 + k * .3, 2.85, 1.66), M["pot"], "Z", 8, 0, .04) for k in range(3)] # transformer
    p += [box((.03, .42, .42), (5.09, -1.75 - .25, 1.3), M["yellow"], 0)]
    return p + corners(5.2, T), []
mat("stuccowall", (0.47, 0.455, 0.43), 0.85, 0, 0, "round")

# ---- food and ice ------------------------------------------------------------------------------------
def greenhouse():
    T = .25; p = [slab(5.5, T), drift(5.5, T, M["drift"], 1.1)]; g = []; r = 2.24; z = .72; x0, x1 = -4.85, 4.15
    for y in (-2.65, 2.65):
        p += [b(x0 - .1, x1 + .05, y + s * 2.32 - .10, y + s * 2.32 + .10, T - .02, z, M["concrete"], .02) for s in (-1, 1)] + [b(x0 - .1, x0 + .1, y - 2.4, y + 2.4, T - .02, z, M["concrete"], .02), b(x0, x1, y - 2.25, y + 2.25, T, T + .05, M["floor"])]
        for k in range(10): p.append(hoop(r, x0 + .03 + k * .995, y, z, .055, .075, "frame", 20)) # aluminium arches
        for a in [pi * i / 8 for i in range(1, 8)]: p.append(rod((x0, y + cos(a) * (r + .03), z + sin(a) * (r + .03)), (x1, y + cos(a) * (r + .03), z + sin(a) * (r + .03)), .024 if a != pi / 2 else .045, M["frame"], 5))
        g.append(arch(r, x0, x1, y, z, "pane", 24)); g.append(gable([(y + r * cos(pi * i / 24), z + r * sin(pi * i / 24)) for i in range(25)], x0, "pane", -1))
        p += [b(x0 - .03, x0 + .03, y + k - .025, y + k + .025, z, z + math.sqrt(r * r - k * k), M["frame"]) for k in (-1.5, -.55, .55, 1.5)] + [b(x0 - .03, x0 + .03, y - 1.75, y + 1.75, 2.05, 2.10, M["frame"])]
        for q in (-1.38, 0, 1.38): # beds on legs, rows of real leaves, lamps above
            p += [b(x0 + .35, x1 - .35, y + q - .44, y + q + .44, .62, .86, M["white"], .015), b(x0 + .40, x1 - .40, y + q - .39, y + q + .39, .86, .875, M["earth"])] + [b(x0 + .5 + k * 2.6, x0 + .58 + k * 2.6, y + q - .38, y + q + .38, T, .62, M["steel"]) for k in range(4)]
            kind = R.randrange(3)
            for k in range(13):
                x = x0 + .68 + k * .64
                p.append(leafage((x, y + q, 1.02 if kind else 1.12), 56, .145 if kind else .125, M["leavescrop" if (k // 4 + kind) % 2 else "leavesfresh"], .40 if kind else .42, .62 if kind else 1.15, .1))
            p += [b(x0 + .4, x1 - .4, y + q - .05, y + q + .05, 1.98 if q else 2.42, 2.03 if q else 2.47, M["purple"]), b(x0 + .4, x1 - .4, y + q - .08, y + q + .08, 2.03 if q else 2.47, 2.08 if q else 2.52, M["steel"])]
        p += tube([(x0 + .3, y - .72, .42), (x1, y - .72, .42)], .05, "aqua", 8, False)
    # The head house: doors, plant room, tanks on the roof
    p += shed(4.18, 5.42, -5.0, 5.0, T, 2.55, "ribwhite") + [b(4.16, 5.44, -5.02, 5.02, 2.18, 2.30, M["teamflat"])] + door(5.40, 0, T + .08, 0, "teamflat") + [q for y in (-3.7, -2.0, 2.0, 3.7) for q in window(5.40, y, 1.45, 0, .95, .6, y != 2.0)]
    p += lying(4.8, 3.4, 2.55, .42, 2.3, "white", "Y") + lying(4.8, -3.7, 2.55, .36, 1.8, "white", "Y", None) + fan(4.8, -1.6, 2.55, .40) + fan(4.8, -.6, 2.55, .40) + tube([(4.8, 2.1, 3.1), (4.8, 1.2, 3.1), (4.8, 1.2, 2.5)], .06, "steel", 8)
    return p, g
def extractor():
    T = .18; p = [slab(3.5, T), drift(3.5, T, M["drift"], 1.4)]
    # Derrick with its drill string, pulled up and pushed down by a carriage
    p += [b(-1.35, 1.35, -1.35, 1.35, T, .34, M["steel"], .01)] + truss((0, 0, .34), (0, 0, 6.35), 1.75, .62, "yellow", 8, .055) + [b(-.52, .52, -.52, .52, 6.33, 6.50, M["steel"], .01), box((.95, .22, .34), (0, 0, 6.68), M["grey"], .02), cyl(.24, .16, (0, -.2, 6.85), M["steel"], "Y", 16), cyl(.24, .16, (0, .2, 6.85), M["steel"], "Y", 16)] + beacon(.35, 0, 6.90)
    p += [cyl(.085, 4.6, (0, 0, 2.6), M["steel"], "Z", 10), box((.52, .46, .72), (0, 0, 4.7), M["grey"], .04), cyl(.17, .35, (0, 0, 4.2), M["copper"], "Z", 12), cyl(.42, .30, (0, 0, .50), M["steel"], "Z", 20, .03), cyl(.27, .28, (0, 0, .78), M["yellow"], "Z", 16)] + [rod((0, k, 5.05), (0, k, 6.7), .014, M["cable"], 4) for k in (-.2, -.07, .07, .2)]
    p += [cyl(.125, .10, (0, 0, 1.3 + k * .55), M["steel"], "Z", 10) for k in range(5)] + tube([(.26, 0, 4.7), (.75, 0, 4.2), (.95, 0, 2.2), (1.15, .5, .5)], .05, "cable", 7, False) + ladder(-.93, 0, .34, 6.2, pi)
    # Pipes for drilling in a rack, melting tanks, pump, a cabin for the controls
    p += [q for y in (-2.95, -1.75) for q in (b(-2.95, -2.87, y - .04, y + .04, T, 1.0, M["yellow"]), b(-2.07, -1.99, y - .04, y + .04, T, 1.0, M["yellow"]), b(-2.95, -2.0, y - .04, y + .04, .42, .50, M["yellow"]))] + [rod((-2.78 + i * .16 + (j % 2) * .08, -3.25, .58 + j * .14), (-2.78 + i * .16 + (j % 2) * .08, -1.45, .58 + j * .14), .07, M["steel" if (i + j) % 3 else "copper"], 8) for j in range(3) for i in range(5 - j % 2)]
    p += vessel(-2.5, 2.55, T, .72, 2.35, lad=pi / 2) + vessel(-2.5, .85, T, .72, 2.35) + tube([(-1.78, .85, .75), (-1.2, .85, .75), (-1.2, .3, .75), (-.42, .3, .55)], .085, "silver", 10) + tube([(-2.5, 2.55, 2.75), (-2.5, .85, 2.75)], .06, "steel", 8)
    p += shed(1.75, 3.30, -3.25, -1.75, T, 1.95) + [b(1.73, 3.32, -3.27, -1.73, 1.62, 1.73, M["teamflat"])] + door(2.15, -1.79, T + .06, pi / 2, "white", .75, 1.45, False) + window(2.9, -1.79, 1.2, pi / 2, .6, .5) + fan(2.5, -2.6, 1.95, .34)
    p += [b(1.7, 3.2, 1.6, 2.6, T, .34, M["steel"], .01), cyl(.32, .85, (2.15, 2.1, .72), M["aqua"], "X", 18, .03), box((.6, .55, .62), (2.85, 2.1, .66), M["grey"], .04)] + tube([(2.15, 2.1, 1.05), (2.15, 2.1, 1.35), (1.2, 1.1, 1.35), (.45, .35, .7)], .06, "aqua", 8)
    p += crate(2.7, .55, T, .8, .6, .5, "yellow", .15) + crate(2.05, 3.05, T, .5, .35, .35) + [box((.9, .35, .16), (1.7, 3.05, T + .08), M["gravel"], .06, 2)]
    return p + corners(3.25, T)[3:], []
def pump():
    T = .25; p = [slab(3.5, T), drift(3.5, T, M["drift"], 1.2)]; X = Y = -1.35
    p += [lathe([(1.78, 0), (1.78, .72), (1.72, .80), (1.58, .80), (1.55, .70), (1.55, .3)], (X, Y, T), "concrete", 40), cyl(1.56, .04, (X, Y, .84), M["water"], "Z", 40), cyl(1.795, .10, (X, Y, .72), M["teamflat"], "Z", 40)] + rail([(X + 1.68 * cos(a), Y + 1.68 * sin(a)) for a in [pi * .62 + i * pi / 7 for i in range(9)]], 1.05, .62)
    p += [b(X - .06, X + .06, -3.0, .3, 1.05, 1.10, M["steel"]), box((.3, .3, .35), (X, Y, 1.26), M["grey"], .03), cyl(.05, .6, (X, Y, .9), M["steel"], "Z", 8)]
    p += shed(.45, 3.05, -2.95, -.05, T, 2.55, "ribwhite") + [b(.43, 3.07, -2.97, -.03, 2.15, 2.27, M["teamflat"])] + door(3.01, -1.0, T + .06, 0, "aqua") + window(3.01, -2.2, 1.45, 0, .8, .55) + window(1.3, -2.91, 1.45, -pi / 2, .9, .55, False) + vents(1.0, 1.7, -.09, .7, 1.5, 1) + fan(1.2, -1.5, 2.55, .42) + fan(2.2, -1.5, 2.55, .42)
    for y in (.95, 2.35): # two pumps, each with its motor
        p += [b(.65, 2.95, y - .42, y + .42, T, .42, M["concrete"], .02), cyl(.36, .95, (2.15, y, .95), M["aqua"], "X", 22, .02), cyl(.30, .12, (2.72, y, .95), M["grey"], "X", 18), cyl(.10, .4, (1.55, y, .95), M["steel"], "X", 10), cyl(.42, .30, (1.15, y, .95), M["aqua"], "X", 24, .06), box((.8, .6, .14), (2.15, y, .55), M["steel"], .01), box((.30, .30, .20), (2.15, y, 1.38), M["grey"], .02)] + [cyl(.378, .025, (1.80 + k * .10, y, .95), M["aqua"], "X", 22) for k in range(8)]
        p += tube([(1.15, y, 1.3), (1.15, y, 1.75), (-.1, y, 1.75)], .14, "aqua", 12) + [cyl(.21, .06, (1.15, y, 1.45), M["steel"], "Z", 14)] + tube([(1.0, y, .95), (.1, y, .95), (.1, y, T)], .14, "aqua", 12)
    p += tube([(-.1, 2.8, 1.75), (-.1, -.55, 1.75), (-.75, -1.0, 1.75), (-.75, -1.0, .9)], .19, "aqua", 14) + [b(-.18, -.02, k - .05, k + .05, T, 1.58, M["steel"]) for k in (.2, 1.65, 2.75)] + [q for y in (.3, 1.65) for q in (ring(.24, 2.28, .025, "yellow", (-.1, y), 16), rod((-.1, y, 1.8), (-.1, y, 2.28), .03, M["steel"], 6), cyl(.24, .16, (-.1, y, 1.75), M["steel"], "Y", 16))]
    p += vessel(-2.05, 1.95, T, .92, 3.35, lad=pi) + tube([(-1.15, 1.95, 1.75), (-.1, 1.95, 1.75)], .12, "aqua", 10) + [rod((-2.05, 1.95, 3.9), (-2.05, 1.95, 4.65), .025, M["steel"], 6)] + beacon(-2.05, 1.95, 4.62)
    return p + corners(3.25, T)[3:], []

# ---- lander ------------------------------------------------------------------------------------------
def hull_of_ship():
    p = []
    for i in range(4): # legs: a main strut that slides into itself, two braces, a dished foot
        a = pi / 4 + i * pi / 2; c, s = cos(a), sin(a); at = lambda r, z, k=0.0: (c * r - s * k, s * r + c * k, z)
        p += [rod(at(2.15, 2.75), at(3.25, 1.45), .15, M["white"], 12), rod(at(3.2, 1.50), at(4.12, .38), .095, M["steel"], 10), rod(at(3.12, 1.60), at(3.36, 1.32), .19, M["gold"], 10)] + [rod(at(1.75, 1.6, k * 1.1), at(3.28, 1.32), .055, M["steel"], 7) for k in (-1, 1)] + [rod(at(2.0, 2.6, k * .75), at(3.0, 1.75), .035, M["steel"], 6) for k in (-1, 1)]
        f = lathe([(0, .10), (.22, .10), (.60, .20), (.64, .20), (.62, .14), (.25, .02), (0, .02)][::-1], (c * 4.15, s * 4.15, .15), "steel", 20); p += [f, cyl(.12, .16, (c * 4.15, s * 4.15, .34), M["steel"], "Z", 10)]
        # Round tanks between the legs
        a += pi / 4; c, s = cos(a), sin(a)
        if i != 3: p += [sphere_cap(.62, (c * 2.05, s * 2.05, 1.95)), ring(.63, 1.95, .03, "steel", (c * 2.05, s * 2.05), 20)]
    p += [cyl(2.12, 1.30, (0, 0, 2.2), M["gold"], "Z", 8, .06), cyl(2.22, .12, (0, 0, 2.88), M["frame"], "Z", 8, .02), cyl(2.20, .10, (0, 0, 1.52), M["frame"], "Z", 8, .02)] + [box((.10, .20, 1.3), (2.13 * cos(a), 2.13 * sin(a), 2.2), M["frame"], .01, 1, (0, 0, a)) for a in [i * pi / 4 for i in range(8)]]
    p += [lathe([(.36, 1.45), (.42, 1.20), (.62, .85), (.84, .62), (.96, .50), (.92, .50), (.78, .66), (.5, .98), (.3, 1.3), (0, 1.35)][::-1], (0, 0, 0), "scorched", 32), ring(.95, .52, .03, "steel", n=32), ring(.60, .88, .02, "copper", n=28), cyl(.5, .2, (0, 0, 1.48), M["steel"], "Z", 20)] + [rod((.3 * cos(a), .3 * sin(a), 1.5), (.62 * cos(a), .62 * sin(a), 1.0), .03, M["steel"], 5) for a in (.4, 2.5, 4.6)]
    # The cabin
    p += [cyl(2.13, 2.35, (0, 0, 4.12), M["ring"], "Z", 48, .05), cyl(2.145, .20, (0, 0, 3.28), M["teamflat"], "Z", 48), lathe([(2.13, 5.28), (2.05, 5.52), (1.12, 6.75), (1.02, 6.85)], (0, 0, 0), "ring", 48), cyl(1.00, .30, (0, 0, 6.98), M["frame"], "Z", 32, .03), cyl(.78, .16, (0, 0, 7.18), M["steel"], "Z", 28, .02), cyl(.60, .10, (0, 0, 7.28), M["grey"], "Z", 24, .02)]
    p += [cyl(2.142, .03, (0, 0, z), M["frame"], "Z", 48) for z in (3.05, 4.0, 5.18)] + [rod((2.14 * cos(a), 2.14 * sin(a), 3.4), (2.14 * cos(a), 2.14 * sin(a), 5.2), .018, M["frame"], 4) for a in [i * pi / 6 + .13 for i in range(12)]]
    for i in range(6): # windows set in
        a = i * pi / 3 + pi / 6; c, s = cos(a), sin(a); p += [box((.10, .66, .66), (c * 2.11, s * 2.11, 4.6), M["frame"], .20, 4, (0, 0, a)), box((.10, .48, .48), (c * 2.135, s * 2.135, 4.6), M["winlit" if i % 3 else "win"], .15, 4, (0, 0, a))]
    p += [box((.14, 1.12, 1.72), (2.08, 0, 3.98), M["frame"], .22, 4), box((.14, .92, 1.52), (2.11, 0, 3.98), M["white"], .18, 4), cyl(.13, .05, (2.19, 0, 4.35), M["winlit"], "X", 14), rod((2.22, .28, 3.7), (2.22, .28, 4.05), .02, M["yellow"], 5), box((.1, .3, .08), (2.18, 0, 4.98), M["lampwarm"], .01)]
    p += [box((1.35, 1.35, .06), (2.85, 0, 3.02), M["steel"], .01)] + rail([(2.25, .64), (3.5, .64)], 3.05, .95) + rail([(2.25, -.64), (3.5, -.64)], 3.05, .95) + [rod((2.2, k, 2.7), (3.3, k, 2.98), .035, M["steel"], 6) for k in (-.5, .5)]
    p += [rod((3.52, k, 3.05), (4.28, k, .15), .035, M["steel"], 6) for k in (-.36, .36)] + [rod((3.60 + i * .0815, -.36, 2.75 - i * .311), (3.60 + i * .0815, .36, 2.75 - i * .311), .024, M["steel"], 5) for i in range(9)]
    for i in range(4): # small steering jets
        a = pi / 4 + i * pi / 2; c, s = cos(a), sin(a); x, y = 2.24 * c, 2.24 * s; p += [box((.26, .40, .34), (x, y, 5.05), M["grey"], .03, 1, (0, 0, a))]
        for k in (-1, 1): p.append(rod((x - s * k * .18, y + c * k * .18, 5.05), (x - s * k * .40, y + c * k * .40, 5.05), .07, M["scorched"], 8))
        p += [cyl(.05, .2, (x + c * .05, y + s * .05, 5.05 + k * .24), M["scorched"], "Z", 8) for k in (-1, 1)]
    for s in (1, -1): # folding wings of solar cells
        p += [rod((0, s * 2.05, 4.9), (0, s * 2.95, 5.12), .05, M["steel"], 7)]; t = s * -.12
        for i in range(2):
            for j in range(3):
                y = s * (3.35 + j * .97); z = 5.10 + (y - s * 4.3) * math.tan(t); p += [box((.88, .94, .04), (-.45 + i * .9, y, z), M["frame"], 0, 1, (t, 0, 0)), box((.82, .88, .012), (-.45 + i * .9, y, z + .024), M["solar"], 0, 1, (t, 0, 0))]
        p += [rod((-.55, s * 2.95, 5.02 + .1), (-.55, s * 5.75, 5.10 + (s * 5.75 - s * 4.3) * math.tan(t) - .05), .025, M["steel"], 5), rod((.55, s * 2.95, 5.12), (.55, s * 5.75, 5.10 + (s * 5.75 - s * 4.3) * math.tan(t) - .05), .025, M["steel"], 5)]
    p += [rod((-.7, .6, 6.9), (-.7, .6, 8.85), .022, M["steel"], 5)] + beacon(-.7, .6, 8.83) + dish(.75, -.45, 7.05, .48, .7, .6) + [rod((-.8, -.6, 6.6), (-1.0, -.8, 7.9), .015, M["steel"], 4)]
    return p
def dish(x, y, z, r, up, a, m="white"): # up: how high it looks; a: which way
    o = lathe([(0, 0), (r * .5, r * .07), (r * .85, r * .21), (r, r * .30), (r * .98, r * .33), (r * .5, r * .10), (0, r * .03)], (0, 0, 0), m, 28); q = Matrix.Translation((x, y, z + r * .75)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(pi / 2 - up, 4, "Y"); p = [o]
    p += [rod((r * .85 * cos(k), r * .85 * sin(k), r * .24), (0, 0, r * .82), r * .018 + .004, M["steel"], 4) for k in (0, 2.09, 4.19)] + [cyl(r * .10, r * .16, (0, 0, r * .82), M["grey"], "Z", 10), cyl(r * .2, r * .22, (0, 0, -r * .10), M["grey"], "Z", 12)]
    for w in p: bpy.context.view_layer.update(); w.matrix_world = q @ w.matrix_world
    return p + [rod((x, y, z - .05), (x, y, z + r * .72), max(.03, r * .10), M["steel"], 8)]
def lander(): T = .12; return [slab(5.5, T), drift(5.5, T, M["drift"], 2.4)] + hull_of_ship() + corners(5.2, T) + crate(-4.5, .6, T, 1.0, .7, .6, "white", .2) + crate(-4.4, -.5, T, .7, .7, .5, "yellow", -.1) + crate(-4.5, .6, T + .6, .6, .5, .4, "grey", .35), []
def ship(): return hull_of_ship(), []

# ---- workshops ---------------------------------------------------------------------------------------
def garage():
    T = .25; p = [slab(5.5, T), drift(5.5, T, M["drift"], 1.3)]; r, z, x0, x1 = 4.25, .75, -4.8, 2.75; q = lambda n0, n1, n=26: [(r * cos(pi * i / n), z + r * sin(pi * i / n)) for i in range(n0, n1 + 1)]
    p += [arch(r, x0, x1, 0, z, "ribwhite", 26)] + [b(x0, x1, s * r - .12, s * r + .12, T, z + .1, M["concrete"], .02) for s in (-1, 1)] + [hoop(r, x, 0, z, .14, .07, "frame") for x in (x0 + .07, -2.9, -1.0, .9)] + [hoop(r, x1 - .16, 0, z, .34, .10, "teamflat")]
    p += [gable(q(0, 26), x0 + .04, "ribwhite", -1), b(x0, x0 + .12, -r, r, T, z + .03, M["concrete"])] + door(x0 + .02, 2.0, T + .08, pi, "grey") + window(x0 + .04, -1.6, 2.3, pi, 2.0, .7)
    # The front: a wall round a tall door of steel panels, with windows in it
    dy, dz = 2.75, 3.55; side = [(y, h) for y, h in q(0, 26) if y > dy + .01]; e = math.sqrt(r * r - dy * dy) + z; xf = x1 - .10
    p += [gable([(dy, T), (r, T)] + side + [(dy, e)], xf, "white", 1), gable([(-dy, e)] + [(-y, h) for y, h in side[::-1]] + [(-r, T), (-dy, T)], xf, "white", 1), gable([(dy, dz), (dy, e)] + [(y, h) for y, h in q(0, 26) if abs(y) < dy - .01] + [(-dy, e), (-dy, dz)], xf, "white", 1)]
    for k in range(6): z0 = T + .03 + k * .545; p += [b(xf - .20, xf - .13, -dy, dy, z0, z0 + .53, M["ribgrey" if k != 3 else "grey"], .008)] + ([b(xf - .14, xf - .115, -dy + .35 + j * .87, -dy + .98 + j * .87, z0 + .12, z0 + .42, M["winlit" if j % 4 else "win"]) for j in range(6)] if k == 3 else [])
    p += [b(xf - .2, xf + .06, s * dy - .10, s * dy + .10, T, dz + .1, M["yellow"], .01) for s in (-1, 1)] + [b(xf - .2, xf + .06, -dy - .1, dy + .1, dz, dz + .16, M["frame"], .01), box((.55, 5.9, .07), (xf + .22, 0, dz + .38), M["steel"], .01)] + [q2 for y in (-1.7, 0, 1.7) for q2 in (box((.22, .7, .10), (xf + .22, y, dz + .29), M["lampwarm"], .01), box((.05, .05, .4), (xf + .1, y, dz + .5), M["steel"]))]
    p += [b(xf + .02, 5.35, -2.9, 2.9, T, T + .02, M["concrete"])] + [b(xf + .3, 5.3, y - .06, y + .06, T + .02, T + .03, M["markyellow"]) for y in (-2.4, 2.4)] + window(xf, 3.35, 1.75, 0, .7, .6)
    for x in (-3.2, -1.4, .4): p += [cyl(.42, .5, (x, 0, z + r + .16), M["steel"], "Z", 18), lathe([(.62, 0), (.60, .05), (0, .34)], (x, 0, z + r + .46), "grey", 18)] # ventilators
    p += beacon(2.0, 0, z + r + .08) + [b(-.8 + k * 1.9, .1 + k * 1.9, r * .985 - .55, r * .985 - .1, 2.1, 2.2, M["steel"]) for k in range(0)]
    for i in range(3): p += [lathe([(.30, .02), (.55, 0), (.62, .08), (.62, .36), (.55, .44), (.30, .42)], (4.55, -4.35, T + i * .45), "rubber", 22), cyl(.29, .30, (4.55, -4.35, T + .22 + i * .45), M["steel"], "Z", 14)]
    p += [lathe([(.30, .02), (.55, 0), (.62, .08), (.62, .36), (.55, .44), (.30, .42)], (3.25, -4.55, T), "rubber", 22)] + crate(3.3, 4.6, T, 1.3, .8, .75, "white") + crate(4.7, 4.55, T, .8, .8, .55, "yellow", .2) + crate(3.2, 4.6, T + .75, .7, .55, .42, "grey", -.15) + [cyl(.15, 1.15, (-4.3 + k * .36, 4.85, T + .58), M["teamflat" if k == 1 else "white"], "Z", 12, .03) for k in range(4)]
    return p + corners(5.2, T), []
def lab():
    T = .25; X = -.9; p = [slab(5.5, T), drift(5.5, T, M["drift"], 1.4)]; g = []; r = 3.45
    p += [cyl(r + .10, .35, (X, 0, T + .17), M["concrete"], "Z", 48, .03), cyl(r, 2.45, (X, 0, T + 1.45), M["ring"], "Z", 48), cyl(r + .02, .66, (X, 0, 1.72), M["win"], "Z", 48), cyl(r + .03, .18, (X, 0, 2.42), M["teamflat"], "Z", 48), cyl(r + .16, .16, (X, 0, 2.94), M["frame"], "Z", 48, .03), cyl(r - .05, .05, (X, 0, 3.03), M["grey"], "Z", 48)]
    for i in range(24): # a ribbon of windows round the house
        a = i * pi / 12; c, s = cos(a), sin(a); p.append(box((.09, .07, .72), (X + (r + .02) * c, (r + .02) * s, 1.72), M["frame"], 0, 1, (0, 0, a)))
        if i % 5 not in (1, 4): a += pi / 24; p.append(box((.03, .80, .58), (X + (r + .015) * cos(a), (r + .015) * sin(a), 1.72), M["winlit"], 0, 1, (0, 0, a)))
    p += [cyl(r + .05, .06, (X, 0, z), M["frame"], "Z", 48) for z in (1.36, 2.08)] + door(X + r * cos(2.6), r * sin(2.6), T + .1, 2.6, "teamflat") + rail([(X + 3.4 * cos(a), 3.4 * sin(a)) for a in [i * pi / 8 for i in range(17)]], 3.02, .62, "frame")
    # Under a small glass roof: the instruments
    R0, zs, z = 2.2, .8, 3.12; p += [cyl(R0 + .14, .24, (X, 0, z), M["frame"], "Z", 40, .03), cyl(R0, .04, (X, 0, z + .11), M["grey"], "Z", 40)]
    g.append(lathe([(R0 * cos(t), R0 * sin(t) * zs) for t in [i * pi / 14 for i in range(8)]], (X, 0, z + .1), "pane", 32))
    pt = lambda a, t: (X + R0 * 1.01 * cos(t) * cos(a), R0 * 1.01 * cos(t) * sin(a), z + .1 + R0 * 1.01 * sin(t) * zs)
    for i in range(12): p += [rod(pt(i * pi / 6, j * pi / 12), pt(i * pi / 6, (j + 1) * pi / 12), .030, M["frame"], 5) for j in range(6 if i % 3 == 0 else 5)]
    for t in (pi / 6, pi / 3): p += [rod(pt(i * pi / 12, t), pt((i + 1) * pi / 12, t), .024, M["frame"], 5) for i in range(24)]
    p += [cyl(.42, .5, (X, 0, z + .36), M["grey"], "Z", 18, .03), rod((X - .35, 0, z + .75), (X + .75, 0, z + 1.35), .23, M["white"], 16), rod((X + .72, 0, z + 1.33), (X + .84, 0, z + 1.40), .25, M["steel"], 16), box((.2, .56, .5), (X, 0, z + .8), M["steel"], .03)] # telescope
    for a in (.8, 2.2, 3.6, 5.0): p += [box((.5, 1.0, .62), (X + 1.45 * cos(a), 1.45 * sin(a), z + .42), M["white"], .03, 1, (0, 0, a)), box((.05, .7, .36), (X + 1.36 * cos(a), 1.36 * sin(a), z + .95), M["blue"], .01, 1, (0, 0, a))]
    # A second module lying beside it, joined by a passage; a dish that talks to Earth; tanks and coolers
    p += [cyl(1.18, 3.5, (3.85, -2.75, 1.62), M["white"], "Y", 32, .10)] + [cyl(1.21, .09, (3.85, y, 1.62), M["frame"], "Y", 32) for y in (-4.3, -3.4, -2.1, -1.2)] + [cyl(1.195, .24, (3.85, -2.75, 1.62), M["teamflat"], "Y", 32), box((1.9, .2, .8), (3.85, -3.9, .6), M["steel"], .02), box((1.9, .2, .8), (3.85, -1.6, .6), M["steel"], .02), cyl(.72, .06, (3.85, -4.53, 1.62), M["frame"], "Y", 24), cyl(.55, .06, (3.85, -4.56, 1.62), M["winlit"], "Y", 24)]
    p += [q for y in (-3.5 + .12, -2.0) for q in window(5.0, y, 1.75, 0, .55, .5)] + [rod((1.9, -1.75, 1.55), (3.3, -2.45, 1.55), .62, M["ring"], 22), rod((2.45, -2.02, 1.55), (2.6, -2.10, 1.55), .68, M["frame"], 22)]
    p += [cyl(.55, .22, (3.9, 3.6, T + .1), M["concrete"], "Z", 18, .02), cyl(.17, 1.9, (3.9, 3.6, T + 1.0), M["steel"], "Z", 14), box((.45, .5, .45), (3.9, 3.6, 2.2), M["grey"], .04)] + dish(3.9, 3.6, 1.95, 1.35, .85, .75)
    p += vessel(-4.45, 4.35, T, .48, 1.9) + vessel(-4.45, -4.35, T, .48, 1.9, "ring", None) + shed(.6, 1.9, 4.05, 5.0, T, 1.25) + fan(1.25, 4.5, 1.25, .36) + vents(.75, 1.75, 4.09, .5, 1.0, -1)
    return p + corners(5.2, T), g
def refinery():
    T = .25; p = [slab(5.5, T), drift(5.5, T, M["drift"], 1.4)]
    # The hall, with a raised roof that lets the heat out
    x0, x1, y0, y1, e = -4.75, 1.45, -4.3, .7, 3.15; ym = (y0 + y1) / 2; rz = 4.05
    p += [b(x0, x1, y0, y1, T, .75, M["concrete"], .01), b(x0 + .05, x1 - .05, y0 + .05, y1 - .05, .75, e, M["ribwhite"]), b(x0 + .035, x1 - .035, y0 + .035, y1 - .035, 2.72, 2.92, M["teamflat"])]
    for s, yy in ((-1, y0 - .15), (1, y1 + .15)): v = [(x0 - .12, yy, e - .05), (x1 + .12, yy, e - .05), (x1 + .12, ym, rz), (x0 - .12, ym, rz)]; v += [(a, c, d - .08) for a, c, d in v]; f = [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (0, 3, 7, 4), (1, 5, 6, 2)]; p.append(mesh(v, f if s < 0 else [w[::-1] for w in f], M["ribgrey"]))
    for x, s in ((x0 + .05, -1), (x1 - .05, 1)): p.append(gable([(y0 + .05, e), (y1 - .05, e), (ym, rz - .05)], x, "ribwhite", s))
    p += [b(x0 + .7, x1 - .7, ym - .75, ym + .75, rz - .35, rz + .40, M["ribgrey"]), box((5.1, 1.9, .08), ((x0 + x1) / 2, ym, rz + .46), M["grey"], .01)] + vents(x0 + .9, x1 - .9, ym - .75, rz - .02, rz + .32, -1) + vents(x0 + .9, x1 - .9, ym + .75, rz - .02, rz + .32, 1)
    p += [q for k in range(4) for q in window(-4.0 + k * 1.45, y0 + .05, 1.95, -pi / 2, .95, .7, k != 1)] + door(x1 - .05, -3.4, T + .08, 0, "yellow") + [b(x1 - .05, x1 + .03, -2.5, -.3, T, 2.4, M["ribgrey"]), b(x1 - .05, x1 + .08, -2.62, -2.5, T, 2.5, M["yellow"]), b(x1 - .05, x1 + .08, -.3, -.18, T, 2.5, M["yellow"]), b(x1 - .05, x1 + .08, -2.62, -.18, 2.4, 2.54, M["yellow"])]
    # Two columns with platforms, ladders and pipes
    for x, h, r in ((3.15, 6.35, .50), (4.6, 5.0, .42)):
        p += [cyl(r + .22, .3, (x, -3.65, T + .15), M["concrete"], "Z", 20, .02)] + vessel(x, -3.65, T + .25, r, h - .25, "ring", None, -pi / 2, False) + [cyl(r + .012, .24, (x, -3.65, h * .52), M["teamflat"], "Z", 28)]
        for z in (h * .42, h * .80): p += [cyl(r + .45, .05, (x, -3.65, z), M["steel"], "Z", 18)] + rail([(x + (r + .42) * cos(a), -3.65 + (r + .42) * sin(a)) for a in [-pi / 2 + .45 + i * (2 * pi - .9) / 8 for i in range(9)]], z, .62)
        p += beacon(x, -3.65, h + .30)
    p += tube([(3.15, -3.65, 6.6), (3.15, -2.7, 6.6), (3.15, -2.7, 2.2), (1.4, -2.0, 2.2)], .10, "silver", 10) + tube([(4.6, -3.2, 3.6), (4.6, -2.45, 3.6), (4.6, -2.45, 1.1), (3.9, -1.0, 1.1)], .09, "copper", 10) + tube([(3.6, -3.65, 1.5), (4.2, -3.65, 1.5)], .09, "silver", 10)
    # The furnace where it melts
    p += [cyl(1.62, .25, (3.4, .2, T + .12), M["concrete"], "Z", 28, .02), lathe([(1.30, 0), (1.45, .15), (1.45, 1.9), (1.22, 2.3), (.62, 2.75), (.60, 3.1), (.66, 3.15), (.54, 3.15), (.50, 2.8)], (3.4, .2, T + .25), "ribgrey", 28), cyl(.52, .04, (3.4, .2, 3.35), M["lampwarm"], "Z", 20)] + [cyl(1.475, .10, (3.4, .2, z), M["steel"], "Z", 28) for z in (.75, 1.55, 2.3)] + [box((.09, .10, 1.9), (3.4 + 1.48 * cos(a), .2 + 1.48 * sin(a), 1.45), M["steel"], 0, 1, (0, 0, a)) for a in [i * pi / 5 for i in range(10)]]
    p += [box((.22, .75, .6), (4.88, .2, 1.05), M["steel"], .03), box((.10, .42, .28), (4.96, .2, 1.02), M["lampwarm"], .02)] + tube([(1.4, -.75, 2.55), (2.2, -.1, 2.55)], .16, "silver", 12)
    # Regolith comes up a belt from the hopper
    hx, hy = -3.0, 3.7; v = [(hx + sx * a, hy + sy * c, z) for a, c, z in ((1.55, 1.25, 2.75), (.35, .35, 1.15)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    p += [mesh(v, [(4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2), (7, 4, 0, 3), (7, 6, 5, 4), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], M["yellowrib"]), b(hx - 1.6, hx + 1.6, hy - 1.3, hy - 1.2, 2.68, 2.84, M["steel"]), b(hx - 1.6, hx + 1.6, hy + 1.2, hy + 1.3, 2.68, 2.84, M["steel"]), b(hx - 1.6, hx - 1.5, hy - 1.3, hy + 1.3, 2.68, 2.84, M["steel"]), b(hx + 1.5, hx + 1.6, hy - 1.3, hy + 1.3, 2.68, 2.84, M["steel"])]
    heap = box((2.9, 2.3, .5), (hx, hy, 2.62), M["dirt"], .22, 3); p.append(heap)
    p += [q for sx in (-1, 1) for sy in (-1, 1) for q in (rod((hx + sx * 1.45, hy + sy * 1.15, T), (hx + sx * 1.45, hy + sy * 1.15, 2.7), .07, M["steel"], 6), rod((hx + sx * 1.45, hy + sy * 1.15, .5), (hx + sx * 1.45, hy - sy * 1.15, 2.2), .03, M["steel"], 5))]
    u, w = Vector((-3.2, 3.7, .75)), Vector((3.3, 1.35, 3.55)); d = w - u; side = Vector((-d.y, d.x, 0)).normalized() * .36; up = Vector((0, 0, .1))
    p += [mesh([u - side, u + side, w + side, w - side, u - side - up, u + side - up, w + side - up, w - side - up], [(3, 2, 1, 0), (4, 5, 6, 7), (0, 4, 7, 3), (1, 2, 6, 5)], M["rubber"])] + [rod(u + side * s * 1.15 + up * k, w + side * s * 1.15 + up * k, .035, M["yellow"], 5) for s in (-1, 1) for k in (.6, -2.2)] + [rod(u + d * t + side * s * 1.15 + up * .6, u + d * (t + (.04 if i % 2 else -.04)) + side * s * 1.15 - up * 2.2, .02, M["yellow"], 4) for s in (-1, 1) for i, t in enumerate([.06 + j * .068 for j in range(14)])]
    p += [sphere_lump(u + d * t + Vector((0, 0, .07)), .17) for t in (.08, .15, .21, .3, .38, .46, .53, .61, .7, .77, .85, .92)] + [q for t in (.42, .75) for s in (-1, 1) for q in [rod(u + d * t + side * s * 1.6 + Vector((0, 0, -(u + d * t).z + T)), u + d * t + side * s * 1.15 - up * 2, .045, M["steel"], 6)]]
    p += [b(2.95, 5.05, 3.95, 4.85, T, T + .1, M["wood"])] + [box((.62, .26, .15), (3.35 + i * .68, 4.18 + j * .32 + 0, T + .19 + k * .16), M["ingot"], .03) for k in range(3) for i in range(3) for j in range(3) if k < 2 or i < 2] # the metal
    return p + corners(5.2, T), []
def sphere_lump(at, r): bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r * R.uniform(.7, 1.2), location=at, rotation=(R.random() * 3, R.random() * 3, 0)); return finish(bpy.context.object, M["dirt"], 0, 1, False)
mat("yellowrib", (0.55, 0.35, 0.06), 0.55, 0, 0, "panel")

# ---- air ---------------------------------------------------------------------------------------------
def atmosphere(): # four tall reactors that bake gas out of the rock, round a chimney
    T = .3; p = [slab(7.5, T), drift(7.5, T, M["drift"], 1.7), cyl(5.05, .35, (0, 0, T + .17), M["concrete"], "Z", 56, .04), cyl(4.8, 1.35, (0, 0, T + 1.0), M["ring"], "Z", 56), cyl(4.82, .20, (0, 0, T + 1.38), M["teamflat"], "Z", 56), cyl(4.95, .12, (0, 0, T + 1.72), M["frame"], "Z", 56, .02)]
    p += rail([(4.8 * cos(a), 4.8 * sin(a)) for a in [i * pi / 14 for i in range(29)]], T + 1.78, .85)
    for i in range(16):
        a = i * pi / 8 + pi / 16; x, y = 4.8 * cos(a), 4.8 * sin(a); p += window(x, y, T + .85, a, .9, .45, i % 3 > 0) if i % 4 in (0, 3) else [box((.10, .9, .62), (x, y, T + .80), M["grey"], .01, 1, (0, 0, a))] + [box((.14, .86, .04), (x, y, T + .55 + k * .12), M["frame"], 0, 1, (0, 0, a)) for k in range(5)]
    for i in range(4):
        a = i * pi / 2 + pi / 4; c, s = cos(a), sin(a); x, y = 2.62 * c, 2.62 * s; zb = T + 1.78
        p += [cyl(1.62, .30, (x, y, zb + .12), M["concrete"], "Z", 32, .03), lathe([(1.45, 0), (1.45, 4.2), (1.36, 4.55), (1.05, 4.95), (.80, 5.12), (.74, 5.3), (.74, 6.75), (.84, 6.85), (.84, 7.0), (.66, 7.0), (.64, 6.0), (0, 5.9)], (x, y, zb + .2), "ring", 40)]
        p += [cyl(1.475, .09, (x, y, zb + z), M["steel"], "Z", 40) for z in (.55, 1.65, 2.75, 3.85)] + [cyl(1.463, .34, (x, y, zb + 3.3), M["teamflat"], "Z", 40), ring(.70, zb + 7.21, .035, "green", (x, y), 28), cyl(.62, .03, (x, y, zb + 6.55), M["rubber"], "Z", 24)]
        p += [cyl(1.95, .06, (x, y, zb + 4.05), M["steel"], "Z", 28)] + rail([(x + 1.9 * cos(q), y + 1.9 * sin(q)) for q in [a + pi * .45 + k * pi / 7.27 for k in range(9)][:0] or [a - 1.9 + k * 3.8 / 8 for k in range(9)]], zb + 4.08, .75) + ladder(x + 1.60 * c, y + 1.60 * s, zb + .2, zb + 4.9, a, .5, "yellow")
        for k in range(3): b2 = a + (k - 1) * .75; p += [cyl(.09, .10, (x + 1.47 * cos(b2), y + 1.47 * sin(b2), zb + 2.2), M["steel"], "Z", 8)]
        for q in (-.9, .9): p += [rod((x + 1.52 * cos(a + q), y + 1.52 * sin(a + q), zb + .25), (x + 1.52 * cos(a + q), y + 1.52 * sin(a + q), zb + 3.95), .07, M["silver" if q > 0 else "copper"], 8)]
        p += tube([(x - c * .5, y - s * .5, zb + 5.6), (c * .55, s * .55, zb + 5.6)], .22, "silver", 14) # to the chimney
        d = i * pi / 2; u, v = cos(d), sin(d); p += tube([(4.7 * u, 4.7 * v, 1.0), (6.9 * u, 6.9 * v, 1.0), (6.9 * u, 6.9 * v, .2)], .26, "silver", 14) + [box((.35, .8, .72), (5.7 * u, 5.7 * v, .62), M["steel"], .02, 1, (0, 0, d))]
        if i % 2: p += vessel(6.15 * c, 6.15 * s, T, .82, 2.9, lad=a) + tube([(5.6 * c, 5.6 * s, .8), (4.7 * c, 4.7 * s, .8)], .11, "steel", 8)
        else: # coolers
            p += [box((1.9, 2.3, 1.5), (6.1 * c, 6.1 * s, T + .85), M["ribwhite"], .02, 1, (0, 0, a)), box((2.0, 2.4, .10), (6.1 * c, 6.1 * s, T + 1.64), M["frame"], .01, 1, (0, 0, a)), box((2.0, 2.4, .12), (6.1 * c, 6.1 * s, T + .06), M["steel"], .01, 1, (0, 0, a))] + [q for k in (-.58, .58) for q in fan(6.1 * c - s * k, 6.1 * s + c * k, T + 1.69, .50)]
    p += [cyl(.62, 6.6, (0, 0, 5.2), M["ring"], "Z", 28), cyl(.70, .22, (0, 0, 8.45), M["steel"], "Z", 28, .02), cyl(.52, .05, (0, 0, 8.56), M["rubber"], "Z", 24)] + [cyl(.635, .08, (0, 0, z), M["steel"], "Z", 28) for z in (3.4, 5.0, 6.6)] + ladder(.72, 0, 2.1, 8.4, 0) + [rod((0, .6, 8.4), (0, .6, 9.2), .03, M["steel"], 6)] + beacon(0, .6, 9.2)
    return p + corners(7.2, T), []

# ---- pads --------------------------------------------------------------------------------------------
def H(x, y, z, k=1.0, m="mark"): return [b(x - 1.35 * k, x - .95 * k, y - 1.7 * k, y + 1.7 * k, z, z + .008, M[m]), b(x + .95 * k, x + 1.35 * k, y - 1.7 * k, y + 1.7 * k, z, z + .008, M[m]), b(x - .95 * k, x + .95 * k, y - .2 * k, y + .2 * k, z, z + .008, M[m])]
def band(r0, r1, z, m, at=(0, 0), n=56, gaps=0): # a painted ring
    vs = [(at[0] + r * cos(2 * pi * i / n), at[1] + r * sin(2 * pi * i / n), z) for i in range(n) for r in (r0, r1)]
    return mesh(vs, [(2 * i, 2 * i + 1, (2 * i + 3) % (2 * n), (2 * i + 2) % (2 * n)) for i in range(n) if not gaps or i % gaps], M[m])
def mast(x, y, z, h, a): # a light on a lattice
    return [cyl(.38, .25, (x, y, z + .10), M["concrete"], "Z", 14, .02)] + truss((x, y, z + .2), (x, y, z + h), .42, .22, "steel", 8, .026, 3, .014) + [box((.10, 1.3, .08), (x, y, z + h), M["steel"], .01, 1, (0, 0, a))] + [q for k in (-.42, 0, .42) for q in (box((.16, .34, .30), (x - sin(a) * k + cos(a) * .1, y + cos(a) * k + sin(a) * .1, z + h - .05), M["grey"], .02, 1, (0, .5, a)), box((.04, .28, .23), (x - sin(a) * k + cos(a) * .185, y + cos(a) * k + sin(a) * .185, z + h - .10), M["lamp"], .01, 1, (0, .5, a)))]
def pad_():
    T = .3; p = [slab(7.5, T), drift(7.5, T, M["drift"], 1.4), cyl(6.45, .20, (0, 0, T + .09), M["deck"], "Z", 72, .03), ring(6.45, T + .13, .05, "steel", n=72)]; z = T + .194
    for i in range(12): a = i * pi / 6; p.append(box((3.0, .035, .006), (4.85 * cos(a), 4.85 * sin(a), z), M["rubber"], 0, 1, (0, 0, a))) # joints between the plates
    p += [band(5.25, 5.55, z + .006, "markyellow", n=72), band(3.32, 3.38, z + .004, "rubber"), band(6.1, 6.2, z + .006, "mark", n=72, gaps=3)] + H(0, 0, z + .002)
    for i in range(16): a = i * pi / 8 + pi / 16; p += [cyl(.15, .05, (6.3 * cos(a), 6.3 * sin(a), z + .02), M["steel"], "Z", 12), cyl(.09, .05, (6.3 * cos(a), 6.3 * sin(a), z + .06), M["lampwarm" if i % 2 else "green"], "Z", 10)]
    p += mast(6.65, 6.65, T, 5.75, -3 * pi / 4) + mast(-6.65, -6.65, T, 5.75, pi / 4)
    p += shed(4.95, 7.25, -7.1, -5.35, T, 2.65, "ribwhite") + [b(4.93, 7.27, -7.12, -5.33, 2.25, 2.37, M["teamflat"])] + door(5.5, -5.39, T + .08, pi / 2) + window(6.55, -5.39, 1.6, pi / 2, 1.0, .6) + fan(5.6, -6.3, 2.65, .38) + dish(6.7, -6.4, 2.65, .42, .9, 2.0)
    p += lying(-5.55, 6.55, T, .62, 3.0) + tube([(-4.0, 6.55, 1.0), (-3.6, 6.55, 1.0), (-3.6, 6.55, .4), (-2.6, 5.95, .4)], .07, "yellow", 8) + [cyl(.27, .84, (-7.0 + .0, 4.9 - k * .6, T + .42), M["grey" if k else "teamflat"], "Z", 16, .02) for k in range(3)]
    return p, []
SPOT = 2.75 # middle of each landing place, as in Sim::landingSpot
def dronepad():
    T = .25; p = [slab(5.5, T), drift(5.5, T, M["drift"], .9)]
    for sx in (1, -1):
        for sy in (1, -1):
            x, y = sx * SPOT, sy * SPOT; z = .504
            p += [cyl(2.42, .22, (x, y, .39), M["grey"], "Z", 48, .02), cyl(2.30, .02, (x, y, .492), M["concretedark"], "Z", 48), ring(2.42, .46, .035, "steel", (x, y), 48), band(1.98, 2.12, z, "markyellow", (x, y), 48, 6), b(x - .62, x + .62, y - .07, y + .07, z, z + .006, M["mark"]), b(x - .07, x + .07, y - .62, y + .62, z, z + .006, M["mark"])]
            p += [q for k in range(6) for a in [k * pi / 3 + .3] for q in (cyl(.09, .04, (x + 2.30 * cos(a), y + 2.30 * sin(a), .515), M["steel"], "Z", 10), cyl(.055, .04, (x + 2.30 * cos(a), y + 2.30 * sin(a), .54), M["lampwarm" if k % 2 else "green"], "Z", 8))]
    p += [cyl(.70, .18, (0, 0, .36), M["steel"], "Z", 8, .02), cyl(.58, 1.25, (0, 0, 1.02), M["white"], "Z", 8, .03), cyl(.60, .14, (0, 0, 1.36), M["teamflat"], "Z", 8), cyl(.64, .06, (0, 0, 1.66), M["frame"], "Z", 8, .01)] + [box((.03, .30, .5), (.55 * cos(a), .55 * sin(a), .85), M["grey"], .005, 1, (0, 0, a)) for a in [pi / 8 + i * pi / 4 for i in range(8)]]
    p += truss((0, 0, 1.68), (0, 0, 4.4), .36, .22, "steel", 5, .026, 3, .014) + [cyl(.20, .10, (0, 0, 3.4), M["green"], "Z", 14), cyl(.23, .06, (0, 0, 3.50), M["grey"], "Z", 14), rod((0, 0, 4.4), (0, 0, 5.35), .025, M["steel"], 6)] + beacon(0, 0, 5.32)
    p += [lathe([(.16, 0), (.10, .75), (.095, .75), (.15, 0)], (0, 0, 0), "teamplain", 12)]; w = p[-1]; w.matrix_world = Matrix.Translation((-.04, 0, 5.0)) @ Matrix.Rotation(-pi / 2 - .12, 4, "Y") # wind sock
    for k in range(4): a = k * pi / 2 + pi / 4; c, s = cos(a), sin(a); p += tube([(c * .55, s * .55, 1.2), (c * .85, s * .85, 1.0), (c * .92, s * .92, .52)], .035, "yellow", 7, False)
    p += shed(-5.35, -4.35, -.95, .95, T, 1.95) + [b(-5.37, -4.33, -.97, .97, 1.58, 1.69, M["teamflat"])] + door(-4.39, .4, T + .05, 0, "white", .7, 1.5, False) + window(-4.39, -.45, 1.2, 0, .6, .45) + fan(-4.85, 0, 1.95, .3)
    p += crate(4.85, .4, T, .85, .9, .7, "yellow", .06) + crate(4.95, -.55, T, .7, .6, .5, "grey", -.12) + lying(0, 4.95, T, .36, 1.7) + [q for s in (-.8, .8) for q in [rod((s, -5.05, T), (s, -5.05, 1.5), .035, M["steel"], 6)]] + [rod((-.8, -5.05, z), (.8, -5.05, z), .025, M["steel"], 5) for z in (.6, 1.0, 1.5)] + [box((1.2, .035, .18), (0, -4.98 - k * .05, .72 + k * .32), M["carbon"], .01) for k in range(3)] # spare blades
    return p + corners(5.25, T), []
mat("concretedark", (0.20, 0.19, 0.18), 0.9, 0, 0, "concrete"); mat("carbon", (0.05, 0.05, 0.055), 0.4); M["teamplain"] = material("team", (0.9, 0.35, 0.08), 0.7)

# ---- between the buildings ------------------------------------------------------------------------------
def pipe(): # 2 m along X: one wrapped in silver foil, one painted, on a steel foot
    p = [cyl(.15, 2.02, (0, .24, .34), M["silver"], "X", 14), cyl(.10, 2.02, (0, -.22, .30), M["yellow"], "X", 12), b(-.05, .05, -.46, .50, .12, .18, M["steel"]), cyl(.165, .05, (.98, .24, .34), M["steel"], "X", 14), cyl(.175, .07, (0, .24, .34), M["steel"], "X", 14), cyl(.12, .06, (0, -.22, .30), M["steel"], "X", 12)]
    return p + [b(-.05, .05, y - .05, y + .05, -.25, .16, M["steel"]) for y in (-.38, .42)] + [b(-.16, .16, y - .13, y + .13, -.25, .03, M["concrete"], .01) for y in (-.38, .42)] + [rod((-1.01, .02, .19), (1.01, .02, .19), .022, M["cable"], 5)], []
def lamp_post(): return [b(-.2, .2, -.2, .2, -.25, .10, M["concrete"], .02), cyl(.09, .04, (0, 0, .12), M["steel"], "Z", 10), cyl(.055, 3.4, (0, 0, 1.8), M["steel"], "Z", 10, 0, .035), rod((0, 0, 3.42), (0, .62, 3.56), .028, M["steel"], 6), box((.20, .52, .07), (0, .82, 3.55), M["grey"], .02), box((.14, .40, .03), (0, .83, 3.505), M["lampwarm"]), box((.42, .34, .02), (0, -.05, 3.62), M["solar"], 0, 1, (.4, 0, 0)), box((.12, .10, .24), (0, .08, 1.2), M["grey"], .01)], []
def antenna(): # the colony is here to stay
    p = [cyl(.62, 1.2, (0, 0, -.05), M["concrete"], "Z", 24, .03)] + truss((0, 0, .5), (0, 0, 13.0), .75, .18, "steel", 16, .036, 3, .016) + [rod((0, 0, 13), (0, 0, 14.6), .035, M["steel"], 7)] + beacon(0, 0, 14.55) + ladder(-.02, 0, .6, 12.6, 0, .22)
    for z, a in ((8.2, .4), (10.4, 2.6)): p += dish(cos(a) * .55, sin(a) * .55, z - .45, .72, .1, a) + [rod((0, 0, z), (cos(a) * .5, sin(a) * .5, z), .04, M["steel"], 6)]
    return p + [box((.35, .10, .9), (.22 * cos(a), .22 * sin(a), 11.6), M["frame"], .02, 1, (0, 0, a + pi / 2)) for a in (0, 2.09, 4.19)] + [box((1.75, .03, 1.05), (1.0, 0, 13.35), M["teamplain"], .01)], []
def key_site(): # a radio mast with banners in the colour of whoever holds the place
    p = [cyl(1.75, 2.3, (0, 0, -.85), M["concrete"], "Z", 8, .04), cyl(1.30, .10, (0, 0, .35), M["steel"], "Z", 24, .01), cyl(1.40, .06, (0, 0, .33), M["teamplain"], "Z", 24)] + truss((0, 0, .4), (0, 0, 10.2), 1.25, .26, "steel", 11, .05, 3, .022)
    for i in range(3):
        d = i * 2 * pi / 3 + pi / 3; e, f = cos(d), sin(d)
        p += [rod((e * .1, f * .1, 9.2), (e * 2.0, f * 2.0, 9.2), .035, M["steel"], 6), rod((e * .1, f * .1, 5.68), (e * 1.98, f * 1.98, 5.68), .03, M["steel"], 6), box((1.55, .035, 3.4), (e * 1.15, f * 1.15, 7.42), M["teamplain"], .01, 1, (0, 0, d))]
        p += [box((.5, .55, .75), (e * 1.18, f * 1.18, .75), M["white"], .02, 1, (0, 0, d)), box((.03, .34, .22), (e * 1.44, f * 1.44, .9), M["blue"], 0, 1, (0, 0, d)), box((.03, .40, .20), (e * 1.44, f * 1.44, .58), M["grey"], 0, 1, (0, 0, d))]
    return p + [cyl(.36, .08, (0, 0, 10.24), M["steel"], "Z", 16), cyl(.17, .30, (0, 0, 10.45), M["lampwarm"], "Z", 14), cyl(.21, .05, (0, 0, 10.63), M["steel"], "Z", 14), cyl(.03, 1.25, (0, 0, 11.2), M["steel"], "Z", 7)], []

every = ["lander", "ship", "solar", "battery", "reactor", "greenhouse", "extractor", "pump", "garage", "lab", "refinery", "atmosphere", "pad_", "dronepad", "pipe", "lamp_post", "antenna", "key_site"]
if some != ["library"]: build(some or every, (PRE + "/" if some else OUT) + "base.glb")
