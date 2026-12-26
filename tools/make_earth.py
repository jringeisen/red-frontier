# Builds assets/models/earth.glb: what is seen on Earth before the flight, and the rocket.
# Run: Blender -b --factory-startup -P tools/make_earth.py -- <repo dir>
import bpy, math, random, sys, os
sys.argv = sys.argv[:sys.argv.index("--") + 2] + ["library"]
exec(compile(open(os.path.join(sys.argv[sys.argv.index("--") + 1], "tools/make_models.py")).read(), "make_models.py", "exec"))
R = random.Random(11)
reset(); M = mats()
M.update(
    white=material("white", (0.80, 0.80, 0.78), 0.4), black=material("black", (0.03, 0.03, 0.035), 0.5),
    wall1=material("wall1", (0.20, 0.19, 0.19), 0.8), wall2=material("wall2", (0.27, 0.23, 0.19), 0.85), wall3=material("wall3", (0.13, 0.15, 0.18), 0.5),
    window=material("window", (1.0, 0.70, 0.36), 0.4, 0, 1.0), cool=material("cool", (0.60, 0.80, 1.0), 0.4, 0, 0.9), off=material("off", (0.05, 0.06, 0.08), 0.2),
    rust=material("rust", (0.30, 0.12, 0.05), 0.9), wood=material("wood", (0.13, 0.095, 0.07), 0.95), concrete=material("concrete", (0.42, 0.40, 0.37), 0.95),
    steel=material("steel", (0.45, 0.13, 0.06), 0.6, 0.3), flood=material("flood", (1.0, 0.95, 0.85), 0.3, 0, 7.0))

def bell(z, r, h): return [cyl(r, h, (0, 0, z + h / 2), M["dark"], "Z", 24, 0, r * 0.45)]
def stage_one():   # 36 m, stands on its engines
    p = [cyl(4.5, 33, (0, 0, 19.2), M["white"], "Z", 48, 0.05), cyl(4.53, 2.2, (0, 0, 34.0), M["black"], "Z", 48), cyl(4.54, 1.6, (0, 0, 28.0), M["team"], "Z", 48), cyl(4.53, 3.0, (0, 0, 4.4), M["black"], "Z", 48), cyl(4.2, 0.6, (0, 0, 2.6), M["dark"], "Z", 48)]
    for i in range(7):
        a = i * math.pi / 3; r = 0 if i == 6 else 2.8
        p.append(cyl(1.15, 2.4, (math.cos(a) * r, math.sin(a) * r, 1.2), M["dark"], "Z", 20, 0, 0.5))
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2; c, s = math.cos(a), math.sin(a)
        def slope(v):
            if v.z > 0 and v.x > 0: v.z -= 4.5
        p.append(box((3.4, 0.28, 8.0), (c * 5.9, s * 5.9, 6.0), M["black"], 0.05, 1, (0, 0, a), slope))
        p.append(rod((c * 4.6, s * 4.6, 9), (c * 4.6, s * 4.6, 33), 0.16, M["metal"], 8))
    p += [cyl(4.4, 3.6, (0, 0, 37.4), M["black"], "Z", 48), cyl(4.5, 0.3, (0, 0, 37.2), M["metal"], "Z", 48)] # around the engine of the second stage
    for z in (12, 20): p.append(cyl(4.53, 0.12, (0, 0, z), M["metal"], "Z", 48))
    return p
def stage_two():   # 24 m: the ship that crosses, with the lander inside its nose
    p = bell(0.0, 1.9, 3.0)
    p += [cyl(4.5, 11, (0, 0, 8.0), M["white"], "Z", 48, 0.05), cyl(4.53, 0.9, (0, 0, 3.4), M["black"], "Z", 48), cyl(4.54, 1.0, (0, 0, 12.2), M["team"], "Z", 48)]
    z, r = 13.5, 4.5 # a pointed nose from rings
    for k in range(8):
        t0, t1 = k / 8, (k + 1) / 8; r1 = 4.5 * math.sqrt(max(0, 1 - t1 ** 2.1)) + 0.12 * (1 - t1) * t1
        h = 10.2 / 8; p.append(cyl(r, h, (0, 0, z + h / 2), M["white"] if k < 6 else M["black"], "Z", 48, 0, max(r1, 0.05))); z += h; r = r1
    for i in range(10):
        a = i * math.pi / 5 + 0.2; c, s = math.cos(a), math.sin(a)
        p.append(box((0.12, 0.8, 0.8), (c * 4.5, s * 4.5, 10.2), M["window"], 0.2, 3, (0, 0, a)))
    for s in (1, -1): # folded panels along the sides
        p += [box((0.16, 3.0, 5.2), (s * 4.62, 0, 6.6), M["solar"], 0.02), box((0.12, 3.2, 5.4), (s * 4.56, 0, 6.6), M["metal"], 0.02)]
    return p
