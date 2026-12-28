# Builds assets/models/real.glb: buildings as they would really look, with surfaces from pictures (materials named x@panel
# and so on, see shaders/mesh.frag.hlsl). A model here takes the place of the one with the same name in the other files.
# Run: Blender -b --factory-startup -P tools/make_real.py -- <repo dir> <preview dir>
import bpy, math, random, sys, os
argv = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["", "--", argv[0], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_models.py")).read(), "make_models.py", "exec"))
PRE = argv[1]; os.makedirs(PRE, exist_ok=True)
R = random.Random(7)
reset(); M = mats()
def mat(key, color, rough, metal=0.0, emit=0.0, skin=None): M[key] = material(key + ("@" + skin if skin else ""), color, rough, metal, emit)
mat("white", (0.60, 0.59, 0.56), 0.45, 0, 0, "panel"); mat("ring", (0.56, 0.55, 0.52), 0.45, 0, 0, "round"); mat("steel", (0.36, 0.37, 0.38), 0.42, 0.8); mat("frame", (0.50, 0.50, 0.49), 0.45, 0.3)
mat("grey", (0.24, 0.25, 0.26), 0.55, 0.1, 0, "panel"); mat("ribwhite", (0.55, 0.54, 0.51), 0.5, 0, 0, "ribs"); mat("ribgrey", (0.23, 0.25, 0.27), 0.5, 0, 0, "ribs"); mat("ribsand", (0.42, 0.33, 0.22), 0.55, 0, 0, "ribs")
M["teamrib"] = material("team@ribs", (0.9, 0.35, 0.08), 0.5); M["teamflat"] = material("team@panel", (0.9, 0.35, 0.08), 0.5)
mat("slab", (0.34, 0.29, 0.245), 0.9, 0, 0, "concrete"); mat("concrete", (0.42, 0.41, 0.39), 0.88, 0, 0, "concrete"); mat("drift", (0.30, 0.143, 0.08), 0.97, 0, 0, "sand"); mat("earth", (0.075, 0.048, 0.032), 0.97, 0, 0, "soil")
mat("rubber", (0.03, 0.03, 0.032), 0.75); mat("canvas", (0.33, 0.30, 0.24), 0.92); mat("yellow", (0.62, 0.38, 0.05), 0.5); mat("lampwarm", (1.0, 0.72, 0.42), 0.4, 0, 2.2); mat("pane", (0.55, 0.75, 0.85), 0.05)
mat("win", (0.10, 0.075, 0.05), 0.06, 0, 0, "window"); mat("winlit", (1.0, 0.66, 0.36), 0.06, 0, 1.6, "window")
mat("brick", (0.33, 0.135, 0.085), 0.9, 0, 0, "brick"); mat("brickdark", (0.21, 0.125, 0.095), 0.9, 0, 0, "brick"); mat("stucco", (0.60, 0.565, 0.49), 0.9, 0, 0, "stucco"); mat("stuccowarm", (0.50, 0.40, 0.29), 0.9, 0, 0, "stucco")
mat("slate", (0.105, 0.112, 0.125), 0.75, 0, 0, "slate"); mat("paving", (0.34, 0.325, 0.30), 0.9, 0, 0, "paving"); mat("floor", (0.20, 0.17, 0.14), 0.9, 0, 0, "paving"); mat("turf", (0.095, 0.135, 0.042), 0.97, 0, 0, "turf"); mat("leaves", (0.075, 0.125, 0.032), 0.85, 0, 0, "leaves"); mat("leaves2", (0.10, 0.15, 0.04), 0.85, 0, 0, "leaves")
mat("bark", (0.115, 0.085, 0.062), 0.95); mat("timber", (0.62, 0.60, 0.55), 0.6); mat("wood", (0.20, 0.125, 0.07), 0.8); [mat("wood%d" % i, c, 0.85) for i, c in enumerate(((0.17, 0.115, 0.07), (0.205, 0.14, 0.088), (0.145, 0.10, 0.066)))]; mat("lead", (0.13, 0.135, 0.145), 0.6, 0.3); mat("solar", (0.013, 0.02, 0.05), 0.16, 0.2, 0, "cells"); mat("bin", (0.05, 0.075, 0.06), 0.55)
mat("doorgreen", (0.035, 0.075, 0.06), 0.35); mat("doorred", (0.17, 0.03, 0.03), 0.35); mat("pot", (0.36, 0.16, 0.09), 0.85)

def mesh(verts, faces, m, smooth=False, bevel=0.0):
    me = bpy.data.meshes.new("m"); me.from_pydata(verts, [], faces); o = bpy.data.objects.new("m", me); bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    return finish(o, m, bevel, 1, smooth)
def b(x0, x1, y0, y1, z0, z1, m, bevel=0.0): return box((x1 - x0, y1 - y0, z1 - z0), ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), m, bevel, 1)
def leafage(at, count, size, m, spread, squash=1.0, inner=0.55): # a crown of many small leaves, lit as one soft body
    c = Vector(at); vs, fs, ns = [], [], []
    for _ in range(count):
        d = Vector((R.gauss(0, 1), R.gauss(0, 1), R.gauss(0, 1))).normalized(); lump = 0.80 + 0.35 * noise.noise(d * 2.1 + c)
        p = c + Vector((d.x, d.y, d.z * squash)) * spread * lump * R.uniform(inner, 1.0) ** 0.5
        n = (d + Vector((R.gauss(0, .45), R.gauss(0, .45), R.gauss(0.25, .45)))).normalized(); u = n.orthogonal().normalized(); u = Matrix.Rotation(R.random() * 6.28, 3, n) @ u; v = n.cross(u); s = size * R.uniform(0.7, 1.3); k = len(vs)
        vs += [p - u * s, p - v * s * 0.55, p + u * s, p + v * s * 0.55]; fs += [(k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 1, k)]; ns += [(d * 0.8 + Vector((0, 0, 0.35))).normalized()] * 4
    o = mesh(vs, fs, m); o.data.normals_split_custom_set_from_vertices(ns); return o
