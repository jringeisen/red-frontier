# Builds the interface font atlas from Inter (SIL OFL 1.1, shipped with Blender).
# Run:  Blender -b --factory-startup -P tools/make_font.py -- <repo dir>
import bpy, sys, os, glob
import numpy as np
repo = sys.argv[sys.argv.index("--") + 1]
path = glob.glob(os.path.join(bpy.utils.resource_path("LOCAL"), "datafiles/fonts/Inter.woff2"))[0]
bpy.ops.wm.read_factory_settings(use_empty=True)
font = bpy.data.fonts.load(path)
PX, SS, PAD, W = 48, 4, 4, 1024
CHARS = [chr(c) for c in range(32, 127)] + ["·", "–", "×", "°"]
cu = bpy.data.curves.new("t", "FONT"); cu.font = font; cu.size = 1.0; cu.resolution_u = 8
ob = bpy.data.objects.new("t", cu); bpy.context.collection.objects.link(ob)

def geo(text):
    cu.body = text; bpy.context.view_layer.update()
    me = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); me.calc_loop_triangles()
    v = np.array([x.co[:2] for x in me.vertices]).reshape(-1, 2)
    t = np.array([x.vertices[:] for x in me.loop_triangles], int).reshape(-1, 3)
    ob.to_mesh_clear(); return v, t
def width(text): v, _ = geo(text); return v[:, 0].max() - v[:, 0].min()

base = width("HH"); atlas = np.zeros((W, W), np.float32); x = y = PAD; row = 0; lines = []
for ch in CHARS:
    adv = width("H" + ch + "H") - base
    v, t = geo(ch) if ch != " " else (np.zeros((0, 2)), [])
    if len(v) == 0:
        lines.append(f"{ord(ch)} 0 0 0 0 0 0 {adv * PX:.3f}"); continue
    lo = np.floor(v.min(0) * PX) - 1; hi = np.ceil(v.max(0) * PX) + 1; w, h = (hi - lo).astype(int)
    if x + w + PAD > W: x = PAD; y += row + PAD; row = 0
    img = np.zeros((h * SS, w * SS), bool)
    gy, gx = np.mgrid[0:h * SS, 0:w * SS]; gx = (gx + 0.5) / SS + lo[0]; gy = (gy + 0.5) / SS + lo[1]
    for a, b, c in t:
        p = v[[a, b, c]] * PX
        e = [(p[(i + 1) % 3][0] - p[i][0]) * (gy - p[i][1]) - (p[(i + 1) % 3][1] - p[i][1]) * (gx - p[i][0]) for i in range(3)]
        img |= ((e[0] >= 0) & (e[1] >= 0) & (e[2] >= 0)) | ((e[0] <= 0) & (e[1] <= 0) & (e[2] <= 0))
    g = img.reshape(h, SS, w, SS).mean((1, 3))[::-1] # top row first
    atlas[y:y + h, x:x + w] = g
    # x y w h in the atlas, then offset of the top-left corner from pen/baseline (y down), then advance
    lines.append(f"{ord(ch)} {x} {y} {w} {h} {lo[0]:.0f} {-hi[1]:.0f} {adv * PX:.3f}")
    x += w + PAD; row = max(row, h)
H = 512; assert y + row < H, y + row
out = np.ones((H, W, 4), np.float32); out[..., 3] = 1; out[..., :3] = atlas[:H, :, None]
im = bpy.data.images.new("f", W, H, alpha=False); im.colorspace_settings.name = "Non-Color"
im.pixels = out[::-1].ravel(); os.makedirs(repo + "/assets/ui", exist_ok=True)
im.filepath_raw = repo + "/assets/ui/font.png"; im.file_format = "PNG"; im.save()
open(repo + "/assets/ui/font.txt", "w").write(f"size {PX}\n" + "\n".join(lines) + "\n"); print("FONT ok", len(lines), y + row)
