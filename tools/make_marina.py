# Builds assets/models/marina.glb: the marina with its boathouse, a piece of its jetty (laid end to end out into the lake), the head of
# the jetty, and a fishing boat. Puts pictures of the marina and the boat into free cells of assets/ui/icons.png.
# Run after make_modern.py: Blender -b --factory-startup -P tools/make_marina.py -- <repo dir> <preview dir>
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]
src = open(os.path.join(argv[0], "tools/make_modern.py")).read()
exec(compile(src.split("def city_lander")[0], "make_modern.py", "exec"))
exec(compile(src[src.index("def shade("):src.index("C, cells = 192, {}")], "make_modern.py", "exec"))
R = random.Random(31)
def sea(M):
    M.update(hullblue=material("hullblue", (0.045, 0.16, 0.24), 0.45), plank=material("plank", (0.33, 0.21, 0.12), 0.85), pile=material("pile", (0.12, 0.085, 0.06), 0.95), net=material("net", (0.08, 0.26, 0.22), 0.95),
        orange=material("orange", (0.85, 0.22, 0.03), 0.6), rope=material("rope", (0.55, 0.46, 0.30), 0.95), green=material("greenlamp", (0.1, 0.9, 0.35), 0.4, 0, 3.0), redlamp=material("redlamp", (1.0, 0.10, 0.06), 0.4, 0, 3.0))
    return M
def buoy(M, x, y, z, m="orange"): return [ball(0.17, (x, y, z), M[m], 12)]
def crate(M, x, y, z, m="wood", s=0.62): return [box((s, s, s * 0.6), (x, y, z + s * 0.3), M[m], 0.02, 1), box((s * 0.86, s * 0.86, 0.04), (x, y, z + s * 0.6), M["steel"], 0)]