def tree(x, y, z, h, r, m="leaves"):
    top = Vector((x + R.uniform(-.2, .2), y + R.uniform(-.2, .2), z + h * 0.55)); p = [rod((x, y, z - 0.1), top, 0.085, M["bark"], 7)]
    for i in range(5):
        a = i * 1.257 + R.random(); q = top + Vector((math.cos(a) * r * .55, math.sin(a) * r * .55, h * R.uniform(.08, .3))); p.append(rod(top - Vector((0, 0, h * R.uniform(0, .15))), q, 0.035, M["bark"], 5)); p.append(leafage(q, 95, 0.13, M[m], r * 0.62, 0.8, 0.2))
    return p + [leafage((top.x, top.y, z + h - r * .55), 170, 0.13, M[m], r * 0.75, 0.85, 0.2)]
def drift(half, top, m, reach=1.5): # sand blown onto a slab: thin patches near its edges, none where the wind keeps it clear
    n = int(half * 2 / 0.3); st = 2 * half / n; hs = {}
    for i in range(n + 1):
        for j in range(n + 1):
            x, y = -half + i * st, -half + j * st; e = half - max(abs(x), abs(y)); near = max(0.0, 1 - e / reach)
            k = noise.noise(Vector((x * .42, y * .42, 3.1 + half))) + .35 * noise.noise(Vector((x * 1.3, y * 1.3, 9.0)))
            hs[i, j] = min(.17, (k * .55 + near * .34 - .30) * (0.45 + .55 * near)) - (.03 if e < .01 else 0)
    vs, at, fs = [], {}, []
    for i in range(n):
        for j in range(n):
            q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            if max(hs[c] for c in q) <= 0: continue
            for c in q:
                if c not in at: at[c] = len(vs); vs.append((min(half - .02, max(-half + .02, -half + c[0] * st)), min(half - .02, max(-half + .02, -half + c[1] * st)), top + max(hs[c], -.03)))
            fs.append(tuple(at[c] for c in q))
    return mesh(vs, fs, m, True)
def slab(half, top): return b(-half, half, -half, half, -2.0, top, M["slab"], 0.06)
def lamp_low(x, y, z): return [cyl(0.05, 0.62, (x, y, z + .31), M["steel"], "Z", 8), cyl(0.085, 0.10, (x, y, z + .66), M["lampwarm"], "Z", 10), cyl(0.11, 0.04, (x, y, z + .73), M["steel"], "Z", 10)]

# ---- a yard of cargo containers -------------------------------------------------------------
def container(x, y, z, m, along="x", L=5.5): # as on ships: ribbed steel between corner posts, two doors with locking bars at one end
    W, H = 2.3, 2.35; p = []
    def q(x0, x1, y0, y1, z0, z1, mm, bev=0.0):
        if along == "x": return b(x + x0, x + x1, y + y0, y + y1, z + z0, z + z1, mm, bev)
        return b(x - y1, x - y0, y + x0, y + x1, z + z0, z + z1, mm, bev)
    l, w = L / 2, W / 2; solid = {"teamrib": "teamflat", "ribwhite": "white", "ribgrey": "grey", "ribsand": "ribsand"}[m]
    p.append(q(-l + .05, l - .05, -w + .06, w - .06, .14, H - .05, M[m]))
    for sx in (-1, 1):
        for sy in (-1, 1): p.append(q(sx * l - .07, sx * l + .07, sy * w - .07, sy * w + .07, .0, H, M[solid], .012))
        for z0 in (0.02, H - .13): p.append(q(sx * l - .05, sx * l + .05, -w, w, z0, z0 + .13, M[solid], .01))
    for sy in (-1, 1):
        for z0 in (0.02, H - .11): p.append(q(-l, l, sy * w - .045, sy * w + .045, z0, z0 + (.15 if z0 < 1 else .11), M[solid], .01))
    for sx in (-1, 1): # corner castings
        for sy in (-1, 1):
            for z0 in (-.005, H - .13): p.append(q(sx * l - .10, sx * l + .10, sy * w - .09, sy * w + .09, z0, z0 + .135, M["steel"], .015))
    for s in (-1, 1): # doors
        p.append(q(l - .06, l + .015, s * .55 - .50, s * .55 + .50, .17, H - .15, M[solid], .015))
        for k in (.18, .78): p.append(q(l + .02, l + .055, s * k - .018, s * k + .018, .10, H - .10, M["steel"])); p.append(q(l + .02, l + .075, s * k - .03, s * k + .03, 1.02, 1.10, M["steel"])); p.append(q(l + .05, l + .075, s * k - .02, s * k + .20 * s, .92, .96, M["steel"]))
        for k in (.35, .95, 1.55, 2.0): p.append(q(l - .02, l + .035, s * 1.03 - .05, s * 1.03 + .05, k, k + .07, M["steel"]))
        p.append(q(l + .012, l + .02, s * .48 - .13, s * .48 + .13, 1.5, 1.75, M["timber"]))
    return p
