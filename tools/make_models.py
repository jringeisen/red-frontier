# Builds assets/models/*.glb. Run:  Blender -b --factory-startup -P tools/make_models.py -- <repo dir> [rover|rocks|suit]
import bpy, bmesh, math, random, sys
from mathutils import Vector, noise, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
OUT = args[0] + "/assets/models/"
WHAT = args[1] if len(args) > 1 else "all"
import os
os.makedirs(OUT, exist_ok=True)

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def material(name, color, rough, metal=0.0, emit=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    if hasattr(m, "use_nodes") and not m.node_tree: m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Emission Color"].default_value = (*color, 1)
    b.inputs["Emission Strength"].default_value = emit
    return m

def mats():
    return dict(
        hull=material("hull", (0.62, 0.60, 0.57), 0.45),
        team=material("team", (0.9, 0.35, 0.08), 0.42),       # recoloured per player in the game
        dark=material("dark", (0.045, 0.047, 0.052), 0.55, 0.3),
        metal=material("metal", (0.42, 0.42, 0.43), 0.38, 0.9),
        glass=material("glass", (0.012, 0.016, 0.022), 0.06, 0.0),
        foil=material("foil", (0.83, 0.52, 0.16), 0.3, 0.95),
        tyre=material("tyre", (0.16, 0.155, 0.15), 0.6, 0.7),
        solar=material("solar", (0.012, 0.022, 0.07), 0.18, 0.2),
        lamp=material("lamp", (1.0, 0.93, 0.8), 0.3, 0.0, 4.0),
        red=material("red", (1.0, 0.08, 0.03), 0.3, 0.0, 3.0))

def finish(o, mat, bevel=0.0, seg=2, smooth=True):
    o.data.materials.clear(); o.data.materials.append(mat)
    if bevel:
        m = o.modifiers.new("b", "BEVEL"); m.width = bevel; m.segments = seg; m.limit_method = "ANGLE"; m.harden_normals = False
    if smooth:
        for p in o.data.polygons: p.use_smooth = True
        m = o.modifiers.new("wn", "WEIGHTED_NORMAL"); m.keep_sharp = True
        o.data.set_sharp_from_angle(angle=math.radians(50)) if hasattr(o.data, "set_sharp_from_angle") else None
    return o

def box(size, loc, mat, bevel=0.03, seg=2, rot=(0, 0, 0), taper=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if taper: # taper(vertex) edits coordinates in object space
        for v in o.data.vertices: taper(v.co)
    return finish(o, mat, bevel, seg)

def cyl(r, h, loc, mat, axis="Z", n=16, bevel=0.0, r2=None):
    rot = {"Z": (0, 0, 0), "X": (0, math.pi / 2, 0), "Y": (math.pi / 2, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cone_add(vertices=n, radius1=r, radius2=r if r2 is None else r2, depth=h, location=loc, rotation=rot)
    return finish(bpy.context.object, mat, bevel, 1)

def rod(a, b, r, mat, n=8):
    a, b = Vector(a), Vector(b); d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=n, radius=r, depth=d.length, location=(a + b) / 2, rotation=d.to_track_quat("Z", "Y").to_euler())
    return finish(bpy.context.object, mat)

def join(objs, name, origin=(0, 0, 0)):
    dg = bpy.context.evaluated_depsgraph_get()
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.convert(target="MESH")
    bpy.ops.object.join()
    o = bpy.context.object; o.name = name; o.data.name = name
    bpy.context.scene.cursor.location = origin
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return o

WHEEL_R, WHEEL_W = 0.62, 0.50
WHEELS = [(x, s * 1.30, WHEEL_R) for x in (1.75, 0.0, -1.75) for s in (1, -1)]

def wheel(pos, name, M, detail):
    n = {0: 28, 1: 14, 2: 8}[detail]
    parts = [cyl(WHEEL_R - 0.03, WHEEL_W, pos, M["tyre"], "Y", n, 0.05 if detail == 0 else 0)]
    out = 1 if pos[1] > 0 else -1
    if detail < 2:
        parts.append(cyl(0.40, 0.03, (pos[0], pos[1] + out * (WHEEL_W / 2 + 0.005), pos[2]), M["metal"], "Y", n))
        parts.append(cyl(0.15, 0.12, (pos[0], pos[1] + out * (WHEEL_W / 2 + 0.03), pos[2]), M["dark"], "Y", 10))
    if detail == 0:
        for i in range(22): # cleats
            a = i * 2 * math.pi / 22
            parts.append(box((0.055, WHEEL_W + 0.02, 0.05), (pos[0] + math.cos(a) * (WHEEL_R - 0.02), pos[1], pos[2] + math.sin(a) * (WHEEL_R - 0.02)), M["tyre"], 0, 1, (0, -a + math.pi / 2, 0)))
        for i in range(6): # spokes
            a = i * math.pi / 3
            parts.append(box((0.30, 0.035, 0.07), (pos[0] + math.cos(a) * 0.25, pos[1] + out * (WHEEL_W / 2 + 0.02), pos[2] + math.sin(a) * 0.25), M["dark"], 0, 1, (0, -a, 0)))
    return join(parts, name, pos)

def cabin_taper(c): # lean the windscreen back, narrow the roof
    if c.z > 0:
        c.x -= 0.42 if c.x > 0 else -0.10
        c.y *= 0.84
    elif c.x > 0: c.x -= 0.10

def body(name, M, detail):
    b = lambda v: v if detail == 0 else 0
    p = []
    p.append(box((4.5, 1.35, 0.34), (0, 0, 0.92), M["dark"], b(0.06)))
    p.append(box((3.05, 2.12, 1.45), (0.92, 0, 1.80), M["hull"], 0.30 if detail == 0 else 0.22 if detail == 1 else 0, 4 if detail == 0 else 1, taper=cabin_taper))
    # Windscreen and side windows sit just proud of the hull
    def ws(c):
        if c.z > 0: c.x -= 0.15; c.y *= 0.90
    p.append(box((0.10, 1.62, 0.66), (2.215, 0, 2.03), M["glass"], b(0.05), taper=ws))
    if detail < 2:
        for s in (1, -1):
            p.append(box((0.80, 0.06, 0.46), (1.18, s * 0.985, 2.08), M["glass"], b(0.04), rot=(s * 0.115, 0, 0)))
            p.append(box((2.3, 0.05, 0.15), (0.80, s * 1.055, 1.60), M["team"], b(0.02)))
            p.append(cyl(0.12, 0.05, (2.36, s * 0.62, 1.42), M["lamp"], "X", 12))
            p.append(box((0.10, 0.40, 0.26), (2.31, s * 0.62, 1.42), M["dark"], b(0.03)))
    p.append(box((1.45, 1.30, 0.05), (0.62, 0, 2.55), M["team"], b(0.02)))
    # Rear equipment deck
    p.append(box((1.55, 1.95, 0.12), (-1.50, 0, 1.16), M["metal"], b(0.02)))
    p.append(box((0.55, 1.75, 0.95), (-0.98, 0, 1.66), M["foil"], b(0.05)))
    for s in (1, -1):
        p.append(cyl(0.27, 1.05, (-1.78, s * 0.62, 1.50), M["hull"], "X", 18 if detail == 0 else 8, b(0.08)))
    p.append(box((1.10, 0.62, 0.42), (-1.80, 0, 1.43), M["dark"], b(0.04)))
    # Solar panel over the deck, tipped to the sun
    p.append(box((1.45, 1.95, 0.05), (-1.58, 0, 2.34), M["solar"], 0, rot=(0, -0.12, 0)))
    if detail < 2:
        p.append(box((1.53, 2.03, 0.04), (-1.58, 0, 2.325), M["metal"], 0, rot=(0, -0.12, 0)))
        for s in (1, -1): p.append(rod((-1.45, s * 0.8, 1.2), (-1.5, s * 0.8, 2.33), 0.035, M["metal"], 6))
        for s in (1, -1): # rocker suspension
            p.append(rod((1.75, s * 1.02, 0.66), (0.85, s * 0.82, 1.04), 0.075, M["metal"], 8))
            p.append(rod((0.85, s * 0.82, 1.04), (0.0, s * 1.02, 0.66), 0.075, M["metal"], 8))
            p.append(rod((0.0, s * 1.02, 0.70), (-0.9, s * 0.82, 1.0), 0.065, M["metal"], 8))
            p.append(rod((-0.9, s * 0.82, 1.0), (-1.75, s * 1.02, 0.66), 0.065, M["metal"], 8))
        p.append(rod((-0.62, 0.62, 2.45), (-0.62, 0.62, 3.35), 0.028, M["metal"], 6)) # antenna mast
        p.append(cyl(0.045, 0.08, (-0.62, 0.62, 3.39), M["red"], "Z", 8))
        p.append(cyl(0.05, 0.13, (-0.35, -0.52, 2.72), M["metal"], "Z", 8))
        p.append(cyl(0.12, 0.10, (-0.35, -0.52, 2.84), M["hull"], "Z", 20 if detail == 0 else 10, 0, 0.36)) # dish
        p.append(box((0.10, 1.05, 0.10), (1.42, 0, 2.62), M["dark"], b(0.02))) # light bar
    if detail == 0:
        for i in range(4): p.append(box((0.05, 0.17, 0.075), (1.475, -0.39 + i * 0.26, 2.62), M["lamp"], 0.01))
        for i in range(1, 4): p.append(box((0.012, 1.95, 0.012), (-2.29 + i * 0.36, 0, 2.368 + (i * 0.36 - 0.71) * 0.12), M["metal"], 0))
        for i in range(1, 5): p.append(box((1.45, 0.012, 0.012), (-1.58, -0.975 + i * 0.39, 2.368), M["metal"], 0, rot=(0, -0.12, 0)))
        for i in range(5): p.append(box((0.05, 0.60, 0.03), (-2.18 + i * 0.19, 0, 1.655), M["metal"], 0.005))
        p.append(box((0.62, 0.05, 0.95), (-0.28, 1.045, 1.78), M["hull"], 0.03, rot=(0.10, 0, 0))) # hatch
        p.append(rod((-0.48, 1.10, 1.7), (-0.48, 1.08, 1.95), 0.02, M["dark"], 6))
        p.append(box((0.30, 1.75, 0.10), (2.30, 0, 0.98), M["team"], 0.03)) # bumper
        for s in (1, -1): p.append(box((0.10, 0.10, 0.10), (-2.33, s * 0.8, 1.16), M["red"], 0.01))
        p.append(rod((1.75, -0.80, 2.15), (2.12, -1.22, 2.12), 0.018, M["dark"], 5)) # mirrors
        p.append(rod((1.75, 0.80, 2.15), (2.12, 1.22, 2.12), 0.018, M["dark"], 5))
        for s in (1, -1): p.append(box((0.04, 0.14, 0.24), (2.12, s * 1.25, 2.08), M["dark"], 0.01))
    else:
        p.append(box((0.30, 1.75, 0.10), (2.30, 0, 0.98), M["team"], 0))
    return join(p, name)

def bake_ao(objs):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 48
    bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 0, 0)); plane = bpy.context.object
    w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 1.6
    sc.render.bake.target = "VERTEX_COLORS"
    for o in objs:
        for h in list(bpy.data.objects): h.hide_render = h not in objs and h != plane
        at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.bake(type="AO")
    bpy.data.objects.remove(plane)
    for h in bpy.data.objects: h.hide_render = False

def export(path):
    bpy.ops.object.select_all(action="DESELECT")
    kw = dict(filepath=path, export_format="GLB", export_yup=True, export_apply=True, export_texcoords=False, export_animations=False)
    props = bpy.ops.export_scene.gltf.get_rna_type().properties
    if "export_vertex_color" in props: kw["export_vertex_color"] = "ACTIVE"
    if "export_active_vertex_color_when_no_material" in props: kw["export_active_vertex_color_when_no_material"] = True
    bpy.ops.export_scene.gltf(**kw)

def tris(o): o.data.calc_loop_triangles(); return len(o.data.loop_triangles)

def rover():
    reset(); M = mats()
    for lod in range(3):
        objs = [body(f"lod{lod}_body", M, lod)] + [wheel(p, f"lod{lod}_wheel{i}", M, lod) for i, p in enumerate(WHEELS)]
        for o in objs:
            m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
        bake_ao(objs)
        print(f"ROVER lod{lod}: {sum(tris(o) for o in objs)} triangles")
    export(OUT + "rover.glb")
    # Preview, for checking by eye
    for o in bpy.data.objects: o.hide_render = not o.name.startswith("lod0")
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0)); g = bpy.context.object; g.data.materials.append(material("ground", (0.30, 0.13, 0.06), 0.95))
    bpy.ops.object.light_add(type="SUN", rotation=(0.9, 0.2, 0.5)); bpy.context.object.data.energy = 4
    bpy.context.scene.world.color = (0.35, 0.27, 0.2)
    sc = bpy.context.scene; sc.cycles.samples = 24; sc.render.resolution_x = 900; sc.render.resolution_y = 600
    bpy.ops.object.camera_add(location=(8.5, -7.5, 5.6)); cam = bpy.context.object; cam.data.lens = 50
    cam.rotation_euler = (Vector((0, 0, 1.3)) - cam.location).to_track_quat("-Z", "Y").to_euler(); sc.camera = cam
    sc.render.filepath = args[2]; bpy.ops.render.render(write_still=True)

