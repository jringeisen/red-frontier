# Builds assets/models/drone.glb (the cargo drone, its rotor and cable, the drone pad) and puts two
# pictures into free cells of assets/ui/icons.png; every other cell stays as it is.
# Run after make_buildings.py: Blender -b --factory-startup -P tools/make_drone.py -- <repo dir> <preview dir> [icons]
import bpy, math, sys, os
import numpy as np
argv = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["", "--", argv[0], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_models.py")).read(), "make_models.py", "exec"))
PRE = argv[1]
os.makedirs(PRE, exist_ok=True)
reset(); M = mats()
M.update(
    concrete=material("concrete", (0.36, 0.25, 0.19), 0.92),
    warm=material("warm", (1.0, 0.62, 0.28), 0.4, 0, 2.2),
    stripe=material("stripe", (0.80, 0.42, 0.05), 0.5),
    pipe=material("pipe", (0.55, 0.53, 0.50), 0.4, 0.4),
    charge=material("charge", (0.15, 1.0, 0.45), 0.4, 0, 2.4),
    green=material("green", (0.08, 1.0, 0.18), 0.3, 0, 3.0),
    cloth2=material("cloth2", (0.75, 0.73, 0.70), 0.7))
def ring(r, z, rad, mat, at=(0, 0), n=40):
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=rad, major_segments=n, minor_segments=6, location=(at[0], at[1], z)); return finish(bpy.context.object, mat)

ARM, HUB = 1.42, 1.62   # rotors: how far out along X and Y, and how high. Game::drawDrones knows them too
def drone(): # stands on its skids; X is forward
    p = [box((2.1, 1.05, 0.55), (0.05, 0, 1.12), M["hull"], 0.16, 3), box((1.0, 0.80, 0.30), (-0.25, 0, 1.50), M["foil"], 0.05), box((1.5, 1.09, 0.13), (0.0, 0, 1.18), M["team"], 0.02)]
    p += [box((0.95, 0.72, 0.06), (-0.25, 0, 1.68), M["team"], 0.02), box((0.12, 0.70, 0.24), (1.08, 0, 1.16), M["glass"], 0.04), cyl(0.09, 0.06, (1.13, 0.22, 0.98), M["lamp"], "X", 12), cyl(0.09, 0.06, (1.13, -0.22, 0.98), M["lamp"], "X", 12)]
    for sx in (1, -1):
        for sy in (1, -1):
            x, y = sx * ARM, sy * ARM
            p += [rod((sx * 0.55, sy * 0.38, 1.22), (x, y, 1.36), 0.085, M["dark"], 10), cyl(0.19, 0.34, (x, y, 1.42), M["metal"], "Z", 16, 0.03)]
            p += [ring(1.22, 1.50, 0.045, M["team"] if sx > 0 else M["hull"], (x, y))]
            for k in range(3):
                a = math.atan2(sy, sx) + math.pi / 3 + k * 2 * math.pi / 3; p.append(rod((x, y, 1.40), (x + 1.21 * math.cos(a), y + 1.21 * math.sin(a), 1.50), 0.025, M["metal"], 6))
            d = 1.27 / math.sqrt(2)
            p.append(cyl(0.085, 0.13, (x + sx * d, y + sy * d, 1.53), M["red"] if sy > 0 else M["green"], "Z", 10)) # left red, right green (Blender's Y is left)
    for s in (1, -1): # skids
        p += [rod((-0.95, s * 0.78, 0.05), (0.95, s * 0.78, 0.05), 0.05, M["dark"], 8), rod((0.95, s * 0.78, 0.05), (1.15, s * 0.78, 0.20), 0.05, M["dark"], 8)]
        for x in (-0.6, 0.6): p.append(rod((x, s * 0.78, 0.05), (x * 0.85, s * 0.42, 0.92), 0.04, M["metal"], 6))
    p += [cyl(0.20, 0.34, (0, 0, 0.78), M["dark"], "Y", 16), cyl(0.10, 0.5, (0, 0, 0.78), M["metal"], "Y", 12)] # winch
    p += [rod((-0.75, 0.25, 1.6), (-0.75, 0.25, 2.15), 0.018, M["metal"], 5)]
    return p
