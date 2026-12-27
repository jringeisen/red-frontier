# Builds assets/models/plants.glb: hardy pioneer plants, each in three levels of detail.
# Run: Blender -b --factory-startup -P tools/make_plants.py -- <repo dir> [preview.png]
# Leaves are small folded pieces, not pictures: nothing see-through to draw, and they catch the light like foliage.
import bpy, math, random, sys, os
from mathutils import Vector, Matrix
sys.argv = sys.argv[:sys.argv.index("--") + 2] + ["library"] + sys.argv[sys.argv.index("--") + 2:]
exec(compile(open(os.path.join(sys.argv[sys.argv.index("--") + 1], "tools/make_models.py")).read(), "make_models.py", "exec"))
reset()
MATS = [material("bark", (0.115, 0.072, 0.050), 0.95), material("birchbark", (0.52, 0.49, 0.44), 0.85),
        material("needle", (0.040, 0.082, 0.034), 0.85), material("needle_tip", (0.078, 0.128, 0.044), 0.85),
        material("leaf_dark", (0.080, 0.130, 0.030), 0.8), material("leaf_light", (0.165, 0.205, 0.050), 0.8),
        material("willow", (0.120, 0.160, 0.075), 0.8), material("straw", (0.300, 0.235, 0.095), 0.9), material("bloom", (0.330, 0.120, 0.215), 0.8)]
BARK, BIRCH, NEEDLE, TIP, DARK, LIGHT, WILLOW, STRAW, BLOOM = range(9)

class Plant:
    def __init__(s, seed): s.v, s.n, s.a, s.f, s.m, s.R = [], [], [], [], [], random.Random(seed)
    def add(s, pts, normals, shade, faces, mat):
        k = len(s.v); s.v += pts; s.n += normals; s.a += shade
        for f in faces: s.f.append([k + i for i in f]); s.m.append(mat)
    def stem(s, path, r0, r1, sides, mat): # a bent, tapering tube
        k = len(path) - 1; pts, nor, sh, fa = [], [], [], []
        for i, p in enumerate(path):
            d = (path[min(i + 1, k)] - path[max(i - 1, 0)]).normalized(); u = d.orthogonal().normalized(); w = d.cross(u); r = r0 + (r1 - r0) * i / k
            for j in range(sides):
                a = 2 * math.pi * j / sides; o = u * math.cos(a) + w * math.sin(a); pts.append(p + o * r); nor.append(o); sh.append(0.75)
        for i in range(k):
            for j in range(sides): q = (j + 1) % sides; fa.append((i * sides + j, i * sides + q, (i + 1) * sides + q, (i + 1) * sides + j))
        s.add(pts, nor, sh, fa, mat)
    def leaf(s, at, d, long, wide, centre, shade, mat, fold=0.35): # one folded piece; lit as if part of a round crown
        d = d.normalized(); side = d.cross(Vector((s.R.uniform(-0.5, 0.5), s.R.uniform(-0.5, 0.5), 1))).normalized(); up = side.cross(d)
        pts = [at - d * long * 0.1, at + d * long * 0.45 + side * wide * 0.5 - up * wide * fold, at + d * long, at + d * long * 0.45 - side * wide * 0.5 - up * wide * fold]
        nor = [((p - centre).normalized() * 0.9 + up * 0.35 + Vector((0, 0, 0.35))).normalized() for p in pts]
        s.add(pts, nor, [shade * 0.72, shade, min(1, shade * 1.12), shade], [(0, 1, 2), (0, 2, 3)], mat)

def ball(R): # a random direction
    z = R.uniform(-1, 1); a = R.uniform(0, 2 * math.pi); c = math.sqrt(1 - z * z); return Vector((c * math.cos(a), c * math.sin(a), z))
def blob(p, c, r, sides, rings, mat, dark=0.35, light=0.8, rough=0.16): # the dense inside of a crown
    c, r = Vector(c), Vector(r); R = p.R; pts, nor, sh, fa = [], [], [], []; turn = R.random()
    for i in range(rings + 2):
        t = i / (rings + 1); th = math.pi * t; n = 1 if i in (0, rings + 1) else sides
        for j in range(n):
            an = 2 * math.pi * (j + 0.5 * (i & 1) + turn) / sides; d = Vector((math.sin(th) * math.cos(an), math.sin(th) * math.sin(an), math.cos(th))); k = 1 + R.uniform(-rough, rough)
            pts.append(c + Vector((d.x * r.x, d.y * r.y, d.z * r.z)) * k); nor.append((d + Vector((0, 0, 0.25))).normalized()); sh.append(dark + (light - dark) * (d.z * 0.5 + 0.5))
    at = lambda i, j: 0 if i == 0 else 1 + rings * sides if i == rings + 1 else 1 + (i - 1) * sides + j % sides
    for i in range(rings + 1):
        for j in range(sides):
            q = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]
            q = list(dict.fromkeys(q)); fa.append(tuple(q))
    p.add(pts, nor, sh, fa, mat)