def storage():
    T = 0.12; p = [slab(3.5, T), drift(3.5, T, M["drift"])]
    p += container(-0.55, -1.95, T, "ribwhite") + container(-0.55, 0.50, T, "teamrib") + container(-0.35, -0.75, T + 2.36, "ribgrey")
    # A tent of canvas over pallets, drums, and bottles of gas in a rack
    for i, (x, y) in enumerate(((-2.3, 2.62), (-0.9, 2.68))):
        p += [b(x - .6, x + .6, y - .5, y + .5, T, T + .06, M["wood"]), b(x - .6, x + .6, y - .5, y + .5, T + .10, T + .14, M["wood"])] + [b(x - .6, x + .6, y + k - .05, y + k + .05, T + .05, T + .11, M["wood"]) for k in (-.42, 0, .42)]
        if i: p += [b(x - .52, x + .02, y - .42, y + .42, T + .14, T + .72, M["white"], .03), b(x + .06, x + .53, y - .42, y + .40, T + .14, T + .52, M["yellow"], .03), b(x - .40, x + .0, y - .3, y + .3, T + .72, T + 1.10, M["grey"], .03)]
        else:
            o = box((1.2, 1.02, 0.95), (x, y, T + .60), M["canvas"], .16, 3)
            for v in o.data.vertices: v.co += Vector((noise.noise(v.co * 3) * .06, noise.noise(v.co * 3 + Vector((5, 0, 0))) * .06, 0))
            p += [o] + [box((.045, 1.07, .97), (x + k, y, T + .605), M["yellow"], .15, 2) for k in (-.3, .3)]
    for i in range(5): x, y = 0.25 + (i % 3) * .62, 2.45 + (i // 3) * .60; p += [cyl(.27, .84, (x, y, T + .42), M["teamflat" if i == 1 else "grey" if i % 2 else "steel"], "Z", 18, .02)] + [cyl(.283, .03, (x, y, T + k), M["steel"], "Z", 18) for k in (.28, .56)]
    for i in range(4): y = -2.75 + i * .42; p += [cyl(.155, 1.25, (2.95, y, T + .66), M["white"], "Z", 14, .03), sphere_cap(.15, (2.95, y, T + 1.27)), cyl(.04, .12, (2.95, y, T + 1.45), M["steel"], "Z", 8)]
    p += [rod((3.16, -3.0, T + k), (3.16, -1.25, T + k), .022, M["yellow"], 6) for k in (.45, 1.05)] + [rod((3.16, y, T), (3.16, y, T + 1.15), .028, M["yellow"], 6) for y in (-3.0, -2.12, -1.25)]
    # A small loading crane on its own post
    x, y = 2.85, 0.55; p += [cyl(.24, .10, (x, y, T + .05), M["steel"], "Z", 16), cyl(.12, 4.9, (x, y, T + 2.45), M["yellow"], "Z", 14), cyl(.17, .35, (x, y, T + 4.3), M["steel"], "Z", 14), box((3.9, .16, .24), (x - 1.55, y, T + 5.02), M["yellow"], .015), rod((x, y, T + 5.9), (x - 3.1, y, T + 5.15), .025, M["steel"], 5), rod((x, y, T + 4.9), (x, y, T + 5.95), .06, M["yellow"], 8), box((.55, .42, .40), (x + .45, y, T + 5.02), M["grey"], .03)]
    p += [box((.32, .30, .26), (x - 2.6, y, T + 4.78), M["grey"], .03), rod((x - 2.6, y, T + 4.7), (x - 2.6, y, T + 3.55), .012, M["steel"], 5), cyl(.05, .16, (x - 2.6, y, T + 3.5), M["yellow"], "Z", 8)]
    p += [rod((x + .16, y + k, T + .1), (x + .16, y + k, T + 4.1), .016, M["steel"], 5) for k in (-.16, .16)] + [rod((x + .16, y - .16, T + .3 + i * .32), (x + .16, y + .16, T + .3 + i * .32), .012, M["steel"], 4) for i in range(12)]
    for x, y in ((3.2, 3.2), (-3.25, 3.25), (3.25, -3.3)): p += lamp_low(x, y, T)
    return p, []
def sphere_cap(r, at): bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=r, location=at); return finish(bpy.context.object, M["white"])

# ---- a home under glass -----------------------------------------------------------------------
def turned(objs, a): # about the middle
    for o in objs: o.matrix_world = Matrix.Rotation(a, 4, "Z") @ o.matrix_world
    return objs
def lock(x0): # a round airlock on legs, pointing along +X from x0
    z = 1.62; p = [cyl(1.18, 2.1, (x0 + .95, 0, z), M["white"], "X", 32, .10), cyl(1.27, .16, (x0 + .25, 0, z), M["frame"], "X", 32, .03), cyl(1.27, .16, (x0 + 1.72, 0, z), M["frame"], "X", 32, .03), cyl(1.02, .08, (x0 + 2.02, 0, z), M["grey"], "X", 32, .02), cyl(1.215, .22, (x0 + 1.0, 0, z), M["teamflat"], "X", 32)]
    p += [box((.09, 1.08, 1.72), (x0 + 2.07, 0, z - .12), M["frame"], .30, 5), box((.09, .92, 1.56), (x0 + 2.10, 0, z - .12), M["white"], .26, 5), cyl(.15, .05, (x0 + 2.16, 0, z + .28), M["winlit"], "X", 14), rod((x0 + 2.19, .28, z - .35), (x0 + 2.19, .28, z + .02), .022, M["yellow"], 6)]
    p += [box((.95, 1.5, .07), (x0 + 2.45, 0, .70), M["steel"], .01)] + [box((.28, 1.4, .05), (x0 + 3.02 + i * .26, 0, .55 - i * .17), M["steel"], .01) for i in range(2)]
    for s in (-1, 1): p += [rod((x0 + .4, s * .85, .25), (x0 + .4, s * .8, z - .7), .07, M["steel"], 8), rod((x0 + 1.6, s * .85, .25), (x0 + 1.6, s * .8, z - .7), .07, M["steel"], 8), rod((x0 + 2.05, s * .72, .7), (x0 + 2.05, s * .72, 1.62), .02, M["yellow"], 6), rod((x0 + 2.88, s * .72, .7), (x0 + 2.88, s * .72, 1.62), .02, M["yellow"], 6), rod((x0 + 2.05, s * .72, 1.62), (x0 + 2.88, s * .72, 1.62), .02, M["yellow"], 6), rod((x0 + 2.88, s * .72, 1.62), (x0 + 3.4, s * .72, 1.18), .02, M["yellow"], 6)]
    return p + [box((.14, .30, .14), (x0 + 2.05, 0, z + 1.08), M["lampwarm"], .02), box((.2, .42, .05), (x0 + 2.08, 0, z + 1.18), M["steel"], .01)]