def marina(M): # the front is +X, where the lake is
    p = yard(M, 12, "plank")
    for k in range(12): p.append(box((10.0, 0.035, 0.03), (0, -4.7 + k * 0.85, Z + 0.045), M["pile"], 0))
    x, y, w, d, h = -1.4, 1.5, 6.6, 5.4, 3.3 # the boathouse, its ridge towards the water
    for s in (1, -1): p += [box((w, 0.16, h), (x, y + s * d / 2, Z + h / 2), M["hullblue"], 0.01, 1), box((w + 0.05, 0.2, 0.35), (x, y + s * d / 2, Z + 0.17), M["concrete"], 0)] + [box((0.05, 0.2, h - 0.3), (x - w / 2 + 0.55 + k * 0.92, y + s * d / 2, Z + h / 2), M["white"], 0) for k in range(7)]
    p += [box((0.16, d, h), (x - w / 2, y, Z + h / 2), M["hullblue"], 0.01, 1)]
    f = x + w / 2
    for s in (1, -1): p += [box((0.18, 0.7, h), (f, y + s * (d / 2 - 0.35), Z + h / 2), M["hullblue"], 0, 1), box((0.24, 0.14, 2.7), (f + 0.02, y + s * (d / 2 - 0.75), Z + 1.35), M["white"], 0)]
    p += [box((0.18, d, 0.6), (f, y, Z + h - 0.3), M["hullblue"], 0), box((0.24, d - 1.3, 0.16), (f + 0.02, y, Z + 2.7), M["white"], 0), box((0.12, d - 1.5, 2.6), (f - 2.6, y, Z + 1.3), M["dark"], 0)]
    g = prism(d + 0.7, w + 0.8, 1.9, (0, 0, 0), M["slate"]); g.rotation_euler = (0, 0, math.pi / 2); g.location = (x, y, Z + h); p.append(g)
    g = prism(d - 0.02, w + 0.86, 1.62, (0, 0, 0), M["white"]); g.rotation_euler = (0, 0, math.pi / 2); g.location = (x, y, Z + h - 0.01); p.append(g)
    p += [cyl(0.52, 0.08, (f + 0.42, y, Z + h + 0.72), M["team"], "X", 22), cyl(0.36, 0.1, (f + 0.43, y, Z + h + 0.72), M["white"], "X", 22), box((0.12, 0.09, 0.62), (f + 0.45, y, Z + h + 0.72), M["team"], 0), box((0.12, 0.4, 0.09), (f + 0.45, y, Z + h + 0.55), M["team"], 0)] # a sign with an anchor
    p += [box((0.3, 0.34, 0.2), (f + 0.2, y, Z + 2.98), M["room"], 0.02, 1)]
    for q in (-2.2, -0.4, 1.4): p += window(M, (x + q, y - d / 2 - 0.08, Z + 1.75), "-y", 0.9, 0.9) + window(M, (x + q, y + d / 2 + 0.08, Z + 1.75), "+y", 0.9, 0.9)
    # inside: a small boat being mended
    p += [box((2.0, 0.9, 0.5), (f - 1.3, y, Z + 0.75), M["white"], 0.12, 2), box((1.7, 0.6, 0.1), (f - 1.3, y, Z + 1.0), M["wood"], 0)] + [box((0.1, 1.2, 0.5), (f - 1.3 + k, y, Z + 0.25), M["wood"], 0) for k in (-0.6, 0.6)]
    # the slipway
    p += [box((3.0, 0.14, 0.12), (f + 1.6, y + s * 0.7, Z + 0.08), M["steel"], 0) for s in (1, -1)]
    # the fish hall beside it
    a, b = -2.4, -3.35
    p += [box((4.4, 2.6, 2.4), (a, b, Z + 1.2), M["white"], 0.02, 1), box((4.7, 3.0, 0.16), (a, b, Z + 2.48), M["slate"], 0.02, 1), box((4.45, 2.65, 0.28), (a, b, Z + 2.2), M["team"], 0)]
    p += roller(M, a + 2.2, b, 1.6, 1.8) + window(M, (a - 0.9, b - 1.3, Z + 1.3), "-y", 1.1, 0.8) + window(M, (a + 0.9, b - 1.3, Z + 1.3), "-y", 1.1, 0.8)
    p += [box((1.1, 0.8, 0.6), (a - 0.8, b, Z + 2.85), M["steel"], 0.03, 1), cyl(0.28, 0.08, (a - 0.8, b, Z + 3.18), M["dark"], "Z", 14)]
    for i, (q, r, k) in enumerate(((1.6, -4.4, 0), (2.3, -4.5, 0), (1.95, -4.45, 1), (1.6, -3.6, 0), (3.1, -4.3, 0))): p += crate(M, q, r, Z + 0.05 + k * 0.42, ("wood", "blue", "wood", "yellow", "blue")[i])
    # a rack with nets that dry
    for q in (1.4, 4.7): p.append(rod((q, -2.3, Z), (q, -2.3, Z + 1.9), 0.06, M["wood"], 7))
    p += [rod((1.3, -2.3, Z + 1.85), (4.8, -2.3, Z + 1.85), 0.05, M["wood"], 7)]
    for i in range(15): q = 1.55 + i * 0.215; hh = 1.05 + 0.35 * math.sin(i * 0.9) ** 2; p.append(box((0.17, 0.05 + 0.05 * (i % 3), hh), (q, -2.3 + 0.04 * (-1) ** i, Z + 1.85 - hh / 2), M["net"], 0))
    for i in range(6): p += buoy(M, 1.7 + i * 0.55, -2.18, Z + 0.62 + 0.1 * (i % 2))
    # a crane by the water
    p += [cyl(0.42, 0.3, (4.5, 4.4, Z + 0.15), M["concrete"], "Z", 16), cyl(0.2, 3.0, (4.5, 4.4, Z + 1.7), M["yellow"], "Z", 12), rod((4.5, 4.4, Z + 3.1), (5.7, 2.2, Z + 3.7), 0.11, M["yellow"], 8), rod((4.5, 4.4, Z + 2.0), (5.1, 3.3, Z + 3.35), 0.06, M["steel"], 6), rod((5.7, 2.2, Z + 3.7), (5.7, 2.2, Z + 1.8), 0.02, M["dark"], 5), box((0.16, 0.16, 0.24), (5.7, 2.2, Z + 1.7), M["dark"], 0)]
    p += [rod((-5.1, 5.1, Z), (-5.1, 5.1, Z + 6.0), 0.05, M["white"], 8), box((0.03, 1.2, 0.7), (-5.1, 4.45, Z + 5.55), M["team"], 0)]
    for y1 in (-5.1, 5.1): p += lamp(M, 5.0, y1)
    for q in (-3.6, -1.2, 3.4): p += [cyl(0.15, 0.5, (5.3, q, Z + 0.25), M["dark"], "Z", 10, 0, 0.19)]
    return p