def around(p, c, r, n, size, wide, mats, up=0.35, out=(0.72, 1.02), low=-0.45): # leaves on the outside of a crown
    R = p.R; c = Vector(c)
    for i in range(n):
        d = ball(R)
        while d.z < low: d = ball(R)
        k = R.uniform(*out); light = 0.5 + 0.5 * d.z; m = mats[1] if R.random() < 0.10 + 0.45 * light else mats[0]
        p.leaf(c + Vector((d.x * r[0], d.y * r[1], d.z * r[2])) * k, d + ball(R) * 0.45 + Vector((0, 0, up)), size * R.uniform(0.75, 1.25), size * wide, c - Vector((0, 0, r[2] * 0.4)), 0.50 + 0.46 * light + 0.06 * (k - 0.8), m)

# l: 0 near, 1 normal, 2 far. A solid dark inside with leaves round it; farther away fewer leaves, or none.
def pine(l): # low mountain pine: bent trunk, needles in flat clouds
    p = Plant(5); path = [Vector((0, 0, -0.3)), Vector((0.10, 0.02, 0.9)), Vector((0.34, 0.10, 1.9)), Vector((0.30, 0.24, 2.9)), Vector((0.44, 0.22, 3.7))]
    p.stem(path if l < 2 else [path[0], path[2], path[4]], 0.17, 0.05, (7, 5, 3)[l], BARK)
    clouds = [((-0.80, 0.55, 1.70), 0.74), ((1.20, -0.40, 1.95), 0.82), ((0.10, 1.05, 2.40), 0.74), ((-0.45, -0.65, 2.65), 0.78), ((1.00, 0.65, 3.00), 0.70), ((0.42, 0.18, 3.65), 0.80)]
    for (x, y, z), r in clouds:
        c = Vector((x, y, z))
        if l < 2: p.stem([path[2] + (path[3] - path[2]) * max(0, min(1, z - 2.2)) - Vector((0, 0, 0.45)), c - Vector((0, 0, 0.12))], 0.055, 0.03, (4, 3)[l], BARK)
        blob(p, c, (r * (0.56, 0.68)[min(l, 1)], r * (0.56, 0.68)[min(l, 1)], r * 0.27) if l < 2 else (r * 1.02, r * 1.02, r * 0.5), (7, 6, 5)[l], (2, 2, 1)[l], NEEDLE, 0.42, 0.66 if l < 2 else 0.90, 0.18)
        around(p, c, (r, r, r * 0.5), (110, 38, 3)[l], (0.24, 0.38, 0.55)[l], (0.40, 0.46, 0.42)[l], (NEEDLE, TIP), 0.45, (0.50, 1.02), -0.95)
    return p
def birch(l): # two thin pale stems, small light leaves
    p = Plant(11); R = p.R
    a = [Vector((0, 0, -0.3)), Vector((0.05, 0.02, 1.3)), Vector((-0.10, 0.10, 2.7)), Vector((-0.02, 0.12, 4.4))]; b = [Vector((0.10, 0, -0.3)), Vector((0.42, -0.10, 1.0)), Vector((0.72, -0.18, 2.2)), Vector((0.86, -0.22, 3.2))]
    for s, r in ((a, 0.10), (b, 0.075)): p.stem(s if l < 2 else [s[0], s[3]], r, 0.02, (6, 4, 3)[l], BIRCH)
    for c, r in (((-0.32, 0.22, 2.35), (0.66, 0.62, 0.62)), ((0.20, 0.42, 2.95), (0.62, 0.60, 0.60)), ((-0.18, -0.05, 3.60), (0.56, 0.54, 0.66)), ((-0.02, 0.12, 4.35), (0.34, 0.34, 0.60)), ((0.95, -0.35, 2.10), (0.56, 0.52, 0.50)), ((0.80, -0.15, 2.85), (0.48, 0.46, 0.62))):
        k = 0.38 if l == 0 else 0.64 if l == 1 else 1.02
        blob(p, c, [q * k for q in r], (7, 6, 5)[l], (2, 2, 1)[l], DARK, 0.42, 0.68 if l < 2 else 1.0, 0.2)
        around(p, c, r, (92, 32, 3)[l], (0.17, 0.29, 0.46)[l], 0.62, (DARK, LIGHT), -0.35, (0.48, 1.12), -0.95)
    return p