def rocks():
    reset(); m = material("rock", (0.40, 0.21, 0.12), 0.9)
    for v in range(5):
        rnd = random.Random(100 + v)
        planes = []
        for _ in range(13 + v):
            d = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 0.8))).normalized(); planes.append((d, rnd.uniform(0.62, 0.95)))
        scale = Vector((rnd.uniform(0.9, 1.25), rnd.uniform(0.8, 1.05), rnd.uniform(0.6, 0.85))); off = Vector((v * 17.3, 0, 0))
        for lod, (sub, target) in enumerate(((5, 1400), (4, 320), (3, 72))):
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1); o = bpy.context.object; o.name = o.data.name = f"rock{v}_lod{lod}"
            for vt in o.data.vertices:
                d = vt.co.normalized(); r = 1.0
                for n, h in planes:
                    c = d.dot(n)
                    if c > 0.05: r = min(r, h / c)
                r *= 1 + 0.10 * noise.noise(d * 2.2 + off) + 0.05 * noise.noise(d * 6 + off) + (0.022 * noise.noise(d * 15 + off) if lod == 0 else 0)
                vt.co = Vector((d.x * r * scale.x, d.y * r * scale.y, d.z * r * scale.z))
            dm = o.modifiers.new("d", "DECIMATE"); dm.ratio = min(1, target / len(o.data.polygons)); bpy.ops.object.modifier_apply(modifier="d")
            for p in o.data.polygons: p.use_smooth = True
            o.data.materials.append(m)
        print("ROCK", v)
    export(OUT + "rocks.glb")

