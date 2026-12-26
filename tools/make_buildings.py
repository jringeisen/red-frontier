# Builds assets/models/buildings.glb and the menu pictures.
# Run: Blender -b --factory-startup -P tools/make_buildings.py -- <repo dir> <preview dir>
import bpy, math, random, sys, os
sys.argv = sys.argv[:sys.argv.index("--") + 2] + ["library"] + sys.argv[sys.argv.index("--") + 2:]
exec(compile(open(os.path.join(sys.argv[sys.argv.index("--") + 1], "tools/make_models.py")).read(), "make_models.py", "exec"))
PRE = args[2]
R = random.Random(4)
reset(); M = mats()
M.update(
    concrete=material("concrete", (0.36, 0.25, 0.19), 0.92),
    warm=material("warm", (1.0, 0.62, 0.28), 0.4, 0, 2.2),
    grow=material("grow", (0.95, 0.45, 0.85), 0.4, 0, 2.6),
    leaf=material("leaf", (0.10, 0.42, 0.06), 0.75),
    leaf2=material("leaf2", (0.26, 0.52, 0.09), 0.75),
    soil=material("soil", (0.05, 0.03, 0.02), 0.95),
    pane=material("pane", (0.55, 0.75, 0.85), 0.05),
    ice=material("ice", (0.50, 0.78, 1.0), 0.16, 0, 0.9),
    regolith=material("regolith", (0.36, 0.20, 0.115), 0.95, 0, 0.12),
    ore=material("ore", (0.12, 0.10, 0.10), 0.5, 0.5, 0.0),
    vein=material("vein", (0.75, 0.42, 0.16), 0.25, 1.0, 0.25),
    pipe=material("pipe", (0.55, 0.53, 0.50), 0.4, 0.4),
    stripe=material("stripe", (0.80, 0.42, 0.05), 0.5))

def pad(size, h=0.25, m="concrete"): # base slab with a skirt that hides uneven ground
    return [box((size - 1.0, size - 1.0, 2.2 + h), (0, 0, h / 2 - 1.1 + 0.0), M[m], 0.12, 2)]
def vault(r, length, loc, mat, axis="X", n=28, cut=0.0): # half cylinder
    bpy.ops.mesh.primitive_cylinder_add(vertices=n, radius=r, depth=length, location=(0, 0, 0), rotation=(0, math.pi / 2, 0) if axis == "X" else (math.pi / 2, 0, 0))
    o = bpy.context.object; bpy.ops.object.transform_apply(rotation=True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.bisect(plane_co=(0, 0, cut), plane_no=(0, 0, 1), clear_inner=True, use_fill=False); bpy.ops.object.mode_set(mode="OBJECT")
    o.location = loc; bpy.ops.object.transform_apply(location=True)
    return finish(o, mat)
def sphere(r, loc, mat, seg=32, cut=None, zs=1.0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=r, location=(0, 0, 0)); o = bpy.context.object; o.scale.z = zs
    bpy.ops.object.transform_apply(scale=True)
    if cut is not None:
        bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.bisect(plane_co=(0, 0, cut), plane_no=(0, 0, 1), clear_inner=True, use_fill=False); bpy.ops.object.mode_set(mode="OBJECT")
    o.location = loc; bpy.ops.object.transform_apply(location=True)
    return finish(o, mat)
def ring_rod(r, z, rad, mat, n=40, sx=1.0):
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=rad, major_segments=n, minor_segments=8, location=(0, 0, z)); return finish(bpy.context.object, mat)
def airlock(x, y, ang, z=0.25): # doorway module pointing outwards
    c, s = math.cos(ang), math.sin(ang); p = []
    def at(d, w, h): return (x + c * d - s * w, y + s * d + c * w, z + h)
    p.append(box((2.4, 2.2, 2.4), at(0, 0, 1.2), M["hull"], 0.35, 3, (0, 0, ang)))
    p.append(box((0.08, 1.2, 1.8), at(1.21, 0, 1.0), M["dark"], 0.03, 2, (0, 0, ang)))
    p.append(box((0.06, 0.5, 0.35), at(1.26, 0, 1.45), M["warm"], 0.02, 1, (0, 0, ang)))
    p.append(box((0.3, 2.0, 0.12), at(1.0, 0, 2.42), M["team"], 0.03, 1, (0, 0, ang)))
    p.append(cyl(0.09, 0.12, at(1.05, 0.8, 2.52), M["red"], "Z", 8))
    return p
def tank(r, h, loc, mat="hull"):
    x, y, z = loc
    return [cyl(r, h, (x, y, z + h / 2), M[mat], "Z", 28, r * 0.25), cyl(r * 1.015, 0.10, (x, y, z + h * 0.72), M["team"], "Z", 28), cyl(r * 1.02, 0.06, (x, y, z + h * 0.28), M["metal"], "Z", 28),
            rod((x + r * 1.05, y, z), (x + r * 1.05, y, z + h), 0.04, M["metal"], 6)]
def edge_lamps(size, z=0.25):
    e = size / 2 - 0.8
    return [q for sx in (1, -1) for sy in (1, -1) for q in (cyl(0.07, 0.7, (sx * e, sy * e, z + 0.35), M["dark"], "Z", 8), cyl(0.12, 0.14, (sx * e, sy * e, z + 0.75), M["warm"], "Z", 10))]

def hull_of_ship():
    p = []
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2; c, s = math.cos(a), math.sin(a)
        p += [rod((c * 1.9, s * 1.9, 2.6), (c * 4.1, s * 4.1, 0.35), 0.14, M["metal"], 10), rod((c * 1.7, s * 1.7, 1.5), (c * 3.4, s * 3.4, 0.95), 0.08, M["metal"], 8), cyl(0.62, 0.16, (c * 4.15, s * 4.15, 0.25), M["dark"], "Z", 20, 0.04)]
    p += [cyl(2.35, 1.5, (0, 0, 2.15), M["foil"], "Z", 8, 0.10), cyl(0.95, 0.9, (0, 0, 1.0), M["dark"], "Z", 24, 0, 0.5), cyl(2.15, 2.5, (0, 0, 4.15), M["hull"], "Z", 32, 0.16), cyl(2.17, 0.22, (0, 0, 3.25), M["team"], "Z", 32)]
    p += [cyl(2.12, 1.5, (0, 0, 6.12), M["hull"], "Z", 32, 0.05, 1.0), cyl(0.95, 0.35, (0, 0, 7.0), M["metal"], "Z", 24, 0.05), cyl(0.6, 0.15, (0, 0, 7.24), M["dark"], "Z", 20)]
    for i in range(6):
        a = i * math.pi / 3 + 0.26; c, s = math.cos(a), math.sin(a)
        p += [cyl(0.34, 0.12, (c * 2.12, s * 2.12, 4.6), M["dark"], "Z", 16), box((0.12, 0.52, 0.52), (c * 2.14, s * 2.14, 4.6), M["warm"], 0.12, 3, (0, 0, a))]
    p += [box((0.12, 1.15, 1.7), (2.12, 0, 4.0), M["dark"], 0.05), box((1.5, 1.3, 0.1), (2.9, 0, 3.05), M["metal"], 0.02), rod((3.55, 0.5, 3.0), (4.3, 0.5, 0.2), 0.05, M["metal"], 6), rod((3.55, -0.5, 3.0), (4.3, -0.5, 0.2), 0.05, M["metal"], 6)]
    for i in range(7): p.append(rod((3.6 + i * 0.1, -0.5, 2.7 - i * 0.38), (3.6 + i * 0.1, 0.5, 2.7 - i * 0.38), 0.035, M["metal"], 6))
    for s in (1, -1):
        p += [rod((0, s * 2.0, 4.9), (0, s * 3.0, 5.1), 0.06, M["metal"], 6), box((1.7, 2.9, 0.06), (0, s * 4.3, 5.1), M["solar"], 0, 1, (s * -0.12, 0, 0)), box((1.8, 3.0, 0.04), (0, s * 4.3, 5.07), M["metal"], 0, 1, (s * -0.12, 0, 0))]
        for k in range(1, 5): p.append(box((1.7, 0.03, 0.02), (0, s * (2.85 + k * 0.58), 5.14 - (0.0), ), M["metal"], 0, 1, (s * -0.12, 0, 0)))
    p += [rod((-0.6, 0.6, 7.0), (-0.6, 0.6, 8.9), 0.035, M["metal"], 6), cyl(0.07, 0.12, (-0.6, 0.6, 8.95), M["red"], "Z", 8), cyl(0.15, 0.2, (0.5, -0.4, 7.45), M["hull"], "Z", 24, 0, 0.62)]
    return p