def dome():
    T, r, z0, zs, seg = 0.16, 5.75, 1.75, 0.70, 64; p = [slab(7.5, T), drift(7.5, T, M["drift"], 1.7)]
    # The foot: a heavy ring in panels, with anchors that hold the pressure down
    p += [cyl(r + .42, 1.20, (0, 0, T + .60), M["ring"], "Z", seg, .05), cyl(r + .55, .22, (0, 0, T + .11), M["concrete"], "Z", seg, .04), cyl(r + .50, .14, (0, 0, T + 1.26), M["frame"], "Z", seg, .03), cyl(r + .34, .26, (0, 0, T + 1.44), M["frame"], "Z", seg, .04), cyl(r + .435, .13, (0, 0, T + .96), M["teamflat"], "Z", seg)]
    for i in range(24):
        a = (i + .5) * math.pi / 12; near = min(abs((a - q + math.pi) % (2 * math.pi) - math.pi) for q in (0, math.pi)); c, s = math.cos(a), math.sin(a)
        if near < .28: continue
        if i % 2: p += [box((.05, .72, .34), ((r + .43) * c, (r + .43) * s, T + .56), M["frame"], .08, 3, (0, 0, a)), box((.05, .60, .22), ((r + .455) * c, (r + .455) * s, T + .56), M["winlit" if i % 4 == 1 else "win"], .06, 3, (0, 0, a))]
        else: p += [box((.62, .17, 1.12), ((r + .62) * c, (r + .62) * s, T + .56), M["frame"], .03, 1, (0, 0, a), lambda v: setattr(v, "x", v.x - (.30 if v.x > 0 and v.z > 0 else 0))), box((.40, .46, .07), ((r + .98) * c, (r + .98) * s, T + .035), M["steel"], .01, 1, (0, 0, a))] + [cyl(.035, .10, ((r + 1.06) * c - k * s, (r + 1.06) * s + k * c, T + .10), M["steel"], "Z", 6) for k in (-.15, .15)]
    # Glass between triangles of steel
    def shell(rad):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=rad, location=(0, 0, 0)); o = bpy.context.object
        bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.bisect(plane_co=(0, 0, .001), plane_no=(0, 0, 1), clear_inner=True, use_fill=False); bpy.ops.mesh.remove_doubles(threshold=.03); bpy.ops.object.mode_set(mode="OBJECT")
        for v in o.data.vertices: v.co.z = v.co.z * zs + z0
        return o
    s = shell(r + .02); edges = [(s.matrix_world @ s.data.vertices[e.vertices[0]].co, s.matrix_world @ s.data.vertices[e.vertices[1]].co) for e in s.data.edges]; nodes = [v.co.copy() for v in s.data.vertices]; bpy.data.objects.remove(s)
    for u, v in edges:
        if max(u.z, v.z) > z0 + .05: p.append(rod(u, v, .040, M["frame"], 6))
    for v in nodes:
        if v.z > z0 + .1: d = Vector((v.x, v.y, v.z - z0)).normalized(); o = cyl(.115, .05, (0, 0, 0), M["steel"], "Z", 10); o.matrix_world = Matrix.Translation(v + d * .04) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4(); p.append(o)
    g = [finish(shell(r - .02), M["pane"], 0, 1, False)]
    # Inside: a round house on two floors, a gallery, and a garden in beds
    f = T + 1.60; p += [cyl(r - .05, .10, (0, 0, f - .05), M["floor"], "Z", seg)]
    for k, (rad, h, zz) in enumerate(((2.35, 1.45, f), (1.75, 1.15, f + 1.60))):
        p += [cyl(rad, h, (0, 0, zz + h / 2), M["ring"], "Z", 40, .03), cyl(rad + (.55 if not k else .22), .15, (0, 0, zz + h + .075), M["frame" if not k else "grey"], "Z", 40, .03)]
        for i in range(10 - 2 * k):
            a = i * 2 * math.pi / (10 - 2 * k) + .3; c, si = math.cos(a), math.sin(a); door = not k and i % 5 == 0
            p.append(box((.06, .82, 1.26 if door else .66), (rad * c, rad * si, zz + (.65 if door else h * .55)), M["grey"], .02, 1, (0, 0, a))); p.append(box((.07, .70, 1.14 if door else .54), ((rad + .01) * c, (rad + .01) * si, zz + (.63 if door else h * .55)), M["winlit" if (i + k) % 3 else "win"], .01, 1, (0, 0, a)))
    for i in range(18): a = i * math.pi / 9; c, si = math.cos(a), math.sin(a); p.append(rod((2.82 * c, 2.82 * si, f + 1.58), (2.82 * c, 2.82 * si, f + 2.20), .018, M["steel"], 5))
    bpy.ops.mesh.primitive_torus_add(major_radius=2.82, minor_radius=.024, major_segments=40, minor_segments=6, location=(0, 0, f + 2.20)); p.append(finish(bpy.context.object, M["steel"]))
    p += [cyl(.7, .25, (0, 0, f + 3.02), M["grey"], "Z", 20, .04), cyl(.10, .35, (.3, .2, f + 3.25), M["steel"], "Z", 8)]
    for i in range(6):
        a = i * math.pi / 3 + .52; c, si = math.cos(a), math.sin(a); x, y = 4.25 * c, 4.25 * si
        p += [box((1.35, 2.1, .32), (x, y, f + .16), M["concrete"], .04, 1, (0, 0, a)), box((1.17, 1.92, .06), (x, y, f + .31), M["earth"], 0, 1, (0, 0, a))]
        if i % 2: p += tree(x, y, f + .3, 2.2 if i != 3 else 1.9, .95, "leaves" if i != 3 else "leaves2")
        for k in range(5): q = Vector((x, y, 0)) + Matrix.Rotation(a, 3, "Z") @ Vector((R.uniform(-.38, .38), -.75 + k * .37, 0)); p.append(leafage((q.x, q.y, f + .46), 60, .12, M["leaves2" if k % 2 else "leaves"], .38, .8, .2))
    p += lock(r + .15) + turned(lock(r + .15), math.pi)
    # Machines outside: air conditioning, tanks and pipes
    for sx, sy in ((1, 1), (-1, -1)):
        x, y = sx * 5.9, sy * 5.9; p += [box((1.5, 1.05, .95), (x, y, T + .58), M["white"], .04, 1), box((1.5, 1.05, .10), (x, y, T + .06), M["steel"], 0)] + [cyl(.36, .07, (x + k, y, T + 1.08), M["rubber"], "Z", 20) for k in (-.37, .37)] + [box((.05, .9, .03), (x - .62 + k * .11, y - sy * .53, T + .55), M["grey"], 0, 1, (math.pi / 2, 0, 0)) for k in range(12)]
        p += [rod((x - sx * .6, y - sy * .3, T + .35), (x - sx * 1.65, y - sy * 1.35, T + .35), .075, M["steel"], 10), rod((x - sx * .3, y - sy * .5, T + .62), (x - sx * 1.5, y - sy * 1.65, T + .62), .055, M["yellow"], 8)]
        x, y = sx * 5.9, -sy * 5.9
        for k in (-.45, .45): p += [cyl(.36, 1.75, (x + k, y, T + 1.08), M["white"], "Z", 22, .12), cyl(.37, .06, (x + k, y, T + .72), M["steel"], "Z", 22), cyl(.37, .10, (x + k, y, T + 1.52), M["teamflat"], "Z", 22), cyl(.05, .22, (x + k, y, T + 2.02), M["steel"], "Z", 8)]
        p += [rod((x - .45, y, T + 2.1), (x + .45, y, T + 2.1), .035, M["steel"], 6), box((1.7, .8, .16), (x, y, T + .10), M["concrete"], .03), rod((x - sx * .2, y + sy * .4, T + .4), (x - sx * 1.55, y + sy * 1.7, T + .4), .06, M["steel"], 8)]
    for x, y in ((7.0, 2.2), (7.0, -2.2), (-7.0, 2.2), (-7.0, -2.2)): p += lamp_low(x, y, T)
    return p, g