def ball(r, loc, mat, seg=20, scale=(1, 1, 1)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=r, location=loc); o = bpy.context.object; o.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); return finish(o, mat)

def suit(): # one person, 1.95 m. Limbs are separate parts whose origin is the joint they swing about
    reset(); M = mats()
    M["visor"] = material("visor", (0.75, 0.42, 0.10), 0.12, 0.9)
    M["cloth"] = material("cloth", (0.70, 0.68, 0.64), 0.8)
    M["sole"] = material("sole", (0.10, 0.09, 0.085), 0.9)
    hip, sh = 0.92, 1.46
    body = [box((0.34, 0.50, 0.62), (0, 0, 1.24), M["cloth"], 0.11, 3), box((0.30, 0.44, 0.22), (0, 0, 0.94), M["cloth"], 0.08, 2), box((0.35, 0.51, 0.06), (0, 0, 1.02), M["dark"], 0.02, 1),
            box((0.26, 0.46, 0.66), (-0.28, 0, 1.28), M["hull"], 0.07, 3), box((0.02, 0.30, 0.10), (-0.415, 0, 1.44), M["team"], 0.005, 1), cyl(0.045, 0.10, (-0.28, 0.14, 1.65), M["lamp"], "Z", 10),
            box((0.10, 0.28, 0.17), (0.19, 0, 1.26), M["dark"], 0.03, 2), box((0.02, 0.05, 0.05), (0.245, 0.07, 1.28), M["red"], 0.005, 1), box((0.36, 0.52, 0.09), (0, 0, 1.43), M["team"], 0.03, 1),
            cyl(0.17, 0.08, (0, 0, 1.57), M["metal"], "Z", 20, 0.02), ball(0.215, (0.0, 0, 1.75), M["hull"], 24), ball(0.19, (0.045, 0, 1.755), M["visor"], 22, (1, 0.93, 0.80)),
            box((0.05, 0.05, 0.05), (0.09, 0.215, 1.83), M["lamp"], 0.01, 1), box((0.05, 0.05, 0.05), (0.09, -0.215, 1.83), M["lamp"], 0.01, 1)]
    parts = [("body", join(body, "body"))]
    for n, y in (("legL", 0.13), ("legR", -0.13)):
        p = [cyl(0.105, 0.46, (0, y, 0.70), M["cloth"], "Z", 14, 0.02, 0.125), cyl(0.095, 0.42, (0, y, 0.33), M["cloth"], "Z", 14, 0.02, 0.105), ball(0.115, (0.02, y, 0.50), M["hull"], 14),
             box((0.32, 0.17, 0.14), (0.05, y, 0.10), M["hull"], 0.05, 2), box((0.34, 0.18, 0.05), (0.05, y, 0.025), M["sole"], 0.015, 1), cyl(0.112, 0.05, (0, y, 0.20), M["team"], "Z", 14)]
        parts.append((n, join(p, n, (0, y, hip))))
    for n, y in (("armL", 0.33), ("armR", -0.33)):
        p = [ball(0.125, (0, y, sh), M["cloth"], 14), cyl(0.075, 0.34, (0, y, 1.29), M["cloth"], "Z", 12, 0.015, 0.09), cyl(0.066, 0.30, (0.02, y, 0.99), M["cloth"], "Z", 12, 0.015, 0.078),
             cyl(0.092, 0.06, (0, y, 1.24), M["team"], "Z", 12), box((0.12, 0.09, 0.15), (0.03, y, 0.79), M["dark"], 0.035, 2), cyl(0.078, 0.03, (0.02, y, 0.88), M["metal"], "Z", 12)]
        parts.append((n, join(p, n, (0, y, sh))))
    p = [rod((-0.12, -0.33, 0.79), (0.72, -0.33, 0.79), 0.022, M["foil"], 8), box((0.07, 0.05, 0.10), (0.70, -0.33, 0.79), M["dark"], 0.01, 1),
         rod((0.70, -0.33, 0.55), (0.70, -0.33, 1.02), 0.026, M["metal"], 6)]
    parts.append(("tool", join(p, "tool", (0, -0.33, sh))))
    for n, o in parts: o.name = o.data.name = "lod0_" + n
    bake_ao([o for _, o in parts])
    for n, o in parts:
        q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = "lod1_" + n; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q
        m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.22; bpy.ops.object.modifier_apply(modifier="d")
    print("SUIT", sum(tris(o) for _, o in parts), sum(tris(o) for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("lod1")))
    export(OUT + "suit.glb")

if WHAT in ("all", "rover"): rover()
if WHAT in ("all", "rocks"): rocks()
if WHAT in ("all", "suit"): suit()