def spruce(l): # narrow, ragged cone
    p = Plant(23); R = p.R; H = 4.6; p.stem([Vector((0, 0, -0.3)), Vector((0.03, 0, H * 0.5)), Vector((0, 0.03, H))], 0.12, 0.012, (6, 4, 3)[l], BARK)
    rows, n = (13, 9, 5)[l], (11, 8, 6)[l]
    for i in range(rows): # skirts of branches, each with a torn edge
        t = i / (rows - 1); z = 0.62 + (H - 0.95) * t; reach = (1.12 * (1 - t) ** 0.9 + 0.13) * R.uniform(0.88, 1.10); tall = (H / rows) * (1.35, 1.35, 1.5)[l]; drop = 0.16 + 0.20 * reach; pts, nor, sh, fa = [Vector((0, 0, z + tall * 0.55))], [Vector((0, 0, 1))], [0.45], []
        for j in range(2 * n):
            an = math.pi * (j + 0.5 * i) / n + R.uniform(-0.10, 0.10); far = reach * (R.uniform(0.88, 1.15) if j % 2 == 0 else R.uniform(0.50, 0.66)); d = Vector((math.cos(an), math.sin(an), 0))
            pts.append(d * far + Vector((0, 0, z - drop * (1 if j % 2 == 0 else 0.35)))); nor.append((d * 0.85 + Vector((0, 0, 0.65))).normalized()); sh.append(1.0 if j % 2 == 0 else 0.46); fa.append((0, 1 + j, 1 + (j + 1) % (2 * n)))
        p.add(pts, nor, sh, fa, NEEDLE if i % 3 else TIP)
        if l == 0:
            for j in range(round(15 * (1 - 0.6 * t))): an = R.uniform(0, 6.283); d = Vector((math.cos(an), math.sin(an), 0)); m = reach * R.uniform(0.35, 0.92); p.leaf(d * m + Vector((0, 0, z + tall * 0.42 * (1 - m / reach) - drop * m / reach + 0.05)), d + Vector((R.uniform(-0.5, 0.5), R.uniform(-0.5, 0.5), 0.12)), 0.27 * R.uniform(0.7, 1.2), 0.12, Vector((0, 0, z - 0.6)), 0.55 + 0.45 * m / reach, TIP if R.random() < 0.5 else NEEDLE)
    return p
def willow(l): # upright shoots from one root
    p = Plant(31); R = p.R
    for i in range((0, 3, 3)[l]):
        an = i * 2.2; r = (0, 0.20, 0.40)[l]; blob(p, (math.cos(an) * 0.24, math.sin(an) * 0.24, 0.42 + 0.06 * i), (r, r, r * 1.05), (7, 6, 5)[l], (2, 2, 1)[l], WILLOW, 0.22, 0.55 if l < 2 else 0.85, 0.2)
    for i in range((40, 18, 4)[l]):
        an = i * 2.4; lean = R.uniform(0.10, 0.66); tip = Vector((math.cos(an) * lean, math.sin(an) * lean, R.uniform(0.78, 1.22) * (1.15 - lean * 0.55)))
        if l == 0: p.stem([Vector((0, 0, -0.1)), tip * 0.5 + Vector((0, 0, 0.08)), tip], 0.018, 0.006, 3, BARK)
        for j in range((9, 4, 2)[l]):
            t = (0.25, 0.32, 0.45)[l] + (0.80, 0.73, 0.60)[l] * j / (9, 4, 2)[l]; a2 = R.uniform(0, 6.283); size = (0.17, 0.27, 0.42)[l]
            p.leaf(tip * t, Vector((math.cos(a2), math.sin(a2), 0.75)) + tip * 0.35, size * R.uniform(0.8, 1.25), size * 0.42, Vector((0, 0, 0.25)), 0.40 + 0.58 * t, WILLOW if R.random() < 0.65 else LIGHT)
    return p