# ---- three town houses, wall to wall -----------------------------------------------------------
G = 0.16 # height of the garden above the street
def facade(m, side, at, y0, y1, z0, z1, holes, thick=.24): # a wall across Y at x = at with openings; side: which way it looks
    ys = sorted({y0, y1, *[v for h in holes for v in h[:2]]}); zs = sorted({z0, z1, *[v for h in holes for v in h[2:4]]}); p = []; a, c = (at - thick, at) if side > 0 else (at, at + thick)
    for z, zz in zip(zs, zs[1:]):
        run = None
        for y, yy in zip(ys, ys[1:]):
            hole = any(h[0] <= (y + yy) / 2 <= h[1] and h[2] <= (z + zz) / 2 <= h[3] for h in holes)
            if not hole: run = (run[0] if run else y, yy)
            if run and (hole or yy == ys[-1]): p.append(b(a, c, run[0], run[1], z, zz, M[m])); run = None
    return p
def sash(side, at, h, head): # a wooden window set back into the wall, with a stone sill and head
    y0, y1, z0, z1 = h; x = at - side * .13; t = .055; mid = (z0 + z1) / 2; lit = M["winlit" if R.random() < .55 else "win"]; q = lambda xa, xb, *k: b(min(xa, xb), max(xa, xb), *k)
    p = [q(x - side * .03, x - side * .01, y0, y1, z0, z1, lit)]
    for (a, c, d, e) in ((y0, y0 + t, z0, z1), (y1 - t, y1, z0, z1), (y0, y1, z0, z0 + t * 1.3), (y0, y1, z1 - t, z1), (y0, y1, mid - .03, mid + .03)): p.append(q(x - side * .04, x + side * .03, a, c, d, e, M["timber"]))
    n = 2 if y1 - y0 < 1.4 else 3
    for i in range(1, n): k = y0 + (y1 - y0) * i / n; p.append(q(x - side * .02, x + side * .015, k - .014, k + .014, z0, z1, M["timber"]))
    return p + [q(at - side * .10, at + side * .07, y0 - .08, y1 + .08, z0 - .10, z0, M["concrete"], .01), q(at - side * .2, at + side * .025, y0 - .11, y1 + .11, z1, z1 + .19, M[head])]
