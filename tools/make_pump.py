# Builds assets/models/pump.glb (the water pump) and puts its picture into a free cell of assets/ui/icons.png.
# Run after make_buildings.py: Blender -b --factory-startup -P tools/make_pump.py -- <repo dir> <preview dir>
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
    water=material("water", (0.10, 0.42, 0.62), 0.08, 0, 0.5))

def pump():
    p = [box((7.0, 7.0, 2.45), (0, 0, 0.125 - 1.1), M["concrete"], 0.12, 2)]
    # The basin in front, with the water it has just brought up
    p += [cyl(1.75, 0.75, (-1.35, -1.35, 0.6), M["hull"], "Z", 36, 0.06), cyl(1.55, 0.06, (-1.35, -1.35, 0.96), M["water"], "Z", 36), cyl(1.79, 0.14, (-1.35, -1.35, 0.72), M["team"], "Z", 36)]
    # Pump house
    p += [box((2.6, 2.9, 2.3), (1.75, -1.45, 1.4), M["hull"], 0.22, 3), box((2.64, 2.94, 0.20), (1.75, -1.45, 2.1), M["team"], 0.03), box((1.9, 2.2, 0.22), (1.75, -1.45, 2.62), M["foil"], 0.06)]
    p += [box((0.07, 0.95, 1.6), (0.43, -1.45, 1.05), M["dark"], 0.03), box((0.08, 0.5, 0.3), (0.42, -1.45, 1.45), M["warm"], 0.02)]
    # Two motors that drive it, and the risers
    for y in (0.75, 2.35):
        p += [cyl(0.52, 1.7, (1.55, y, 0.95), M["metal"], "X", 24, 0.05), cyl(0.56, 0.22, (1.05, y, 0.95), M["stripe"], "X", 24), cyl(0.30, 0.5, (2.55, y, 0.95), M["dark"], "X", 18), box((1.5, 0.7, 0.3), (1.55, y, 0.38), M["dark"], 0.03)]
        p += [rod((0.75, y, 0.95), (-0.4, y, 0.95), 0.20, M["pipe"], 14), rod((-0.4, y, 0.95), (-0.4, y, 1.75), 0.20, M["pipe"], 14)]
    p += [rod((-0.4, 2.6, 1.75), (-0.4, -1.35, 1.75), 0.24, M["pipe"], 16), rod((-0.4, -1.35, 1.75), (-1.35, -1.35, 1.75), 0.20, M["pipe"], 14), rod((-1.35, -1.35, 1.8), (-1.35, -1.35, 1.0), 0.20, M["pipe"], 14)]
    for y in (0.0, 1.55): p += [cyl(0.31, 0.10, (-0.4, y, 1.75), M["metal"], "Y", 18)]
    p += [cyl(0.34, 0.05, (-0.4, 1.55, 2.28), M["red"], "Z", 20), rod((-0.4, 1.55, 1.8), (-0.4, 1.55, 2.28), 0.05, M["metal"], 8)]
    # Tall pressure tank
    p += [cyl(0.95, 3.5, (-2.05, 1.95, 2.0), M["hull"], "Z", 30, 0.24), cyl(0.97, 0.22, (-2.05, 1.95, 2.9), M["team"], "Z", 30), cyl(0.97, 0.07, (-2.05, 1.95, 1.1), M["metal"], "Z", 30), rod((-1.1, 1.95, 1.75), (-0.4, 1.95, 1.75), 0.16, M["pipe"], 12)]
    p += [box((0.06, 0.16, 1.7), (-2.05 + 0.96, 1.6, 2.0), M["water"], 0.01, 1), rod((-2.05, 1.95, 3.75), (-2.05, 1.95, 4.7), 0.035, M["metal"], 6), cyl(0.09, 0.14, (-2.05, 1.95, 4.75), M["red"], "Z", 10)]
    e = 3.2
    p += [q for sx in (1, -1) for sy in (1, -1) for q in (cyl(0.07, 0.7, (sx * e, sy * e, 0.6), M["dark"], "Z", 8), cyl(0.12, 0.14, (sx * e, sy * e, 1.0), M["warm"], "Z", 10))]
    return p

o = join(pump(), "pump_lod0")
m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
sc = bpy.context.scene # shade in the corners, as for the other buildings
bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 2.5; sc.render.bake.target = "VERTEX_COLORS"
at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
bpy.data.objects.remove(plane)
q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = "pump_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q # a simpler copy for the distance
m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.3; bpy.ops.object.modifier_apply(modifier="d")
print("MODEL pump", tris(o), tris(q))
export(OUT + "pump.glb")

# ---- picture for the menu ---------------------------------------------------------------
bpy.data.objects.remove(q)
M["team"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.125, 0.42, 1)
bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
w.use_nodes = True
bg = next((n for n in w.node_tree.nodes if n.type == "BACKGROUND"), None)
if bg: bg.inputs[0].default_value = (0.5, 0.42, 0.38, 1); bg.inputs[1].default_value = 0.8
sc.render.film_transparent = True; sc.cycles.samples = 48; sc.view_settings.view_transform = "Standard"; sc.render.image_settings.color_mode = "RGBA"
bpy.ops.object.camera_add(); cam = bpy.context.object; cam.data.type = "ORTHO"; sc.camera = cam
bpy.ops.mesh.primitive_plane_add(size=200); bpy.context.object.is_holdout = True
def picture(name, side):
    cam.data.ortho_scale = 10.4; t = Vector((0, 0, 1.3)); cam.location = t + Vector((-22, -26, 24)); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x = sc.render.resolution_y = side; sc.render.filepath = f"{PRE}/{name}.png"; bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(sc.render.filepath); return np.array(im.pixels[:], np.float32).reshape(side, side, 4)[::-1]
C = 192
icon = picture("icon_pump", C); picture("preview_pump", 900)
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
k = 34 # cells of 192 px, five to a row
y, x = (k // 5) * C, (k % 5) * C
assert y + C <= H, "the sheet has no such cell"
sheet[y:y + C, x:x + C] = icon
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