def juniper(l): # low and spreading
    p = Plant(43)
    for i in range(5):
        an = i * 1.2566; m = 0 if i == 4 else 0.46; r = 0.50 if i == 4 else 0.44; c = (math.cos(an * 1.25) * m * 1.15, math.sin(an * 1.25) * m, 0.20 if i == 4 else 0.10 + 0.03 * i)
        blob(p, c, (r * (0.74, 0.80, 0.95)[l], r * (0.74, 0.80, 0.95)[l], (0.24, 0.27, 0.33)[l]), (8, 6, 5)[l], (3, 2, 1)[l], NEEDLE, 0.22, 0.55 if l < 2 else 0.85, 0.18); around(p, c, (r, r, 0.36), (62, 24, 2)[l], (0.19, 0.30, 0.42)[l], 0.42, (NEEDLE, TIP), 0.7, (0.75, 1.05), 0.0)
    return p
def heath(l): # a tuft of grass with a few flowers
    p = Plant(57); R = p.R
    for i in range((120, 38, 13)[l]):
        an = R.uniform(0, 6.283); m = 0.36 * math.sqrt(R.random()); d = Vector((math.cos(an) * m * 1.7, math.sin(an) * m * 1.7, 0.75)); mat = STRAW if R.random() < 0.26 else LIGHT if R.random() < 0.4 else WILLOW
        p.leaf(Vector((math.cos(an) * m, math.sin(an) * m, 0)), d, R.uniform(0.32, 0.66), (0.045, 0.11, 0.26)[l], Vector((0, 0, -0.3)), 0.8, mat, 0.2)
    for i in range((18, 7, 2)[l]):
        an = R.uniform(0, 6.283); m = 0.42 * math.sqrt(R.random()); p.leaf(Vector((math.cos(an) * m, math.sin(an) * m, R.uniform(0.34, 0.54))), Vector((math.cos(an) * 0.3, math.sin(an) * 0.3, 1)), (0.13, 0.18, 0.24)[l], (0.06, 0.10, 0.15)[l], Vector((0, 0, 0)), 1, BLOOM)
    return p

def grass(l): # a loose patch of wild grass: a few clumps of thin blades that bend outwards
    p = Plant(71); R = p.R
    clumps = [(0.0, 0.0, 1.0), (0.85, 0.30, 0.8), (-0.55, 0.75, 0.9), (-0.75, -0.50, 0.7), (0.35, -0.90, 0.85)]
    for x, y, tall in clumps:
        for i in range((22, 8, 3)[l]):
            an = R.uniform(0, 6.283); m = 0.34 * math.sqrt(R.random()); d = Vector((math.cos(an) * (0.25 + m), math.sin(an) * (0.25 + m), 0.85)); mat = STRAW if R.random() < 0.28 else LIGHT if R.random() < 0.55 else WILLOW
            p.leaf(Vector((x + math.cos(an) * m, y + math.sin(an) * m, 0)), d, tall * R.uniform(0.34, 0.70), (0.045, 0.095, 0.20)[l], Vector((x, y, -0.4)), 0.85, mat, 0.2)
    return p

made = []
for f in (willow, juniper, heath, pine, birch, spruce, grass):
    for l in range(3):
        p = f(l); name = f"{f.__name__}_lod{l}"; me = bpy.data.meshes.new(name); me.from_pydata(p.v, [], p.f)
        for m in MATS: me.materials.append(m)
        me.polygons.foreach_set("material_index", p.m); me.polygons.foreach_set("use_smooth", [True] * len(p.f))
        col = me.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); me.color_attributes.active_color = col
        for k, q in enumerate(me.loops): s = max(0.0, min(1.0, p.a[q.vertex_index])); col.data[k].color = (s, s, s, 1)
        me.validate(); me.normals_split_custom_set_from_vertices(p.n)
        o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
        m = o.modifiers.new("t", "TRIANGULATE"); m.keep_custom_normals = True; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
        made.append(o); print("MODEL", name, tris(o), "height %.2f" % max(v.co.z for v in o.data.vertices))
export(OUT + "plants.glb")
if len(args) > 2: # a look at all of them
    for i, o in enumerate(made): o.location = ((i // 3) * 2.9, -(i % 3) * 3.2, 0)
    bpy.ops.mesh.primitive_plane_add(size=60, location=(6, 0, 0)); bpy.context.object.data.materials.append(material("ground", (0.32, 0.15, 0.08), 0.95))
    bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
    sc = bpy.context.scene; w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.55, 0.65, 1)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.location = (7.2, -24, 11); cam.data.lens = 50
    cam.rotation_euler = (Vector((7.2, -2.6, 1.6)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24; sc.render.resolution_x, sc.render.resolution_y = 1800, 1100; sc.render.filepath = args[2]; bpy.ops.render.render(write_still=True)