def pipe_down(x, y, z0, z1): return [rod((x, y, z0), (x, y, z1), .045, M["lead"], 8)] + [b(x - .065, x + .065, y - .065, y + .065, z, z + .05, M["lead"]) for z in (z0 + .8, z0 + 2.9, z1 - .5)]
def home_row():
    p = [b(-7.5, 7.5, -7.5, 7.5, -2.0, G - .02, M["concrete"], .04), b(-7.1, -4.3, -7.1, 7.1, G - .05, G + .03, M["turf"]), b(3.15, 7.35, -7.3, 7.3, G - .05, G + .012, M["paving"])]
    w, xf, xb, eave, ridge = 4.5, 2.6, -4.2, 5.75, 8.55; mx = (xf + xb) / 2
    looks = (("brick", "concrete", "doorgreen", 0.0), ("stucco", "timber", "doorred", .12), ("brickdark", "concrete", None, -.06))
    for i, (wall, head, door, up) in enumerate(looks):
        y0 = -6.75 + i * w; y1 = y0 + w; ym = (y0 + y1) / 2; e, rz = eave + up, ridge + up; z = G
        dy = y0 + 1.0; dr = (dy - .50, dy + .50, z + .42, z + 2.95) # the front door with a light above it
        front = [(y0 + 2.05, y1 - .55, z + 1.00, z + 2.75)] + [(y0 + .62, y0 + 1.62, z + 3.75, z + 5.25), (y1 - 1.72, y1 - .72, z + 3.75, z + 5.25)]
        rear = [(y0 + .7, y0 + 2.2, z + .95, z + 2.55), (y0 + .8, y0 + 1.8, z + 3.75, z + 5.1), (y1 - 1.7, y1 - .7, z + 3.75, z + 5.1)]; rd = (y1 - 1.55, y1 - .6, z + .25, z + 2.5)
        p += facade(wall, 1, xf, y0, y1, z - .1, e, front + [dr]) + facade(wall, -1, xb, y0, y1, z - .1, e, rear + [rd])
        for h in front: p += sash(1, xf, h, head)
        for h in rear: p += sash(-1, xb, h, head)
        for y, s in ((y0, -1), (y1, 1)): # the walls at both ends of the row; bricked-up places for windows, as was usual
            if (i, s) in ((0, -1), (2, 1)): p += [b(xb, xf, min(y, y - s * .24), max(y, y - s * .24), z - .1, e, M[wall]), b(xb - .01, xf + .03, min(y, y + s * .04), max(y, y + s * .04), z - .1, z + .38, M["concrete"])] + [b(a, a + .95, min(y, y + s * .03), max(y, y + s * .03), z + c, z + c + d, M["brickdark"]) for a, c, d in ((-1.2, 3.75, 1.5), (-1.2, 1.0, 1.65))] + [b(a - .1, a + 1.05, min(y, y + s * .06), max(y, y + s * .06), z + c, z + c + .12, M["concrete"]) for a, c in ((-1.2, 3.63), (-1.2, .88), (-1.2, 5.25), (-1.2, 2.65))]
        p += [b(xb + .10, xb + .15, rd[0] + .05, rd[1] - .05, rd[2], rd[3] - .05, M["doorgreen"]), b(xb + .08, xb + .12, rd[0] + .22, rd[1] - .22, rd[2] + 1.1, rd[3] - .25, M["winlit" if i else "win"]), b(xb - .14, xb + .05, rd[0] - .12, rd[1] + .12, rd[3], rd[3] + .16, M["concrete"], .01), b(xb - .45, xb, rd[0] - .1, rd[1] + .1, z - .1, z + .2, M["concrete"], .01)]
        p.append(b(xb + .5, xf - .5, y0 + .3, y1 - .3, z, e - .05, M["rubber"])) # dark rooms, seen through nothing
        p += [b(xf - .02, xf + .035, y0, y1, z + 3.12, z + 3.27, M["concrete" if wall != "stucco" else "timber"]), b(xf - .02, xf + .05, y0, y1, z - .1, z + .38, M["concrete"], .01)]
        # Door, frame, steps, railing
        dm = M[door] if door else M["team"]; p += [b(xf - .20, xf - .14, dr[0] + .07, dr[1] - .07, dr[2], dr[2] + 2.02, dm, .01), b(xf - .19, xf - .15, dr[0] + .07, dr[1] - .07, dr[2] + 2.12, dr[3] - .06, M["winlit"])]
        for a, c, d, h in ((dr[0], dr[0] + .07, dr[2], dr[3]), (dr[1] - .07, dr[1], dr[2], dr[3]), (dr[0], dr[1], dr[2] + 2.02, dr[2] + 2.12), (dr[0], dr[1], dr[3] - .06, dr[3])): p.append(b(xf - .21, xf - .08, a, c, d, h, M["timber"]))
        for k in (-.2, .2):
            for d, h in ((.25, .85), (1.05, 1.80)): p.append(b(xf - .145, xf - .125, dy + k - .14, dy + k + .14, dr[2] + d, dr[2] + h, dm, .008))
        p += [b(xf - .13, xf - .08, dy + .28, dy + .33, dr[2] + .95, dr[2] + 1.0, M["yellow"]), b(xf - .15, xf + .04, dr[0] - .10, dr[1] + .10, dr[3], dr[3] + .20, M["concrete"], .01), b(xf - .2, xf + .55, dy - .68, dy + .68, z - .1, z + .40, M["concrete"], .012), b(xf + .55, xf + .85, dy - .68, dy + .68, z - .1, z + .27, M["concrete"], .012), b(xf + .85, xf + 1.15, dy - .68, dy + .68, z - .1, z + .14, M["concrete"], .012)]
        for s in (-1, 1): p += [rod((xf + .1, dy + s * .62, z + 1.28), (xf + .55, dy + s * .62, z + 1.28), .02, M["rubber"], 6), rod((xf + .55, dy + s * .62, z + 1.28), (xf + 1.12, dy + s * .62, z + .98), .02, M["rubber"], 6)] + [rod((xf + .1 + k * .145, dy + s * .62, z + max(.12, .40 - .13 * max(0, k - 2) / 1.8)), (xf + .1 + k * .145, dy + s * .62, z + 1.28 - max(0, k - 3) * .076), .010, M["rubber"], 4) for k in range(8)]
        p += [box((.12, .14, .26), (xf + .10, dr[1] + .32, z + 2.45), M["rubber"], .02), box((.13, .09, .16), (xf + .11, dr[1] + .32, z + 2.44), M["lampwarm"], .01), b(xf, xf + .02, dr[0] - .42, dr[0] - .20, z + 1.75, z + 1.95, M["team"])]
        # Roof of slates between low party walls, its eaves with gutters
        over = .32; k = (rz - e) / (xf - mx); fx, bx = xf + over, xb - over; zf = e - over * k * .75
        for s, x in ((1, fx), (-1, bx)):
            v = [(x, y0 + .13, zf), (x, y1 - .13, zf), (mx, y1 - .13, rz), (mx, y0 + .13, rz)]; t = .09; v += [(a, c, d - t) for a, c, d in v]
            p.append(mesh(v, [(0, 1, 2, 3) if s > 0 else (3, 2, 1, 0), (4, 5, 1, 0) if s > 0 else (0, 1, 5, 4), (7, 6, 5, 4) if s > 0 else (4, 5, 6, 7)], M["slate"]))
            p += [cyl(.075, w - .1, (x + s * .05, ym, zf - .06), M["lead"], "Y", 10), b(min(x - s * .06, x - s * .02), max(x - s * .06, x - s * .02), y0 + .1, y1 - .1, zf - .24, zf - .06, M["timber"])]
        p += [cyl(.10, w - .2, (mx, ym, rz + .01), M["lead"], "Y", 10)] + pipe_down(xf + .09, y1 - .16, z, zf - .1) + pipe_down(xb - .09, y0 + .2, z, zf - .1)
        q = [(xf + .02, e - .15), (mx, rz + .16), (xb - .02, e - .15)]
        for y in ([y0, y1] if i == 2 else [y0]): p.append(mesh([(a, y + d, c) for d in (-.13, .13) for a, c in q + [(xb - .02, e - .6), (xf + .02, e - .6)]], [(0, 1, 2, 3, 4), (9, 8, 7, 6, 5), (0, 5, 6, 1), (1, 6, 7, 2), (2, 7, 8, 3), (4, 9, 5, 0)], M[wall])); p += [slope(q[0], q[1], y), slope(q[1], q[2], y)]
        # A chimney on the wall between, and a dormer with its own small roof
        cy = y0 + .02 if i else y0 + .35; p += [b(mx - .75, mx + .25, cy - .32, cy + .32, rz - 1.3, rz + .95, M["brick" if wall != "brickdark" else "brickdark"]), b(mx - .82, mx + .32, cy - .39, cy + .39, rz + .95, rz + 1.07, M["concrete"], .02)] + [cyl(.11, .38, (mx - .55 + j * .30, cy, rz + 1.24), M["pot"], "Z", 12, 0, .085) for j in range(3)]
        dx, dz = xf - .95, e + .38; dw = .72; p += [b(mx + .9, dx, ym - dw, ym + dw, dz, dz + 1.22, M["lead"]), b(mx + .5, dx + .16, ym - dw - .12, ym + dw + .12, dz + 1.22, dz + 1.32, M["lead"], .015), b(dx - .02, dx + .015, ym - dw + .10, ym + dw - .10, dz + .22, dz + 1.10, M["winlit" if i % 2 else "win"])]
        for a, c, d, h in ((-dw + .06, -dw + .14, .16, 1.16), (dw - .14, dw - .06, .16, 1.16), (-.03, .03, .16, 1.16), (-dw + .06, dw - .06, .14, .22), (-dw + .06, dw - .06, 1.08, 1.16)): p.append(b(dx - .02, dx + .05, ym + a, ym + c, dz + d, dz + h, M["timber"]))
        if i == 1: p += [panel(mx, xf, rz, k, y1 - 1.35 + j * .02, -1) for j in (0,)]
        # The front garden: a low wall, a hedge, a bin; behind the house a yard with a shed and a tree
        p += [b(7.05, 7.27, y0 + .05 if i else y0 + .02, dy - .62, G, G + .62, M[wall if wall != "stucco" else "brick"]), b(7.05, 7.27, dy + .62, y1 - .02, G, G + .62, M[wall if wall != "stucco" else "brick"]), b(7.01, 7.31, dy + .58, y1 - .02, G + .62, G + .70, M["concrete"], .01), b(7.01, 7.31, y0 + .02, dy - .58, G + .62, G + .70, M["concrete"], .01), b(4.1, 6.9, dy + .95, y1 - .30, G, G + .05, M["turf"])]
        p += [leafage((6.62, dy + 1.25 + j * .36, G + .48), 60, .085, M["leaves"], .34, 1.15, .3) for j in range(7) if dy + 1.25 + j * .36 < y1 - .35] + [leafage((3.25, y0 + 2.15 + j * .42, G + .24), 40, .08, M["leaves2" if j % 2 else "leaves"], .27, .8, .2) for j in range(5)]
        bx, by = 3.45, y0 + 1.95 if i % 2 else y1 - .45; bx = 4.05; p += [box((.52, .50, .92), (bx, by, G + .52), M["bin"], .03, 1, (0, 0, 0), lambda v: (setattr(v, "x", v.x * (1.12 if v.z > 0 else .92)), setattr(v, "y", v.y * (1.12 if v.z > 0 else .92)))), box((.64, .60, .06), (bx, by, G + 1.01), M["bin"], .02, 1, (0, -.05, 0))]
        p += boards((-7.2, y1), (-4.35, y1)) if i < 2 else []
        p += [*boards((-7.0, y0 + .35), (-5.6, y0 + .35), 1.62), *boards((-5.6, y0 + .35), (-5.6, y0 + 1.75), 1.66), *boards((-7.0, y0 + 1.75), (-5.6, y0 + 1.75), 1.62), mesh([(-7.1, y0 + .25, G + 1.72), (-5.45, y0 + .25, G + 1.95), (-5.45, y0 + 1.85, G + 1.95), (-7.1, y0 + 1.85, G + 1.72), (-7.1, y0 + .25, G + 1.66), (-5.45, y0 + .25, G + 1.89), (-5.45, y0 + 1.85, G + 1.89), (-7.1, y0 + 1.85, G + 1.66)], [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], M["lead"])] if i != 1 else tree(-5.9, y0 + 2.4, G, 4.4, 1.25, "leaves2")
    p += boards((-7.25, -7.25), (-7.25, 7.25)) + boards((-7.25, 7.25), (-4.35, 7.25)) + boards((-7.25, -7.25), (-4.35, -7.25)) + tree(5.55, 4.35, G, 4.6, 1.35)
    return p, []