def deck(M, w=2.3, piles=(0.0,)): # 2 m along X; its top is at 0
    p = [box((0.36, w, 0.09), (-0.8 + k * 0.4, 0, -0.045), M["plank"], 0.01, 1) for k in range(5)] + [box((2.02, 0.16, 0.2), (0, s * (w / 2 - 0.25), -0.19), M["pile"], 0) for s in (1, -1)]
    for q in piles:
        for s in (1, -1): p += [cyl(0.13, 4.6, (q, s * (w / 2 - 0.02), -1.95), M["pile"], "Z", 9)]
    return p
def jetty(M): return deck(M)
def jetty_head(M): # its lamp and its bollards; X is still the way out
    return deck(M, 3.4, (-0.7, 0.7)) + fittings(M)
def fittings(M):
    p = [rod((0.75, 0, 0), (0.75, 0, 2.7), 0.06, M["dark"], 7), ball(0.18, (0.75, 0, 2.8), M["room"], 12)]
    for s in (1, -1): p += [cyl(0.13, 0.42, (-0.5, s * 1.45, 0.2), M["dark"], "Z", 10, 0, 0.17), cyl(0.24, 0.1, (0.3, s * 1.2, 0.05), M["rope"], "Z", 14), cyl(0.30, 0.1, (0.95, s * 1.45, -0.35), M["tyre"], "X", 14)]
    return p + crate(M, -0.55, 0.55, 0, "blue", 0.5)

ST = [(-3.4, 1.00, 0.55, 0.80), (-2.6, 1.14, 0.62, 0.78), (-1.0, 1.24, 0.66, 0.80), (0.6, 1.20, 0.66, 0.90), (1.9, 0.92, 0.60, 1.06), (2.9, 0.48, 0.44, 1.24), (3.6, 0.05, 0.10, 1.42)] # x, half its width, draught, height of the side
def loft(rows, mat, name): # each row: points from one side to the other
    n = len(rows[0]); v = [q for r in rows for q in r]; f = [(i * n + k, (i + 1) * n + k, (i + 1) * n + k + 1, i * n + k + 1) for i in range(len(rows) - 1) for k in range(n - 1)]
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT")
    return finish(o, mat, 0, 1, False)