def lander(l): return pad(12, 0.12, "concrete") + hull_of_ship() + edge_lamps(12, 0.12), []
def ship(l): return hull_of_ship(), [] # the same in flight, without its base
def flame(l): # below the engine, which is at the origin; points down
    return [cyl(0.06, 5.2, (0, 0, -2.6), M["fire"], "Z", 20, 0, 0.62), cyl(0.04, 3.2, (0, 0, -1.6), M["fire2"], "Z", 16, 0, 0.66), sphere(0.46, (0, 0, -0.1), M["fire2"], 16)], []

def solar(l):
    p = pad(8, 0.06)
    for y in (-2.35, 0, 2.35):
        for s in (-1.75, 1.75):
            p += [cyl(0.09, 1.2, (s, y, 0.6), M["metal"], "Z", 10), box((0.5, 0.5, 0.1), (s, y, 0.1), M["dark"], 0.02)]
        p += [rod((-3.3, y, 1.2), (3.3, y, 1.2), 0.07, M["metal"], 8)]
        rot = (0.42, 0, 0)
        p += [box((6.9, 1.95, 0.05), (0, y, 1.32), M["metal"], 0, 1, rot), box((6.75, 1.8, 0.05), (0, y, 1.352), M["solar"], 0, 1, rot)]
        for k in range(1, 8): p.append(box((0.035, 1.8, 0.02), (-3.375 + k * 0.844, y, 1.385), M["metal"], 0, 1, rot))
        for k in (-0.45, 0, 0.45): p.append(box((6.75, 0.025, 0.02), (0, y + k * math.cos(0.42), 1.385 + k * math.sin(0.42)), M["metal"], 0, 1, rot))
    p += [box((0.9, 0.6, 1.0), (3.1, 3.2, 0.55), M["hull"], 0.06), box((0.6, 0.04, 0.25), (3.1, 2.88, 0.75), M["warm"], 0.01), box((0.92, 0.62, 0.12), (3.1, 3.2, 1.06), M["team"], 0.02)]
    return p, []

def extractor(l):
    p = pad(8, 0.18)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2; c, s = math.cos(a), math.sin(a)
        p.append(rod((c * 2.5, s * 2.5, 0.2), (c * 0.55, s * 0.55, 6.2), 0.10, M["stripe"], 8))
        b = a + math.pi / 2; c2, s2 = math.cos(b), math.sin(b)
        for z0, z1 in ((0.9, 2.7), (2.7, 4.4)):
            f = lambda z: 2.5 - (z - 0.2) / 6.0 * 1.95
            p += [rod((c * f(z0), s * f(z0), z0), (c2 * f(z1), s2 * f(z1), z1), 0.05, M["metal"], 6), rod((c * f(z1), s * f(z1), z1), (c2 * f(z1), s2 * f(z1), z1), 0.05, M["metal"], 6)]
    p += [box((1.3, 1.3, 0.5), (0, 0, 6.3), M["hull"], 0.08), cyl(0.42, 1.0, (0, 0, 6.9), M["dark"], "Z", 20, 0.05), cyl(0.12, 0.14, (0, 0, 7.47), M["red"], "Z", 10), cyl(0.20, 5.4, (0, 0, 3.2), M["metal"], "Z", 16)]
    for k in range(9): p.append(cyl(0.46, 0.05, (0, 0, 0.7 + k * 0.42), M["metal"], "Z", 18))
    p += [cyl(1.0, 0.45, (0, 0, 0.35), M["dark"], "Z", 24, 0.05)] + tank(0.85, 2.4, (-2.6, 2.6, 0.18)) + tank(0.85, 2.4, (-2.6, 0.6, 0.18))
    p += [box((1.6, 1.3, 1.4), (2.6, -2.6, 0.85), M["hull"], 0.12), box((0.5, 0.05, 0.4), (2.6, -1.93, 1.1), M["warm"], 0.02), box((1.62, 1.32, 0.12), (2.6, -2.6, 1.4), M["team"], 0.02), rod((-1.8, 1.6, 0.6), (-0.8, 0.5, 0.45), 0.13, M["pipe"], 10), rod((1.9, -2.0, 0.5), (0.7, -0.7, 0.45), 0.08, M["pipe"], 8)]
    return p + edge_lamps(8, 0.18), []