def boards(a, c, h=1.55): # a fence or wall of upright boards, each a little different
    a, c = Vector((*a, 0)), Vector((*c, 0)); d = c - a; n = round(d.length / .17); p = []; r = math.atan2(d.y, d.x)
    for i in range(n):
        q = a + d * (i + .5) / n; k = h + R.uniform(-.04, .04); p.append(box((d.length / n - .018, .03 + R.uniform(0, .012), k), (q.x, q.y, G + k / 2), M["wood" + str(R.randrange(3))], 0, 1, (0, 0, r)))
    m = (a + c) / 2; return p + [box((d.length, .055, .08), (m.x, m.y, G + k), M["wood0"], 0, 1, (0, 0, r)) for k in (.35, h - .3)]
def slope(a, c, y): # stone along the top of a party wall
    d = Vector((c[0] - a[0], 0, c[1] - a[1])); o = box((d.length + .05, .34, .07), ((a[0] + c[0]) / 2, y, (a[1] + c[1]) / 2 + .03), M["concrete"], .01); o.rotation_euler = (0, -math.atan2(d.z, d.x), 0); return o
def panel(mx, xf, rz, k, y, s): # solar cells on the garden side
    a = math.atan(k); c = mx - 1.75; o = box((2.5, 2.7, .06), (c, y, rz - (mx - c) * k + .12), M["solar"], 0); o.rotation_euler = (0, -a, 0); return o