def boat(M): # its bow is +X, the water at 0
    p = []
    under = [[(x, b, 0.16), (x, b * 0.80, -k * 0.55), (x, 0.03, -k), (x, -0.03, -k), (x, -b * 0.80, -k * 0.55), (x, -b, 0.16)] for x, b, k, h in ST]
    p.append(loft(under, M["barn"], "under"))
    for s in (1, -1):
        p.append(loft([[(x, s * b, 0.16), (x, s * b * 1.03, h - 0.24)] for x, b, k, h in ST], M["white"], "side"))
        p.append(loft([[(x, s * b * 1.03, h - 0.24), (x, s * (b * 1.05 + 0.02), h), (x, s * max(0.0, b * 1.05 - 0.09), h), (x, s * max(0.0, b * 0.98 - 0.09), 0.34)] for x, b, k, h in ST], M["team"], "rail"))
    x, b, k, h = ST[0]
    p += [box((0.1, 2 * b * 1.02, h - 0.1), (x + 0.02, 0, 0.1 + (h - 0.1) / 2), M["white"], 0), box((0.12, 2 * b * 1.04, 0.24), (x + 0.02, 0, h - 0.12), M["team"], 0), box((0.1, 2 * b * 0.8, 0.5), (x + 0.03, 0, -0.1), M["barn"], 0)]
    p.append(loft([[(x, b * 0.98, 0.36), (x, -b * 0.98, 0.36)] for x, b, k, h in ST], M["plank"], "deck"))
    # wheelhouse
    p += [box((1.55, 1.45, 1.55), (0.75, 0, 1.12), M["white"], 0.05, 2), box((1.85, 1.75, 0.10), (0.75, 0, 1.94), M["hullblue"], 0.03, 1), box((0.05, 1.2, 0.5), (1.53, 0, 1.45), M["pane"], 0), box((0.05, 0.6, 1.2), (-0.03, 0.25, 1.0), M["door"], 0)] + [box((1.0, 0.05, 0.45), (0.8, s * 0.73, 1.45), M["room"], 0) for s in (1, -1)]
    # mast with its boom, lamps
    p += [rod((0.2, 0, 1.95), (0.2, 0, 4.1), 0.05, M["wood"], 8), rod((0.15, 0, 2.3), (-2.7, 0, 3.0), 0.045, M["wood"], 7), rod((0.2, 0, 4.0), (-2.7, 0, 3.0), 0.014, M["dark"], 4), rod((0.2, 0, 4.0), (3.4, 0, 1.4), 0.014, M["dark"], 4), ball(0.10, (0.2, 0, 4.15), M["room"], 10), ball(0.075, (1.45, 0.75, 2.05), M["green"], 8), ball(0.075, (1.45, -0.75, 2.05), M["redlamp"], 8)]
    p += [box((0.03, 0.62, 0.36), (0.2, 0.33, 3.75), M["team"], 0)]
    # the net on its drum, and the catch
    p += [cyl(0.38, 1.35, (-2.75, 0, 0.88), M["net"], "Y", 16, 0.05), cyl(0.44, 0.06, (-2.75, 0.7, 0.88), M["steel"], "Y", 16), cyl(0.44, 0.06, (-2.75, -0.7, 0.88), M["steel"], "Y", 16)]
    for i, (q, r) in enumerate(((-1.75, 0.55), (-1.75, -0.1), (-1.1, 0.6))): p += crate(M, q, r, 0.36, ("blue", "wood", "yellow")[i], 0.5)
    for q in (-2.0, -0.9): p += [cyl(0.2, 0.12, (q, -1.27, 0.55), M["tyre"], "Y", 12), cyl(0.2, 0.12, (q, 1.27, 0.55), M["tyre"], "Y", 12)]
    p += buoy(M, 2.2, 0.25, 0.55) + buoy(M, 2.5, -0.15, 0.55) + [cyl(0.2, 0.06, (0.75, -0.76, 0.95), M["orange"], "Y", 16)]
    return p

C, cells = 192, {}
reset(); M = sea(more(city_mats())); made = []
for f in (marina, jetty, jetty_head, boat):
    o = join(f(M), f.__name__ + "_lod0"); made.append((f.__name__, o)); triangles(o)
shade([o for n, o in made if n == "marina"], 2.5, 0.5)
for n, o in made: # these stand in the water, so nothing darkens them from below
    if n != "marina":
        at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
        for i, l in enumerate(o.data.loops): k = 0.62 if o.data.vertices[l.vertex_index].co.z < -0.2 else 1.0; at.data[i].color = (k, k, k, 1)
far = []
for n, o in made:
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.4; bpy.ops.object.modifier_apply(modifier="d"); far.append(q)
    print("MODEL", n, tris(o), tris(q), "height", round(max(v.co.z for v in o.data.vertices), 1), "reach", round(max(max(abs(v.co.x), abs(v.co.y)) for v in o.data.vertices), 2))
export(OUT + "marina.glb")
for q in far: bpy.data.objects.remove(q)
sc, cam = scene_for(None, 0)
bpy.ops.mesh.primitive_plane_add(size=200); hold = bpy.context.object; hold.is_holdout = True
def only(*names):
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = q.name not in names
view = (26, -22, 22) # its front is the water side
only("marina_lod0", hold.name); picture(sc, cam, "marina", 900, (0, 0, 2.0), 18, view); cells[44] = picture(sc, cam, "icon_marina", C, (0, 0, 1.9), 17, view)
only("boat_lod0"); picture(sc, cam, "boat", 900, (0, 0, 1.5), 9.5, (9, -12, 7)); picture(sc, cam, "boat_back", 700, (0, 0, 1.5), 9.5, (-10, 9, 6))
only("jetty_lod0"); picture(sc, cam, "jetty", 500, (0, 0, -1), 6, (9, -12, 7)); only("jetty_head_lod0"); picture(sc, cam, "jetty_head", 500, (0, 0, 0), 8, (9, -12, 7))
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
for k, pic in cells.items():
    y, x = (k // 5) * C, (k % 5) * C
    assert y + C <= H, "the sheet has no such cell"
    sheet[y:y + C, x:x + C] = pic
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