def drone_rotor(): # turns about its own origin. Two broad blades above, two below: the air is thin
    p = [cyl(0.10, 0.26, (0, 0, 0), M["dark"], "Z", 14, 0.02)]
    def twist(c): c.z += c.y * (0.42 - 0.20 * abs(c.x)) ; c.y *= 1.15 - 0.42 * abs(c.x)
    for z, a in ((0.09, 0.0), (-0.07, math.pi / 2)):
        for s in (1, -1):
            o = box((1.04, 0.25, 0.022), (0.62 * s, 0, 0), M["cloth2"], 0, 1, taper=twist); o.location = (0.62 * s * math.cos(a), 0.62 * s * math.sin(a), z); o.rotation_euler = (0, 0, a if s > 0 else a + math.pi); p.append(o)
            p.append(box((0.10, 0.24, 0.026), (1.09 * s * math.cos(a), 1.09 * s * math.sin(a), z), M["stripe"], 0, 1, (0, 0, a)))
    return p
def drone_cable(): # hangs down 1 m from its origin; the game stretches it
    return [cyl(0.009, 1.0, (0, 0, -0.5), M["dark"], "Z", 5)]
def drone_hook(): # the grab at its end
    p = [cyl(0.16, 0.14, (0, 0, 0.0), M["stripe"], "Z", 14, 0.02)]
    for k in range(4):
        a = k * math.pi / 2; c, s = math.cos(a), math.sin(a); p += [rod((c * 0.14, s * 0.14, -0.04), (c * 0.44, s * 0.44, -0.26), 0.035, M["metal"], 6), rod((c * 0.44, s * 0.44, -0.26), (c * 0.32, s * 0.32, -0.56), 0.035, M["metal"], 6)]
    return p
SPOT = 2.75             # middle of each landing place, as in Sim::landingSpot
def dronepad():
    p = [box((11.0, 11.0, 2.45), (0, 0, 0.125 - 1.1), M["concrete"], 0.12, 2)]
    for sx in (1, -1):
        for sy in (1, -1):
            x, y = sx * SPOT, sy * SPOT
            p += [cyl(2.45, 0.16, (x, y, 0.42), M["dark"], "Z", 40, 0.03), cyl(2.15, 0.02, (x, y, 0.505), M["stripe"], "Z", 40), cyl(1.95, 0.024, (x, y, 0.507), M["dark"], "Z", 40)]
            p += [box((1.5, 0.22, 0.02), (x, y, 0.522), M["cloth2"], 0), box((0.22, 1.5, 0.02), (x, y, 0.523), M["cloth2"], 0)]
            for k in range(6):
                a = k * math.pi / 3 + 0.3; p.append(cyl(0.08, 0.10, (x + 2.32 * math.cos(a), y + 2.32 * math.sin(a), 0.53), M["warm"] if k % 2 else M["charge"], "Z", 8))
    # In the middle: the charging mast, a lead to every place, wind vane and lamp
    p += [cyl(0.72, 1.5, (0, 0, 1.05), M["hull"], "Z", 8, 0.08), cyl(0.745, 0.20, (0, 0, 1.45), M["team"], "Z", 8), cyl(0.34, 1.9, (0, 0, 2.7), M["metal"], "Z", 14, 0.03), cyl(0.46, 0.18, (0, 0, 3.5), M["charge"], "Z", 18, 0.03), cyl(0.50, 0.12, (0, 0, 3.66), M["dark"], "Z", 18)]
    p += [rod((0, 0, 3.7), (0, 0, 5.4), 0.045, M["metal"], 8), cyl(0.10, 0.16, (0, 0, 5.45), M["red"], "Z", 10), box((0.95, 0.04, 0.42), (-0.52, 0, 4.95), M["team"], 0.01, 1), rod((0, 0, 4.95), (0.5, 0, 4.95), 0.025, M["metal"], 6)]
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4; c, s = math.cos(a), math.sin(a)
        p += [rod((c * 0.3, s * 0.3, 2.9), (c * 0.78, s * 0.78, 3.0), 0.06, M["stripe"], 8), rod((c * 0.78, s * 0.78, 3.0), (c * 0.86, s * 0.86, 0.6), 0.03, M["foil"], 6)]
    # Between the places, along the edges: workshop, spare rotors, crates, tanks
    p += [box((1.0, 1.9, 1.7), (-4.85, 0, 1.1), M["hull"], 0.12, 2), box((1.02, 1.92, 0.16), (-4.85, 0, 1.6), M["team"], 0.02), box((0.05, 0.9, 0.4), (-4.33, 0, 1.25), M["warm"], 0.02)]
    p += [box((0.9, 1.0, 0.8), (4.9, 0.35, 0.65), M["foil"], 0.05), box((0.8, 0.7, 0.55), (4.95, -0.65, 0.52), M["stripe"], 0.04)]
    p += [cyl(0.40, 1.5, (x, 4.95, 1.0), M["hull"], "Z", 20, 0.10) for x in (-0.45, 0.45)] + [cyl(0.41, 0.10, (x, 4.95, 1.35), M["team"], "Z", 20) for x in (-0.45, 0.45)]
    p += [rod((-0.8, -5.0, 0.3), (-0.8, -5.0, 1.5), 0.05, M["metal"], 6), rod((0.8, -5.0, 0.3), (0.8, -5.0, 1.5), 0.05, M["metal"], 6), rod((-0.8, -5.0, 1.5), (0.8, -5.0, 1.5), 0.05, M["metal"], 6)] + [box((1.3, 0.05, 0.20), (0, -4.93 - k * 0.08, 0.6 + k * 0.32), M["cloth2"], 0.01, 1) for k in range(3)]
    e = 5.2
    p += [q for sx in (1, -1) for sy in (1, -1) for q in (cyl(0.07, 0.7, (sx * e, sy * e, 0.55), M["dark"], "Z", 8), cyl(0.12, 0.14, (sx * e, sy * e, 0.95), M["warm"], "Z", 10))]
    return p