def greenhouse(l):
    p = pad(12, 0.25); g = []
    for y in (-2.65, 2.65):
        p += [box((9.2, 4.7, 0.5), (-0.3, y, 0.45), M["hull"], 0.08)]
        for k in range(8): p.append(vault(2.3, 0.10, (-4.8 + k * 1.286, y, 0.65), M["hull"], n=36))
        p.append(rod((-4.8, y, 2.93), (4.2, y, 2.93), 0.07, M["hull"], 8))
        for a in (0.75, 2.39): p.append(rod((-4.8, y + math.cos(a) * 2.3, 0.65 + math.sin(a) * 2.3), (4.2, y + math.cos(a) * 2.3, 0.65 + math.sin(a) * 2.3), 0.05, M["hull"], 6))
        g.append(vault(2.24, 9.0, (-0.3, y, 0.65), M["pane"], n=36))
        for b in (-1.35, 0, 1.35):
            p.append(box((8.6, 0.95, 0.35), (-0.3, y + b, 0.85), M["soil"], 0.03))
            for k in range(26):
                x = -4.4 + k * 0.33; r = R.uniform(0.17, 0.33)
                bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r, location=(x, y + b + R.uniform(-0.25, 0.25), 1.05 + r * 0.6), rotation=(R.random() * 3, R.random() * 3, 0)); o = bpy.context.object; o.scale.z = 1.25
                p.append(finish(o, M["leaf"] if R.random() < 0.6 else M["leaf2"], 0, 2, False))
        for b in (-0.7, 0.7): p.append(box((8.4, 0.12, 0.06), (-0.3, y + b, 2.42), M["grow"], 0))
    p += [box((1.2, 10.0, 2.3), (4.85, 0, 1.3), M["hull"], 0.2, 3), box((1.22, 10.02, 0.16), (4.85, 0, 2.0), M["team"], 0.03)]
    for y in (-3.3, -1.7, 1.7, 3.3): p.append(box((0.06, 0.8, 0.45), (5.46, y, 1.45), M["warm"], 0.03))
    p += [box((0.08, 1.2, 1.7), (5.46, 0, 1.15), M["dark"], 0.03)] + tank(0.55, 1.6, (4.85, 4.2, 2.3)) + tank(0.55, 1.6, (4.85, 2.9, 2.3))
    return p, g

