# Builds assets/models/earth.glb: what is seen on Earth before the flight. The rocket is in make_rocket.py.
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
for f in (block_a, block_b, block_c, derrick, dead_tree):
    o = join(f(), f.__name__ + "_lod0"); made.append((f.__name__, o))
    m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
sc = bpy.context.scene
bpy.ops.mesh.primitive_plane_add(size=300); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 4; sc.render.bake.target = "VERTEX_COLORS"
for n, o in made:
    for q in bpy.data.objects: q.hide_render = q != o and q != plane
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
bpy.data.objects.remove(plane)
for n, o in made: # a simpler copy for the distance. Boxes with windows are simple already
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q)
    if not n.startswith("block"):
        bpy.context.view_layer.objects.active = q; m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.4; bpy.ops.object.modifier_apply(modifier="d")
    print("MODEL", n, tris(o), tris(q))
export(OUT + "earth.glb")