def build(names, file): # joins, shades the corners, makes the simpler copies for the distance, and writes the file
    made = []
    for name in names:
        a, g = globals()[name](); made.append((name.rstrip("_"), join(a, name.rstrip("_") + "_lod0"), join(g, name.rstrip("_") + "_glass") if g else None))
    for n, o, g in made:
        for q in (o, g):
            if q: m = q.modifiers.new("t", "TRIANGULATE"); m.keep_custom_normals = True; bpy.context.view_layer.objects.active = q; bpy.ops.object.modifier_apply(modifier="t")
    sc = bpy.context.scene
    bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
    w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 2.0; sc.render.bake.target = "VERTEX_COLORS"
    for n, o, g in made:
        for q in bpy.data.objects: q.hide_render = q != o and not (q == plane and n not in IN_THE_AIR)
        at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
        for v in o.data.color_attributes["Color"].data: k = .55 + .45 * v.color[0]; v.color = (k, k, k, 1) # the game adds soft shade of its own
    bpy.data.objects.remove(plane)
    for n, o, g in made:
        q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q
        simpler(q, 0.35)
        print("MODEL", n, tris(o), tris(q), tris(g) if g else 0, "height %.1f" % max(v.co.z for v in o.data.vertices))
    export(file)
def simpler(o, ratio): # leaves become fewer and larger, solar cells stay whole; only the rest is thinned out
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; name = o.name
    kind = [0 if "leaves" not in m.name and "solar" not in m.name else 1 if "leaves" in m.name else 2 for m in o.data.materials]
    parts = [o]
    if any(kind[f.material_index] for f in o.data.polygons):
        for f in o.data.polygons: f.select = kind[f.material_index] > 0
        bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.separate(type="SELECTED"); bpy.ops.object.mode_set(mode="OBJECT"); parts = [o] + [q for q in bpy.context.selected_objects if q != o]
    bpy.context.view_layer.objects.active = o; m = o.modifiers.new("d", "DECIMATE"); m.ratio = ratio; bpy.ops.object.modifier_apply(modifier="d")
    for q in parts[1:]:
        import bmesh
        g = bmesh.new(); g.from_mesh(q.data); seen, away, dice = set(), [], random.Random(3)
        for v in list(g.verts):
            if v in seen or not v.link_faces: continue
            isle, todo = {v}, [v]
            while todo:
                for e in todo.pop().link_edges:
                    for w in e.verts:
                        if w not in isle: isle.add(w); todo.append(w)
            seen |= isle
            if kind[v.link_faces[0].material_index] == 1:
                if dice.random() < .6: away += isle
                else:
                    c = sum((w.co for w in isle), Vector()) / len(isle)
                    for w in isle: w.co = c + (w.co - c) * 1.6
        bmesh.ops.delete(g, geom=away, context="VERTS"); g.to_mesh(q.data); g.free()
    if len(parts) > 1:
        bpy.ops.object.select_all(action="DESELECT")
        for q in parts: q.select_set(True)
        bpy.context.view_layer.objects.active = o; bpy.ops.object.join()
    o.name = o.data.name = name
IN_THE_AIR = ("ship",)
if "library" not in argv: build(argv[2].split(",") if len(argv) > 2 else ["storage", "dome", "home_row"], (OUT if len(argv) <= 2 else PRE + "/") + "real.glb")