def refinery(l):
    p = pad(12, 0.25)
    p += [box((6.2, 5.0, 3.2), (-1.6, -1.8, 1.85), M["hull"], 0.18, 3), box((6.22, 5.02, 0.25), (-1.6, -1.8, 2.9), M["team"], 0.04), box((3.0, 3.0, 1.4), (-2.6, -1.8, 4.0), M["metal"], 0.1)]
    for k in range(5): p.append(box((0.5, 0.05, 0.6), (-4.0 + k * 1.2, -4.32, 1.9), M["warm"], 0.03))
    for i, (x, h) in enumerate(((3.2, 6.4), (4.6, 5.0))):
        p += [cyl(0.55, h, (x, -3.6, 0.25 + h / 2), M["metal"], "Z", 22, 0.1), cyl(0.62, 0.3, (x, -3.6, 0.25 + h * 0.9), M["dark"], "Z", 22), cyl(0.62, 0.2, (x, -3.6, 0.25 + h * 0.5), M["stripe"], "Z", 22), cyl(0.1, 0.15, (x, -3.6, h + 0.35), M["red"], "Z", 8)]
    p += [cyl(1.5, 2.6, (3.4, 0.2, 1.9), M["foil"], "Z", 28, 0.2), cyl(1.1, 0.7, (3.4, 0.2, 3.4), M["dark"], "Z", 24, 0.1), cyl(0.75, 0.1, (3.4, 0.2, 3.76), M["warm"], "Z", 20)]
    p += [box((3.4, 2.8, 0.25), (-3.0, 3.6, 2.55), M["dark"], 0.03, 1, (0, 0.0, 0))] # hopper
    def hop(c):
        if c.z < 0: c.x *= 0.35; c.y *= 0.35
    p += [box((3.2, 2.6, 1.6), (-3.0, 3.6, 1.8), M["stripe"], 0.03, 1, taper=hop), box((2.9, 2.3, 0.3), (-3.0, 3.6, 2.62), M["regolith"], 0.1)]
    for sx in (-1.4, 1.4):
        for sy in (-1.1, 1.1): p.append(rod((-3.0 + sx, 3.6 + sy, 0.25), (-3.0 + sx, 3.6 + sy, 2.5), 0.08, M["metal"], 6))
    p += [box((5.4, 0.9, 0.18), (0.2, 3.6, 1.55), M["dark"], 0.02, 1, (0, -0.28, 0)), rod((2.6, 3.6, 2.3), (3.2, 1.2, 2.6), 0.25, M["pipe"], 12), rod((3.4, -1.3, 1.2), (3.3, -3.2, 1.2), 0.18, M["pipe"], 10), rod((1.5, -0.8, 2.4), (2.2, -0.1, 2.4), 0.2, M["pipe"], 10)]
    for k in range(4): p.append(box((0.9, 0.45, 0.25), (3.6 + (k % 2) * 1.0, 4.4, 0.38 + (k // 2) * 0.26), M["vein"], 0.04))
    return p + edge_lamps(12), []

def storage(l):
    p = pad(8, 0.15)
    for i, (x, y, z, m) in enumerate(((-1.7, -1.75, 0, "hull"), (-1.7, 1.0, 0, "team"), (1.7, -1.75, 0, "hull"), (-1.7, -0.4, 2.1, "hull"), (1.7, 0.9, 0, "hull"))):
        c = (x, y, 0.15 + 1.0 + z)
        p.append(box((3.0, 2.3, 2.0), c, M[m], 0.07))
        for k in range(7): p.append(box((0.08, 2.36, 1.7), (x - 1.2 + k * 0.4, y, c[2]), M[m], 0.0, 1))
        for sx in (1, -1): p.append(box((0.10, 2.38, 2.08), (x + sx * 1.47, y, c[2]), M["dark"], 0.02, 1))
        p.append(box((0.05, 0.7, 0.35), (x + 1.53, y, c[2] + 0.35), M["warm" if i % 2 else "stripe"], 0.01))
    p += [box((6.4, 0.35, 0.35), (0, 2.9, 4.3), M["stripe"], 0.03)] + [rod((s * 3.0, 2.9, 0.1), (s * 3.0, 2.9, 4.3), 0.14, M["stripe"], 8) for s in (1, -1)]
    p += [box((0.7, 0.7, 0.4), (0.6, 2.9, 4.0), M["dark"], 0.04), rod((0.6, 2.9, 3.9), (0.6, 2.9, 2.7), 0.03, M["metal"], 5), box((1.1, 0.9, 0.8), (0.6, 2.9, 2.35), M["foil"], 0.05)]
    return p + edge_lamps(8, 0.15), []

def dome(l):
    p = pad(16, 0.3); g = []; r = 6.3; seg = 44
    p += [cyl(r + 0.35, 1.3, (0, 0, 0.95), M["hull"], "Z", seg, 0.1), cyl(r + 0.38, 0.22, (0, 0, 1.35), M["team"], "Z", seg)]
    for i in range(20):
        a = (i + 0.5) * math.pi / 10
        if min(abs((a - b + math.pi) % (2 * math.pi) - math.pi) for b in (0, math.pi)) < 0.25: continue
        p.append(box((0.08, 1.0, 0.45), ((r + 0.37) * math.cos(a), (r + 0.37) * math.sin(a), 0.85), M["warm"], 0.05, 2, (0, 0, a)))
    zs = 0.72; z0 = 1.6
    g.append(sphere(r - 0.05, (0, 0, z0), M["pane"], 48, 0.0, zs))
    for i in range(12): # ribs
        a = i * math.pi / 6; pts = [(math.cos(t) * r, math.sin(t) * r * zs) for t in [k * math.pi / 2 / 9 for k in range(9)]] + [(0.7, r * zs * 0.992)]
        for (x0, h0), (x1, h1) in zip(pts, pts[1:]): p.append(rod((x0 * math.cos(a), x0 * math.sin(a), z0 + h0), (x1 * math.cos(a), x1 * math.sin(a), z0 + h1), 0.075, M["hull"], 6))
    for t in (0.42, 0.85): p.append(ring_rod(math.cos(t) * r, z0 + math.sin(t) * r * zs, 0.06, M["hull"]))
    p += [cyl(0.8, 0.3, (0, 0, z0 + r * zs), M["hull"], "Z", 24, 0.05), cyl(0.12, 0.15, (0, 0, z0 + r * zs + 0.25), M["red"], "Z", 8), cyl(r - 0.1, 0.1, (0, 0, 1.56), M["concrete"], "Z", seg)]
    for i in range(6): # homes round a small garden
        a = i * math.pi / 3 + math.pi / 6; x, y = 4.0 * math.cos(a), 4.0 * math.sin(a); h = 1.5 + (i % 3) * 0.45
        p += [box((1.7, 2.1, h), (x, y, 1.6 + h / 2), M["hull"], 0.12, 2, (0, 0, a)), box((0.06, 1.3, 0.5), (x - 0.87 * math.cos(a), y - 0.87 * math.sin(a), 1.6 + h * 0.6), M["warm"], 0.03, 1, (0, 0, a)), box((1.3, 1.6, 0.08), (x, y, 1.64 + h), M["team"], 0.02, 1, (0, 0, a))]
    p.append(cyl(1.7, 0.25, (0, 0, 1.7), M["soil"], "Z", 24, 0.05))
    for i in range(14):
        a, d, rr = R.random() * 6.28, R.uniform(0, 1.3), R.uniform(0.3, 0.6)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=rr, location=(d * math.cos(a), d * math.sin(a), 1.9 + rr * R.uniform(0.6, 2.6))); p.append(finish(bpy.context.object, M["leaf"] if i % 2 else M["leaf2"], 0, 2, False))
    p.append(cyl(0.1, 2.2, (0, 0, 2.6), M["soil"], "Z", 8))
    p += airlock(r + 0.55, 0, 0, 0.3) + airlock(-r - 0.55, 0, math.pi, 0.3)
    return p + edge_lamps(16, 0.3), g

def shard(rad, h, loc, mat, tilt):
    bpy.ops.mesh.primitive_cone_add(vertices=R.choice((5, 6)), radius1=rad, radius2=rad * R.uniform(0.15, 0.45), depth=h, location=loc, rotation=(R.uniform(-tilt, tilt), R.uniform(-tilt, tilt), R.random() * 6.28))
    o = bpy.context.object
    for v in o.data.vertices: v.co += Vector((R.uniform(-1, 1), R.uniform(-1, 1), R.uniform(-1, 1))) * rad * 0.16
    return finish(o, mat, 0, 1, False)
def lump(rad, loc, mat, flat=0.7, sub=2, rough=0.35):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=rad, location=loc); o = bpy.context.object; off = Vector((R.random() * 50, 0, 0))
    for v in o.data.vertices:
        v.co *= 1 + rough * noise.noise(v.co * 1.6 / rad + off); v.co.z *= flat
    return finish(o, mat, 0, 1, sub > 2)
def scatter(n, r0, r1):
    for _ in range(n):
        a, d = R.random() * 6.28, r0 + (r1 - r0) * R.random() ** 0.8; yield d * math.cos(a), d * math.sin(a)
def dep_ice(l):
    p = [lump(4.4, (0, 0, -0.55), M["ice"], 0.20, 4, 0.45)]
    for x, y in scatter(26, 0.2, 4.0):
        h = R.uniform(0.7, 2.3) * (1.2 - math.hypot(x, y) / 5); p.append(shard(h * R.uniform(0.28, 0.42), h * 1.5, (x, y, h * 0.35), M["ice"], 0.45))
    return p, []
def dep_regolith(l):
    p = [lump(3.6, (0, 0, -0.1), M["regolith"], 0.42, 4, 0.35), lump(2.4, (2.6, 1.2, -0.1), M["regolith"], 0.40, 4, 0.35), lump(2.2, (-2.2, 2.0, -0.1), M["regolith"], 0.36, 4, 0.35)]
    for x, y in scatter(30, 2.0, 5.2): r = R.uniform(0.10, 0.32); p.append(lump(r, (x, y, r * 0.2), M["regolith"], 0.8, 1))
    return p, []
def dep_metals(l):
    p = []
    for x, y in scatter(22, 0.0, 4.2):
        r = R.uniform(0.45, 1.25) * (1.25 - math.hypot(x, y) / 6); p.append(lump(r, (x, y, r * 0.25), M["ore"], 0.85, 2, 0.6))
        for _ in range(3):
            d = Vector((R.gauss(0, 1), R.gauss(0, 1), abs(R.gauss(0.5, 0.8)))).normalized() * r * 0.82; p.append(shard(r * 0.20, r * 0.55, (x + d.x, y + d.y, r * 0.25 + d.z * 0.85), M["vein"], 1.4))
    return p, []
# An armful, as carried by one person: about half a metre
def load_ice(l): return [lump(0.20, (0, 0, 0.16), M["ice"], 0.8, 2, 0.5)] + [shard(0.09, 0.34, (x, y, 0.24), M["ice"], 0.7) for x, y in ((0.07, 0.08), (-0.08, 0.02), (0.02, -0.12))], []
def load_regolith(l): return [lump(0.27, (0, 0, 0.17), M["regolith"], 0.72, 2, 0.45), lump(0.13, (0.10, 0.16, 0.26), M["regolith"], 0.8, 1, 0.4)], []
def load_metals(l): return [lump(0.26, (0, 0, 0.19), M["ore"], 0.85, 2, 0.6)] + [shard(0.06, 0.17, (x, y, z), M["vein"], 1.2) for x, y, z in ((0.15, 0.12, 0.28), (-0.12, 0.16, 0.24), (0.02, -0.2, 0.28), (-0.05, 0.02, 0.38))], []
def pipe(l): # 2 m of pipe along X
    p = [cyl(0.17, 2.02, (0, 0.24, 0.34), M["pipe"], "X", 12), cyl(0.12, 2.02, (0, -0.22, 0.30), M["foil"], "X", 10), box((0.16, 1.0, 0.24), (0, 0, 0.08), M["dark"], 0.02), cyl(0.21, 0.12, (0.0, 0.24, 0.34), M["metal"], "X", 12)]
    return p, []

def battery(l):
    p = pad(8, 0.15)
    for x in (-2.0, 0, 2.0):
        for y in (-1.7, 1.3):
            p += [box((1.5, 2.5, 1.9), (x, y, 1.15), M["hull"], 0.08), box((1.52, 2.52, 0.14), (x, y, 1.75), M["team"], 0.02, 1), box((1.1, 1.9, 0.12), (x, y, 2.14), M["dark"], 0.03)]
            for k in range(6): p.append(box((1.54, 0.05, 0.9), (x, y - 1.0 + k * 0.4, 1.0), M["dark"], 0, 1))
            for k in range(3): p.append(box((0.05, 0.14, 0.34), (x + 0.76, y - 0.5 + k * 0.5, 1.25), M["charge"], 0.01, 1))
        p.append(rod((x, -0.4, 2.0), (x, 0.0, 2.0), 0.12, M["foil"], 10))
    p += [rod((-2.6, 2.95, 0.55), (2.6, 2.95, 0.55), 0.14, M["foil"], 10), box((1.0, 0.6, 1.3), (3.0, 3.0, 0.8), M["stripe"], 0.05)]
    return p + edge_lamps(8, 0.15), []

def garage(l):
    p = pad(12, 0.25)
    p += [vault(4.3, 7.6, (-1.0, 0, 0.6), M["hull"], n=40), box((7.7, 8.7, 0.7), (-1.0, 0, 0.55), M["hull"], 0.1)]
    for k in range(5): p.append(vault(4.42, 0.22, (-4.6 + k * 1.8, 0, 0.6), M["team"] if k == 4 else M["metal"], n=40))
    p += [cyl(4.25, 0.12, (-4.75, 0, 0.6), M["hull"], "X", 40), box((0.16, 5.6, 3.4), (2.72, 0, 1.95), M["dark"], 0.04)]
    face = vault(4.28, 0.10, (2.70, 0, 0.6), M["hull"], n=40); bpy.context.view_layer.objects.active = face; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.edge_face_add(); bpy.ops.object.mode_set(mode="OBJECT"); p.append(face)
    for k in range(6): p.append(box((0.10, 5.4, 0.42), (2.84, 0, 0.55 + k * 0.52), M["metal"], 0.03, 1))
    for y in (-2.95, 2.95): p.append(box((0.35, 0.25, 3.7), (2.85, y, 2.0), M["stripe"], 0.03, 1))
    p += [box((0.12, 3.4, 0.22), (2.9, 0, 4.0), M["warm"], 0.03), box((2.6, 5.2, 0.05), (4.1, 0, 0.27), M["dark"], 0)]
    for y in (-2.2, 2.2): p.append(box((2.5, 0.14, 0.06), (4.1, y, 0.30), M["stripe"], 0))
    p += [cyl(0.5, 0.9, (-2.2, 0, 5.2), M["metal"], "Z", 18, 0.05), cyl(0.5, 0.9, (-0.4, 0, 5.2), M["metal"], "Z", 18, 0.05), cyl(0.1, 0.14, (1.8, 0, 5.05), M["red"], "Z", 8)]
    for i in range(3): p.append(cyl(0.62, 0.5, (4.6, -4.4 + 0.0, 0.5 + i * 0.5), M["tyre"], "Z", 20, 0.05))
    p += [box((1.3, 0.9, 0.9), (3.2, 4.6, 0.7), M["foil"], 0.05), box((0.9, 0.9, 0.6), (4.6, 4.6, 0.55), M["stripe"], 0.05)]
    return p + edge_lamps(12), []

def lab(l):
    p = pad(12, 0.25); g = []
    p += [cyl(3.6, 2.6, (-0.9, 0, 1.55), M["hull"], "Z", 8, 0.12), cyl(3.64, 0.25, (-0.9, 0, 2.35), M["team"], "Z", 8), cyl(2.7, 0.35, (-0.9, 0, 3.0), M["metal"], "Z", 24, 0.05)]
    for i in range(8):
        a = i * math.pi / 4 + math.pi / 8; ap = 3.6 * math.cos(math.pi / 8)
        p.append(box((0.08, 1.7, 0.6), (-0.9 + math.cos(a) * ap, math.sin(a) * ap, 1.55), M["screen"], 0.03, 1, (0, 0, a)))
    g.append(sphere(2.3, (-0.9, 0, 3.15), M["pane"], 40, 0.0, 0.8))
    for i in range(6):
        a = i * math.pi / 3; q = [(math.cos(t) * 2.34, math.sin(t) * 2.34 * 0.8) for t in [k * math.pi / 2 / 6 for k in range(7)]]
        for (x0, h0), (x1, h1) in zip(q, q[1:]): p.append(rod((-0.9 + x0 * math.cos(a), x0 * math.sin(a), 3.15 + h0), (-0.9 + x1 * math.cos(a), x1 * math.sin(a), 3.15 + h1), 0.05, M["hull"], 6))
    p += [cyl(0.55, 0.5, (-0.9, 0, 3.4), M["dark"], "Z", 16, 0.04), cyl(0.32, 1.0, (-0.9, 0, 4.0), M["screen"], "Z", 16, 0.05)] # glowing core
    p += [cyl(0.22, 2.6, (3.9, 3.6, 1.55), M["metal"], "Z", 14), cyl(0.18, 0.75, (3.9, 3.6, 3.2), M["hull"], "Z", 36, 0, 1.7), rod((3.9, 3.6, 3.3), (3.9, 3.6, 4.5), 0.04, M["metal"], 6), cyl(0.09, 0.14, (3.9, 3.6, 4.5), M["red"], "Z", 8)]
    p += [box((2.2, 3.4, 1.7), (3.8, -2.8, 1.1), M["hull"], 0.2, 3), box((2.22, 3.42, 0.14), (3.8, -2.8, 1.6), M["team"], 0.02), box((0.06, 1.5, 0.5), (4.92, -2.8, 1.25), M["warm"], 0.03), rod((2.3, -1.6, 1.3), (2.9, -2.0, 1.3), 0.6, M["hull"], 18)]
    return p + tank(0.5, 1.7, (-4.4, 4.3, 0.25)) + tank(0.5, 1.7, (-4.4, -4.3, 0.25), "foil") + edge_lamps(12), g

def pad_(l):
    p = pad(16, 0.3)
    p += [cyl(6.4, 0.22, (0, 0, 0.38), M["dark"], "Z", 48, 0.04), cyl(5.6, 0.02, (0, 0, 0.50), M["stripe"], "Z", 48), cyl(5.25, 0.024, (0, 0, 0.502), M["dark"], "Z", 48)]
    p += [box((0.55, 3.6, 0.02), (x, 0, 0.522), M["cloth2"], 0) for x in (-1.2, 1.2)] + [box((2.4, 0.55, 0.02), (0, 0, 0.523), M["cloth2"], 0)]
    for i in range(16):
        a = i * math.pi / 8; p.append(cyl(0.13, 0.14, (6.05 * math.cos(a), 6.05 * math.sin(a), 0.55), M["warm"] if i % 2 else M["red"], "Z", 10))
    for sx, sy in ((1, 1), (-1, -1)):
        x, y = sx * 6.6, sy * 6.6
        p += [rod((x - 0.35, y - 0.35, 0.3), (x, y, 6.0), 0.06, M["metal"], 6), rod((x + 0.35, y - 0.35, 0.3), (x, y, 6.0), 0.06, M["metal"], 6), rod((x, y + 0.4, 0.3), (x, y, 6.0), 0.06, M["metal"], 6), box((0.9, 0.5, 0.3), (x, y, 6.0), M["dark"], 0.03), box((0.7, 0.52, 0.18), (x, y, 5.96), M["lamp"], 0.02)]
    p += [box((2.4, 1.7, 2.0), (6.1, -6.2, 1.3), M["hull"], 0.15, 3), box((2.42, 1.72, 0.16), (6.1, -6.2, 1.9), M["team"], 0.02), box((1.6, 0.06, 0.5), (6.1, -5.34, 1.5), M["warm"], 0.02)]
    return p + tank(0.75, 2.6, (-6.4, 6.3, 0.3)) + tank(0.75, 2.6, (-4.6, 6.6, 0.3), "foil"), []
pad_.__name__ = "pad"

def atmosphere(l):
    p = pad(16, 0.3)
    p += [cyl(5.0, 1.6, (0, 0, 1.1), M["hull"], "Z", 40, 0.12), cyl(5.05, 0.25, (0, 0, 1.55), M["team"], "Z", 40)]
    for i in range(4):
        a = i * math.pi / 2 + math.pi / 4; x, y = 2.55 * math.cos(a), 2.55 * math.sin(a)
        p += [cyl(1.75, 4.6, (x, y, 4.0), M["hull"], "Z", 32, 0.05, 1.15), cyl(1.15, 1.6, (x, y, 7.1), M["hull"], "Z", 32, 0.05, 1.5), cyl(1.32, 0.10, (x, y, 7.88), M["dark"], "Z", 28), cyl(1.0, 0.12, (x, y, 7.95), M["charge"], "Z", 24), cyl(1.24, 0.3, (x, y, 6.2), M["stripe"], "Z", 32)]
        for k in range(4): p.append(box((0.06, 0.5, 0.5), (x + 1.55 * math.cos(a) , y + 1.55 * math.sin(a), 2.6 + k * 0.85), M["warm"], 0.03, 1, (0, 0, a)))
        b = i * math.pi / 2; p += [rod((5.0 * math.cos(b), 5.0 * math.sin(b), 1.0), (7.0 * math.cos(b), 7.0 * math.sin(b), 0.8), 0.35, M["pipe"], 14)]
        p += tank(0.8, 3.0, (6.3 * math.cos(a) , 6.3 * math.sin(a), 0.3), "foil" if i % 2 else "hull")
    p += [cyl(0.7, 8.2, (0, 0, 5.2), M["metal"], "Z", 20, 0.05), cyl(0.12, 0.2, (0, 0, 9.4), M["red"], "Z", 8)]
    return p + edge_lamps(16, 0.3), []

def key_site(l): # a radio mast with banners in the colour of whoever holds the place
    p = [cyl(1.75, 2.3, (0, 0, -0.85), M["concrete"], "Z", 8, 0.08), cyl(1.35, 0.35, (0, 0, 0.42), M["dark"], "Z", 8, 0.06), cyl(1.38, 0.10, (0, 0, 0.50), M["team"], "Z", 8)]
    for i in range(3):
        a = i * 2 * math.pi / 3; b = a + 2 * math.pi / 3; c, s, c2, s2 = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
        p.append(rod((c * 0.8, s * 0.8, 0.5), (c * 0.16, s * 0.16, 10.2), 0.065, M["metal"], 8))
        for k in range(7):
            r0 = 0.8 - 0.64 * k / 7; r1 = 0.8 - 0.64 * (k + 1) / 7; z0 = 0.5 + 9.7 * k / 7; z1 = 0.5 + 9.7 * (k + 1) / 7
            p += [rod((c * r0, s * r0, z0), (c2 * r1, s2 * r1, z1), 0.03, M["metal"], 6), rod((c * r1, s * r1, z1), (c2 * r1, s2 * r1, z1), 0.03, M["metal"], 6)]
        d = a + math.pi / 3; e, f = math.cos(d), math.sin(d)
        p += [rod((e * 0.1, f * 0.1, 9.2), (e * 2.0, f * 2.0, 9.2), 0.045, M["metal"], 6), box((1.55, 0.05, 3.4), (e * 1.15, f * 1.15, 7.4), M["team"], 0.02, 1, (0, 0, d)), box((1.55, 0.07, 0.14), (e * 1.15, f * 1.15, 5.72), M["hull"], 0.02, 1, (0, 0, d))]
        p += [box((0.55, 0.55, 0.7), (e * 1.25, f * 1.25, 0.65), M["hull"], 0.06, 2, (0, 0, d)), box((0.05, 0.3, 0.2), (e * 1.54, f * 1.54, 0.75), M["screen"], 0.01, 1, (0, 0, d))]
    p += [cyl(0.42, 0.10, (0, 0, 10.25), M["dark"], "Z", 16), cyl(0.05, 1.5, (0, 0, 11.0), M["metal"], "Z", 8), cyl(0.26, 0.34, (0, 0, 10.5), M["warm"], "Z", 16, 0.05)]
    return p, []

M.update(charge=material("charge", (0.15, 1.0, 0.45), 0.4, 0, 2.4), screen=material("screen", (0.25, 0.70, 1.0), 0.35, 0, 2.2), cloth2=material("cloth2", (0.75, 0.73, 0.70), 0.7))
def reactor(l): # a containment dome between two rows of cooling fins
    p = pad(12, 0.3)
    p += [cyl(2.9, 2.6, (-0.6, 0, 1.6), M["hull"], "Z", 40, 0.08), sphere(2.9, (-0.6, 0, 2.9), M["hull"], 40, 0.0, 0.8), cyl(2.95, 0.28, (-0.6, 0, 2.55), M["team"], "Z", 40), cyl(2.97, 0.16, (-0.6, 0, 1.2), M["charge"], "Z", 40), cyl(3.3, 0.35, (-0.6, 0, 0.45), M["stripe"], "Z", 40, 0.04)]
    p += [cyl(0.35, 0.5, (-0.6, 0, 5.35), M["dark"], "Z", 16, 0.04), cyl(0.13, 0.16, (-0.6, 0, 5.66), M["red"], "Z", 10)]
    for s in (1, -1):
        for k in range(8): p.append(box((0.12, 1.3, 2.7), (-4.3 + k * 1.05, s * 4.4, 1.75), M["metal"] if k % 2 else M["cloth2"], 0.03, 1))
        p += [box((8.0, 0.22, 0.22), (-0.6, s * 4.4, 0.55), M["dark"], 0.03), cyl(0.2, 8.0, (-0.6, s * 4.4, 3.2), M["foil"], "X", 14)]
        p += [rod((-0.6, s * 2.6, 1.9), (-0.6, s * 4.3, 1.9), 0.22, M["foil"], 12)]
    p += [box((2.0, 3.0, 1.9), (4.0, 0, 1.2), M["hull"], 0.18, 3), box((2.02, 3.02, 0.16), (4.0, 0, 1.75), M["team"], 0.02), rod((2.2, 0, 1.5), (3.1, 0, 1.5), 0.45, M["pipe"], 16)] + [box((0.06, 0.6, 0.4), (5.02, y, 1.3), M["warm"], 0.02) for y in (-0.8, 0.0, 0.8)]
    return p + edge_lamps(12, 0.3), []
def meteor(l): # flies towards -X, its fire behind it
    M["fire"] = material("fire", (1.0, 0.42, 0.10), 0.5, 0, 9.0); M["fire2"] = material("fire2", (1.0, 0.72, 0.35), 0.5, 0, 14.0)
    p = [lump(0.75, (0, 0, 0), M["ore"], 0.9, 2, 0.5), sphere(0.72, (0.18, 0, 0), M["fire2"], 20), cyl(0.7, 5.0, (2.7, 0, 0), M["fire2"], "X", 16, 0, 0.05)]
    for k in range(7):
        a = k * 2 * math.pi / 7; y, z = 0.35 * math.cos(a), 0.35 * math.sin(a); p.append(rod((0.2, y * 1.6, z * 1.6), (6.0 + 2.5 * R.random(), y * 0.5, z * 0.5), 0.13, M["fire"], 6))
    return p, []
def flash(l): return [sphere(1.0, (0, 0, 0), M["fire2"], 24)], []
def lamp_post(l): return [cyl(0.16, 0.5, (0, 0, 0.0), M["concrete"], "Z", 8), rod((0, 0, 0), (0, 0, 3.4), 0.055, M["dark"], 8), rod((0, 0, 3.35), (0, 0.75, 3.55), 0.045, M["dark"], 6), box((0.22, 0.6, 0.09), (0, 0.85, 3.53), M["hull"], 0.02), box((0.16, 0.5, 0.05), (0, 0.85, 3.47), M["warm"], 0.0)], []
def antenna(l): # the colony is here to stay
    p = [cyl(0.55, 1.2, (0, 0, 0.0), M["concrete"], "Z", 8, 0.05)]
    for i in range(3):
        a = i * 2 * math.pi / 3; b = a + 2 * math.pi / 3
        p.append(rod((0.42 * math.cos(a), 0.42 * math.sin(a), 0.5), (0.10 * math.cos(a), 0.10 * math.sin(a), 13.0), 0.05, M["metal"], 6))
        for k in range(9):
            r0, r1 = 0.42 - 0.32 * k / 9, 0.42 - 0.32 * (k + 1) / 9; z0, z1 = 0.5 + 12.5 * k / 9, 0.5 + 12.5 * (k + 1) / 9
            p.append(rod((r0 * math.cos(a), r0 * math.sin(a), z0), (r1 * math.cos(b), r1 * math.sin(b), z1), 0.025, M["metal"], 6))
    for z, a in ((8.2, 0.4), (10.4, 2.6)):
        c, s = math.cos(a), math.sin(a); p += [cyl(0.95, 0.35, (c * 0.75, s * 0.75, z), M["hull"], "Z", 24, 0.02, 0.25), rod((0, 0, z), (c * 0.75, s * 0.75, z), 0.05, M["metal"], 6)]
    p += [box((1.9, 0.05, 1.15), (1.1, 0, 12.2), M["team"], 0.02, 1), cyl(0.05, 1.8, (0, 0, 13.8), M["metal"], "Z", 8), cyl(0.14, 0.2, (0, 0, 14.7), M["red"], "Z", 10)]
    return p, []
def shrub(l):
    p = [lump(0.34, (0, 0, 0.18), M["leaf"], 0.8, 2, 0.5), lump(0.26, (0.36, 0.12, 0.12), M["leaf2"], 0.8, 2, 0.5), lump(0.22, (-0.22, 0.30, 0.10), M["leaf2"], 0.7, 2, 0.5), lump(0.19, (-0.12, -0.36, 0.08), M["leaf"], 0.7, 2, 0.5)]
    return p, []
names = [lander, solar, extractor, greenhouse, refinery, storage, dome, dep_ice, dep_regolith, dep_metals, pipe, battery, garage, lab, pad_, atmosphere, load_ice, load_regolith, load_metals, key_site, reactor, meteor, flash, lamp_post, antenna, shrub, ship, flame]
made = []
for f in names:
    a, g = f(0)
    o = join(a, f.__name__ + "_lod0"); made.append((f.__name__, o, join(g, f.__name__ + "_glass") if g else None))
for n, o, g in made:
    for q in (o, g):
        if q:
            m = q.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = q; bpy.ops.object.modifier_apply(modifier="t")
sc = bpy.context.scene
# Shade in the corners. Glass must not darken what is under it.
for n, o, g in made:
    if g: g.hide_render = True
bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 2.5; sc.render.bake.target = "VERTEX_COLORS"
for n, o, g in made:
    for q in bpy.data.objects: q.hide_render = q not in (o, plane)
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
bpy.data.objects.remove(plane)
lods = []
for n, o, g in made: # a simpler copy for the distance
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.3; bpy.ops.object.modifier_apply(modifier="d"); lods.append(q)
    print("MODEL", n, tris(o), tris(q), tris(g) if g else 0)
export(OUT + "buildings.glb")
# Menu pictures
for q in lods: bpy.data.objects.remove(q)
M["team"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.125, 0.42, 1)
b = next(n for n in M["pane"].node_tree.nodes if n.type == "BSDF_PRINCIPLED"); b.inputs["Transmission Weight"].default_value = 0.0; b.inputs["Alpha"].default_value = 0.18
bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
w.use_nodes = True
bg = next((n for n in w.node_tree.nodes if n.type == "BACKGROUND"), None)
if bg: bg.inputs[0].default_value = (0.5, 0.42, 0.38, 1); bg.inputs[1].default_value = 0.8
next(n for n in M['ice'].node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Emission Strength'].default_value = 0.12
sc.render.film_transparent = True; sc.cycles.samples = 48; sc.view_settings.view_transform = "Standard"
sc.render.resolution_x = sc.render.resolution_y = 192; sc.render.image_settings.color_mode = "RGBA"
bpy.ops.object.camera_add(); cam = bpy.context.object; cam.data.type = "ORTHO"; sc.camera = cam
bpy.ops.mesh.primitive_plane_add(size=200); hold = bpy.context.object; hold.name = 'hold'; hold.is_holdout = True # hides foundations below the ground
size = dict(lander=15, solar=10.8, extractor=12, greenhouse=16, refinery=16, storage=11.4, dome=22.5, dep_ice=11, dep_regolith=11, dep_metals=11, pipe=3, battery=11, garage=16.5, lab=16, pad=22.5, atmosphere=22.5, reactor=16.5)
for n, o, g in made:
    if n not in size: continue
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = q not in (o, g, hold)
    cam.data.ortho_scale = size[n]; t = Vector((0, 0, 3.5 if n == "lander" else 2.8 if n == "extractor" else 1.6 if not n.startswith("dep") and n != "pipe" else 0.3))
    cam.location = t + Vector((22, -26, 24)); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = f"{PRE}/icon_{n}.png"; bpy.ops.render.render(write_still=True)

# One sheet of 192 px cells, five to a row: the models, then drawn symbols
import numpy as np
C = 192; sheet = np.zeros((C * 7, 1024, 4), np.float32)
def put(k, a): sheet[(k // 5) * C:(k // 5 + 1) * C, (k % 5) * C:(k % 5 + 1) * C] = a
for k, n in enumerate(["lander", "solar", "extractor", "greenhouse", "refinery", "storage", "dome", "dep_ice", "dep_regolith", "dep_metals", None, None, None, None, "battery", "garage", "lab", "pad", "atmosphere"] + [None] * 11 + ["reactor"]):
    if not n: continue
    im = bpy.data.images.load(f"{PRE}/icon_{n}.png"); a = np.array(im.pixels[:], np.float32).reshape(C, C, 4)[::-1]; put(k, a)
q = 4; yy, xx = np.mgrid[0:C * q, 0:C * q].astype(np.float32); xx = (xx + 0.5) / (C * q); yy = (yy + 0.5) / (C * q)
def poly(pts):
    ins = np.zeros_like(xx, bool)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        if y0 != y1: ins ^= ((y0 > yy) != (y1 > yy)) & (xx < (x1 - x0) * (yy - y0) / (y1 - y0) + x0)
    return ins
disc = lambda x, y, r: (xx - x) ** 2 + (yy - y) ** 2 < r * r
def sym(k, mask, rgb):
    a = mask.reshape(C, q, C, q).mean((1, 3)).astype(np.float32); put(k, np.dstack([np.full((C, C, 3), rgb, np.float32), a]))
sym(10, poly([(0.60, 0.06), (0.22, 0.56), (0.46, 0.56), (0.38, 0.94), (0.78, 0.40), (0.53, 0.40)]), (1.0, 0.82, 0.30))
sym(11, (disc(0.42, 0.46, 0.33) & ~disc(0.42, 0.46, 0.20)) | disc(0.80, 0.78, 0.14), (0.52, 0.86, 1.0))
sym(12, disc(0.5, 0.30, 0.19) | (((xx - 0.5) / 0.36) ** 2 + ((yy - 0.92) / 0.38) ** 2 < 1) & (yy < 0.92), (0.96, 0.92, 0.88))
sym(13, poly([(0.10, 0.30), (0.60, 0.30), (0.76, 0.46), (0.92, 0.50), (0.92, 0.68), (0.10, 0.68)]) & ~disc(0.28, 0.72, 0.16) & ~disc(0.72, 0.72, 0.16) | disc(0.28, 0.72, 0.12) | disc(0.72, 0.72, 0.12), (0.96, 0.92, 0.88))
ell = lambda x, y, a, b: ((xx - x) / a) ** 2 + ((yy - y) / b) ** 2 < 1
sym(19, (ell(0.36, 0.40, 0.20, 0.30) & ~disc(0.60, 0.22, 0.10)) | ell(0.66, 0.52, 0.17, 0.26) | poly([(0.47, 0.50), (0.55, 0.50), (0.55, 0.94), (0.47, 0.94)]), (0.62, 0.90, 0.38)) # leaves: food
ray = np.zeros_like(xx, bool)
for i in range(8):
    a = i * math.pi / 4; u = (xx - 0.5) * math.cos(a) + (yy - 0.5) * math.sin(a); v = -(xx - 0.5) * math.sin(a) + (yy - 0.5) * math.cos(a); ray |= (u > 0.29) & (u < 0.44) & (abs(v) < 0.045)
sym(20, disc(0.5, 0.5, 0.22) | ray, (1.0, 0.84, 0.42))
sym(21, disc(0.46, 0.5, 0.36) & ~disc(0.62, 0.40, 0.31), (0.72, 0.82, 1.0))
def gust(y, x1, r): # a line that curls up at its end
    d = np.hypot(xx - x1, yy - (y - r)); return ((abs(yy - y) < 0.04) & (xx > 0.08) & (xx < x1)) | ((abs(d - r) < 0.04) & ((xx > x1) | (yy < y - r)))
sym(22, gust(0.44, 0.60, 0.14) | gust(0.62, 0.76, 0.12) | ((abs(yy - 0.80) < 0.04) & (xx > 0.08) & (xx < 0.62)), (1.0, 0.66, 0.38))
sym(23, poly([(0.24, 0.46), (0.76, 0.46), (0.76, 0.90), (0.24, 0.90)]) | (disc(0.5, 0.44, 0.23) & ~disc(0.5, 0.44, 0.145) & (yy < 0.47)), (0.80, 0.73, 0.68))
sym(24, (poly([(0.41, 0.10), (0.59, 0.10), (0.59, 0.42), (0.88, 0.88), (0.12, 0.88), (0.41, 0.42)])), (0.45, 0.86, 1.0)) # flask: research
sym(25, poly([(0.5, 0.05), (0.62, 0.36), (0.95, 0.38), (0.69, 0.58), (0.78, 0.90), (0.5, 0.72), (0.22, 0.90), (0.31, 0.58), (0.05, 0.38), (0.38, 0.36)]), (1.0, 0.84, 0.42)) # star: age
sym(26, disc(0.5, 0.40, 0.29) & ~(ell(0.5, 0.41, 0.21, 0.15)) | poly([(0.22, 0.72), (0.78, 0.72), (0.88, 0.95), (0.12, 0.95)]), (0.96, 0.92, 0.88)) # helmet: crew
sym(27, poly([(0.20, 0.05), (0.29, 0.05), (0.29, 0.95), (0.20, 0.95)]) | poly([(0.29, 0.10), (0.88, 0.10), (0.72, 0.31), (0.88, 0.52), (0.29, 0.52)]), (0.96, 0.92, 0.88)) # flag: key site
sym(28, (disc(0.5, 0.5, 0.36) & ~ell(0.38, 0.42, 0.13, 0.17) & ~ell(0.62, 0.62, 0.15, 0.10)) | (disc(0.5, 0.5, 0.46) & ~disc(0.5, 0.5, 0.415)), (0.52, 0.86, 0.62)) # planet with air: terraforming
sym(29, poly([(0.26, 0.08), (0.74, 0.08), (0.70, 0.46), (0.56, 0.60), (0.56, 0.76), (0.72, 0.80), (0.72, 0.92), (0.28, 0.92), (0.28, 0.80), (0.44, 0.76), (0.44, 0.60), (0.30, 0.46)]) | ((ell(0.25, 0.27, 0.17, 0.16) & ~ell(0.25, 0.27, 0.10, 0.09) & (xx < 0.30)) | (ell(0.75, 0.27, 0.17, 0.16) & ~ell(0.75, 0.27, 0.10, 0.09) & (xx > 0.70))), (1.0, 0.84, 0.42)) # cup: winner
sym(31, disc(0.32, 0.68, 0.21) | poly([(0.17, 0.53), (0.62, 0.06), (0.52, 0.34), (0.94, 0.10), (0.62, 0.48), (0.90, 0.44), (0.47, 0.83)]), (1.0, 0.60, 0.30)) # falling star: meteor
out = bpy.data.images.new("icons", 1024, C * 7, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = os.path.join(args[0], "assets/ui/icons.png"); out.file_format = "PNG"; out.save()
