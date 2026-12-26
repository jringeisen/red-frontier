# Renders the app icon from the game's own rover: packaging/icon.png (1024 px, the shape macOS expects).
# Run: Blender -b --factory-startup -P tools/make_icon.py -- <repo dir> [size] [output]
import bpy, math, sys
import numpy as np
from mathutils import Vector, noise
args = sys.argv[sys.argv.index("--") + 1:]
SIZE = int(args[1]) if len(args) > 1 else 1024
OUT = args[2] if len(args) > 2 else args[0] + "/packaging/icon.png"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=args[0] + "/assets/models/rover.glb")

for o in bpy.data.objects:
    if o.type == "MESH" and ("lod1" in o.name.lower() or "lod2" in o.name.lower() or "far" in o.name.lower()): o.hide_render = True


def shade(name, color, rough=0.9, emit=0.0):
    m = bpy.data.materials.new(name)
    if not m.node_tree: m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = b.inputs["Emission Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough; b.inputs["Emission Strength"].default_value = emit
    return m
for m in bpy.data.materials:
    if m.name.startswith("team") and m.node_tree:
        b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        for l in list(b.inputs["Base Color"].links): m.node_tree.links.remove(l)
        b.inputs["Base Color"].default_value = (0.03, 0.22, 0.75, 1)

# Ground: rolling dunes, flat under the rover
bpy.ops.mesh.primitive_grid_add(x_subdivisions=260, y_subdivisions=260, size=160)
g = bpy.context.object
for v in g.data.vertices:
    p = v.co; d = math.hypot(p.x, p.y); k = min(1, max(0, (d - 5) / 20))
    p.z = k * (2.6 * noise.noise(Vector((p.x * 0.045, p.y * 0.045, 3))) + 0.8 * noise.noise(Vector((p.x * 0.13, p.y * 0.13, 9)))) + 0.05 * noise.noise(Vector((p.x * 0.9, p.y * 0.9, 1)))
for f in g.data.polygons: f.use_smooth = True
g.data.materials.append(shade("dust", (0.52, 0.13, 0.045)))

sc = bpy.context.scene
bpy.ops.object.camera_add(location=(7.9, -7.7, 2.9)); cam = bpy.context.object; cam.data.lens = 62; sc.camera = cam
cam.rotation_euler = (Vector((0, 0, 1.75)) - cam.location).to_track_quat("-Z", "Y").to_euler()
# A big pale sun low behind the rover
fwd = Vector((-0.715, 0.70, 0)); right = Vector((0.70, 0.715, 0))
bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=48, radius=25, location=fwd * 200 - right * 4 + Vector((0, 0, 17)))
sun = bpy.context.object; sun.data.materials.append(shade("sun", (1.0, 0.70, 0.36), 1, 1.0)); sun.visible_diffuse = sun.visible_glossy = sun.visible_shadow = False
bpy.ops.object.light_add(type="SUN", rotation=(0.85, 0.10, 0.75)); key = bpy.context.object.data; key.energy = 4.2; key.color = (1, 0.90, 0.78); key.angle = 0.03
w = bpy.data.worlds.new("w"); sc.world = w
if not w.node_tree: w.use_nodes = True
n, l = w.node_tree.nodes, w.node_tree.links
bg = next(x for x in n if x.type == "BACKGROUND"); co = n.new("ShaderNodeTexCoord"); sp = n.new("ShaderNodeSeparateXYZ"); ra = n.new("ShaderNodeValToRGB")
ra.color_ramp.elements[0].position = 0.0; ra.color_ramp.elements[0].color = (0.98, 0.42, 0.16, 1)
ra.color_ramp.elements[1].position = 0.30; ra.color_ramp.elements[1].color = (0.30, 0.055, 0.045, 1)
l.new(co.outputs["Generated"], sp.inputs[0]); l.new(sp.outputs["Z"], ra.inputs[0]); l.new(ra.outputs[0], bg.inputs["Color"]); bg.inputs["Strength"].default_value = 0.9

sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 48; sc.cycles.use_denoising = True
sc.view_settings.view_transform = "Standard"
inner = round(SIZE * 824 / 1024)
sc.render.resolution_x = sc.render.resolution_y = inner; sc.render.image_settings.file_format = "PNG"; sc.render.filepath = OUT + ".raw.png"
bpy.ops.render.render(write_still=True)

# Cut to the rounded square and give it a soft shadow
im = bpy.data.images.load(OUT + ".raw.png"); a = np.array(im.pixels[:], np.float32).reshape(inner, inner, 4)[::-1]
c = (np.arange(SIZE) + 0.5) / SIZE * 1024 - 512; xx, yy = np.meshgrid(c, c)
def shape(dy, soft): # 1 inside the rounded square of 824, falling to 0 over `soft`
    r = 185; qx = np.abs(xx) - (412 - r); qy = np.abs(yy - dy) - (412 - r)
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    return np.clip(0.5 - d / soft, 0, 1)
mask = shape(0, 1024 / SIZE); shadow = shape(10, 44) ** 1.6 * 0.38
rgb = np.zeros((SIZE, SIZE, 3), np.float32); o = (SIZE - inner) // 2; rgb[o:o + inner, o:o + inner] = a[..., :3]
alpha = mask + shadow * (1 - mask); out = np.dstack([rgb * (mask / np.maximum(alpha, 1e-6))[..., None], alpha])
res = bpy.data.images.new("icon", SIZE, SIZE, alpha=True); res.pixels = out[::-1].astype(np.float32).ravel().tolist()
res.filepath_raw = OUT; res.file_format = "PNG"; res.save()
import os; os.remove(OUT + ".raw.png")