def wings():       # opened in space, for the ship that crosses
    p = []
    for s in (1, -1):
        p += [rod((s * 4.4, 0, 6.6), (s * 7.5, 0, 6.6), 0.16, M["metal"], 8)]
        for k in range(3):
            x = s * (10.2 + k * 5.6); p += [box((5.3, 0.10, 5.6), (x, 0.0, 6.6), M["metal"], 0.02), box((5.1, 0.14, 5.4), (x, 0.0, 6.6), M["solar"], 0.0)]
            for j in range(1, 4): p.append(box((0.05, 0.18, 5.4), (x - 2.55 + j * 1.275, 0, 6.6), M["metal"], 0))
    return p
def tower():       # the launch pad; the rocket stands in the middle, 3 m up
    p = [box((26, 26, 2.0), (0, 0, 0.2), M["concrete"], 0.3), box((5.5, 5.5, 1.4), (-6.8, 0, 1.6), M["concrete"], 0.1)]
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2; p.append(box((1.4, 1.4, 2.4), (math.cos(a) * 5.2, math.sin(a) * 5.2, 2.0), M["steel"], 0.08, 1, (0, 0, a)))
    cx, w, H = -13.0, 2.4, 64
    for sx in (1, -1):
        for sy in (1, -1): p.append(rod((cx + sx * w, sy * w, 0), (cx + sx * w, sy * w, H), 0.28, M["steel"], 6))
    for k in range(16):
        z0, z1 = k * 4, k * 4 + 4
        for (x0, y0), (x1, y1) in zip([(1, 1), (-1, 1), (-1, -1), (1, -1)], [(-1, 1), (-1, -1), (1, -1), (1, 1)]):
            a0, a1 = (cx + x0 * w, y0 * w), (cx + x1 * w, y1 * w)
            p.append(rod((*a0, z1), (*a1, z1), 0.13, M["steel"], 5)); p.append(rod((*(a0 if k % 2 else a1), z0), (*(a1 if k % 2 else a0), z1), 0.10, M["steel"], 5))
        if k % 2: p.append(cyl(0.28, 0.35, (cx + w, w, z1 - 0.6), M["flood"], "Z", 8))
    for z in (24, 48): p += [box((5.6, 1.8, 0.3), (-7.8, 0, z), M["metal"], 0.03), box((5.6, 0.1, 1.2), (-7.8, 0.9, z + 0.7), M["steel"], 0), box((5.6, 0.1, 1.2), (-7.8, -0.9, z + 0.7), M["steel"], 0)]
    p += [rod((cx, 0, H), (cx, 0, H + 9), 0.14, M["metal"], 6), cyl(0.4, 0.6, (cx, 0, H + 9), M["red"], "Z", 10)]
    for sx in (1, -1): # floodlights on masts
        for sy in (1, -1):
            x, y = sx * 34, sy * 30; p.append(rod((x, y, 0), (x, y, 15), 0.25, M["metal"], 6)); b = math.atan2(-y, -x)
            p.append(box((0.4, 4.0, 1.8), (x, y, 15.6), M["flood"], 0.05, 1, (0, 0.35, b)))
    for y in (13, 18): p += [cyl(3.2, 9, (24, y * 1.9 - 38, 4.5), M["white"], "Z", 28, 0.8), cyl(3.23, 0.4, (24, y * 1.9 - 38, 6.5), M["black"], "Z", 28)]
    return p