made = [(f.__name__, join(f(), f.__name__ + "_lod0")) for f in (drone, drone_rotor, drone_cable, drone_hook, dronepad)]
for n, o in made:
    m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
# Shade in the corners, as for the other buildings
sc = bpy.context.scene
bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 2.5; sc.render.bake.target = "VERTEX_COLORS"
for n, o in made:
    for q in bpy.data.objects: q.hide_render = q != o and not (q == plane and n == "dronepad")
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
bpy.data.objects.remove(plane)
lods = []
for n, o in made: # a simpler copy for the distance
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.3; bpy.ops.object.modifier_apply(modifier="d"); lods.append(q)
    print("MODEL", n, tris(o), tris(q))
if "icons" not in argv[2:]: export(OUT + "drone.glb")

# ---- pictures for the menu ---------------------------------------------------------------
for q in lods: bpy.data.objects.remove(q)
by = dict(made)
for sx in (1, -1): # rotors where the game puts them
    for sy in (1, -1):
        q = by["drone_rotor"].copy(); q.location = (sx * ARM, sy * ARM, HUB); q.rotation_euler.z = 0.5 + sx + sy * 0.4; q.name = "spin"; sc.collection.objects.link(q)
M["team"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.125, 0.42, 1)
bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
w.use_nodes = True
bg = next((n for n in w.node_tree.nodes if n.type == "BACKGROUND"), None)
if bg: bg.inputs[0].default_value = (0.5, 0.42, 0.38, 1); bg.inputs[1].default_value = 0.8
sc.render.film_transparent = True; sc.cycles.samples = 48; sc.view_settings.view_transform = "Standard"
sc.render.image_settings.color_mode = "RGBA"
bpy.ops.object.camera_add(); cam = bpy.context.object; cam.data.type = "ORTHO"; sc.camera = cam
bpy.ops.mesh.primitive_plane_add(size=200); hold = bpy.context.object; hold.name = "hold"; hold.is_holdout = True
def picture(name, scale, side, high, show):
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = not show(q)
    cam.data.ortho_scale = scale; t = Vector((0, 0, high)); cam.location = t + Vector((22, -26, 24)); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x = sc.render.resolution_y = side; sc.render.filepath = f"{PRE}/{name}.png"; bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(sc.render.filepath); return np.array(im.pixels[:], np.float32).reshape(side, side, 4)[::-1]
flying = lambda q: q.name.startswith("drone_lod0") or q.name.startswith("spin")
for q in bpy.data.objects: # one drone parked on its pad
    if flying(q): q.location += Vector((SPOT, -SPOT, 0.5))
C = 192
pad_icon = picture("icon_dronepad", 15.5, C, 1.2, lambda q: q.name in ("dronepad_lod0", "hold") or flying(q))
for q in bpy.data.objects:
    if flying(q): q.location -= Vector((SPOT, -SPOT, 0.5))
drone_icon = picture("icon_drone", 6.6, C, 1.0, flying)
picture("preview_pad", 15.5, 900, 1.2, lambda q: q.name in ("dronepad_lod0", "hold"))
picture("preview_drone", 6.6, 900, 1.0, flying)
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
for k, a in ((32, pad_icon), (33, drone_icon)): # cells of 192 px, five to a row
    y, x = (k // 5) * C, (k % 5) * C
    assert y + C <= H, "the sheet has no such cell"
    sheet[y:y + C, x:x + C] = a
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