def block(w, d, h, wall, step, lit):
    p = [box((w, d, h), (0, 0, h / 2), M[wall], 0.05, 1)]
    n = int(h / step)
    for k in range(1, n):
        z = k * step
        for s in (1, -1):
            for u in range(4):
                for face in (0, 1):
                    L = (w if face == 0 else d) / 4; at = -1.5 * L + u * L
                    m = M["window"] if R.random() < lit else M["cool"] if R.random() < 0.12 else M["off"]
                    size, loc = ((L * 0.8, 0.14, step * 0.42), (at, s * d / 2, z)) if face == 0 else ((0.14, L * 0.8, step * 0.42), (s * w / 2, at, z))
                    p.append(box(size, loc, m, 0, 1))
    for _ in range(4): p.append(box((R.uniform(2, 5), R.uniform(2, 5), R.uniform(1.5, 4)), (R.uniform(-w / 3, w / 3), R.uniform(-d / 3, d / 3), h + 1), M["wall1"], 0.03, 1))
    p.append(rod((w * 0.2, d * 0.2, h), (w * 0.2, d * 0.2, h + 11), 0.12, M["metal"], 5)); p.append(cyl(0.35, 0.5, (w * 0.2, d * 0.2, h + 11), M["red"], "Z", 8))
    return p
def block_a(): return block(22, 20, 62, "wall1", 3.9, 0.55)
def block_b(): return block(26, 17, 44, "wall2", 3.6, 0.6) + [box((14, 12, 14), (3, 0, 50), M["wall2"], 0.05, 1)]
def block_c(): return block(17, 17, 96, "wall3", 4.6, 0.45) + [cyl(6, 8, (0, 0, 99), M["wall3"], "Z", 6)]
def derrick():     # an oil pump that stands still
    p = [box((9, 3, 0.5), (0, 0, 0.25), M["concrete"], 0.05)]
    for s in (1, -1): p += [rod((-1.4, s * 1.1, 0.4), (0, s * 0.35, 6.0), 0.17, M["rust"], 6), rod((1.4, s * 1.1, 0.4), (0, s * 0.35, 6.0), 0.17, M["rust"], 6)]
    p += [box((10.2, 0.5, 0.7), (0.2, 0, 6.3), M["rust"], 0.04, 1, (0, 0.20, 0)), box((1.0, 0.7, 2.8), (5.0, 0, 5.1), M["rust"], 0.2, 2, (0, 0.2, 0)), rod((5.5, 0, 4.4), (5.5, 0, 0.3), 0.07, M["metal"], 6), cyl(0.35, 1.4, (5.5, 0, 0.7), M["rust"], "Z", 12),
          cyl(1.3, 0.5, (-3.6, 0, 1.9), M["rust"], "Y", 24), rod((-4.4, 0.3, 2.3), (-4.6, 0.3, 7.0), 0.10, M["rust"], 6), box((2.0, 1.6, 1.4), (-3.2, 0, 1.1), M["dark"], 0.05)]
    return p
def dead_tree():
    p = []
    def limb(a, d, L, r, n):
        b = a + d * L; p.append(rod(tuple(a), tuple(b), r, M["wood"], 6))
        if n:
            for _ in range(3 if n > 1 else 2):
                q = (d + Vector((R.uniform(-.8, .8), R.uniform(-.8, .8), R.uniform(-.1, .5)))).normalized(); limb(b, q, L * R.uniform(0.55, 0.8), r * 0.58, n - 1)
    limb(Vector((0, 0, -0.3)), Vector((0.08, 0.04, 1)).normalized(), 2.6, 0.24, 4)
    return p

made = []
for f in (stage_one, stage_two, wings, tower, block_a, block_b, block_c, derrick, dead_tree):
    o = join(f(), f.__name__ + "_lod0"); made.append((f.__name__, o))
    m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
sc = bpy.context.scene
bpy.ops.mesh.primitive_plane_add(size=300); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 4; sc.render.bake.target = "VERTEX_COLORS"
for n, o in made:
    for q in bpy.data.objects: q.hide_render = q != o and not (q == plane and n not in ("stage_one", "stage_two", "wings"))
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
bpy.data.objects.remove(plane)
for n, o in made: # a simpler copy for the distance. Boxes with windows are simple already
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q)
    if not n.startswith("block"):
        bpy.context.view_layer.objects.active = q; m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.4; bpy.ops.object.modifier_apply(modifier="d")
    print("MODEL", n, tris(o), tris(q))
export(OUT + "earth.glb")
