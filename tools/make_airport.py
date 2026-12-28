# Builds assets/models/airport.glb: the airport (80 x 24 m: runway, apron, terminal, tower, hangar), a plane for people, one for
# cargo, and their propeller. Puts a picture of the airport into a new row of assets/ui/icons.png.
# Run after make_marina.py: Blender -b --factory-startup -P tools/make_airport.py -- <repo dir> <preview dir>
# Where things stand must agree with src/client/planes.h. Y here is -Z there.
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]
mar = open(os.path.join(argv[0], "tools/make_marina.py")).read()
exec(compile(mar.split("def marina(M)")[0], "make_marina.py", "exec"))
exec(compile(mar[mar.index("def loft("):mar.index("def boat(M)")], "make_marina.py", "exec"))
R = random.Random(47)
RUN = 6.5 # the middle of the runway
def lampdot(M, x, y, m): return [cyl(0.10, 0.14, (x, y, Z + 0.07), M["dark"], "Z", 7), ball(0.13, (x, y, Z + 0.2), M[m], 8)]

def airport(M):
    p = [box((79.0, 23.0, 5.2), (0, 0, Z - 2.6), M["concrete"], 0.08, 2), box((78.2, 22.2, 0.06), (0, 0, Z + 0.01), M["lawn"], 0), box((79.3, 23.3, 0.35), (0, 0, Z - 0.35), M["stone"], 0.02, 1)]
    for k in range(20): p += [box((0.35, 0.25, 4.8), (-38 + k * 4, s * 11.55, Z - 2.8), M["stone"], 0) for s in (1, -1)]
    for k in range(6): p += [box((0.25, 0.35, 4.8), (s * 39.55, -10 + k * 4, Z - 2.8), M["stone"], 0) for s in (1, -1)]
    # runway
    p += [box((77.0, 8.2, 0.08), (0, RUN, Z + 0.03), M["road"], 0)] + [box((76.4, 0.16, 0.05), (0, RUN + s * 3.8, Z + 0.06), M["white"], 0) for s in (1, -1)]
    p += [box((3.0, 0.26, 0.05), (-27 + k * 6, RUN, Z + 0.06), M["white"], 0) for k in range(10)]
    for s in (1, -1): p += [box((3.4, 0.42, 0.05), (s * 35.6, RUN + q, Z + 0.06), M["white"], 0) for q in (-3, -2.2, -1.4, 1.4, 2.2, 3)] + [box((2.6, 0.8, 0.05), (s * 27.0, RUN + q, Z + 0.06), M["white"], 0) for q in (-2.0, 2.0)]
    for k in range(13):
        for s in (1, -1): p += lampdot(M, -36 + k * 6, RUN + s * 4.3, "room")
    for s in (1, -1):
        for q in (-3.2, -1.6, 0, 1.6, 3.2): p += lampdot(M, s * 38.8, RUN + q, "green" if s < 0 else "redlamp")
    # apron, with the line the planes follow
    p += [box((36.0, 7.0, 0.07), (0, -1.1, Z + 0.03), M["grey"], 0)] + [box((18.0, 0.13, 0.05), (0, -1.0, Z + 0.05), M["yellow"], 0), box((0.13, 3.0, 0.05), (0, -1.0, Z + 0.05), M["yellow"], 0)]
    for k in range(7): p += [box((0.05, 6.9, 0.045), (-15 + k * 5, -1.1, Z + 0.045), M["concrete"], 0)]
    # terminal: a long hall of glass under a swept roof; its front looks at the apron
    x, y, w, d, h = 1.0, -8.2, 25.0, 5.4, 3.6; f = y + d / 2
    p += [box((w, d, h), (x, y, Z + h / 2), M["white"], 0.03, 1), box((w + 0.2, d + 0.2, 0.4), (x, y, Z + 0.2), M["concrete"], 0)]
    for s in (1, -1):
        g = y + s * d / 2
        for k in range(12): p += [box((1.75, 0.1, 2.3), (x - 11.4 + k * 2.07, g + s * 0.02, Z + 1.75), M["room" if R.random() < 0.6 else "pane"], 0)]
        p += [box((w, 0.16, 0.12), (x, g + s * 0.03, Z + 2.2), M["white"], 0), box((w + 0.1, 0.14, 0.42), (x, g + s * 0.04, Z + 3.25), M["team"], 0)]
    n = 9; rows = []
    for i in range(n): t = i / (n - 1); yy = y - 3.3 + t * 7.4; zz = Z + h + 0.05 + 1.25 * t ** 1.7 + 0.3 * math.sin(t * math.pi); rows.append([(x - w / 2 - 0.8, yy, zz), (x + w / 2 + 0.8, yy, zz)])
    p += [loft(rows, M["steel"], "roof"), loft([[(a, b, c - 0.18) for a, b, c in r] for r in rows][::-1], M["white"], "under")]
    for i in range(n - 1):
        for s in (0, 1): a, b = rows[i][s], rows[i + 1][s]; p.append(rod((a[0], a[1], a[2] - 0.09), (b[0], b[1], b[2] - 0.09), 0.13, M["white"], 6))
    for s in (0, n - 1): a, b = rows[s]; p.append(rod((a[0], a[1], a[2] - 0.09), (b[0], b[1], b[2] - 0.09), 0.13, M["white"], 6))
    p += [box((w - 0.3, 0.1, 1.05), (x, f - 0.25, Z + h + 0.5), M["pane"], 0)]
    for k in range(6): p.append(rod((x - 11.5 + k * 4.6, f + 1.0, Z), (x - 11.5 + k * 4.6, f + 1.0, Z + h + 0.95), 0.09, M["white"], 8))
    for k in (-1, 0, 1): p += [box((1.7, 0.16, 2.3), (x + k * 7.5, f + 0.06, Z + 1.15), M["door"], 0.02, 1)]
    p += [box((3.4, 0.16, 2.4), (x, y - d / 2 - 0.06, Z + 1.2), M["door"], 0.02, 1), box((4.6, 1.6, 0.14), (x, y - d / 2 - 0.4, Z + 2.65), M["slate"], 0.02, 1)]
    # tower
    a, b, t = 18.6, -8.4, 8.2
    p += [cyl(1.35, t, (a, b, Z + t / 2), M["white"], "Z", 20, 0, 1.0), cyl(1.6, 0.4, (a, b, Z + 0.2), M["concrete"], "Z", 20), cyl(1.22, 0.4, (a, b, Z + 4.4), M["team"], "Z", 20), cyl(1.2, 0.6, (a, b, Z + t + 0.2), M["white"], "Z", 12, 0, 2.0), cyl(1.95, 1.5, (a, b, Z + t + 1.2), M["room"], "Z", 12, 0, 2.2), cyl(2.35, 0.3, (a, b, Z + t + 2.05), M["slate"], "Z", 12, 0.03)]
    for k in range(12): q = (k + 0.5) * math.pi / 6; p.append(rod((a + 1.98 * math.cos(q), b + 1.98 * math.sin(q), Z + t + 0.45), (a + 2.22 * math.cos(q), b + 2.22 * math.sin(q), Z + t + 1.95), 0.06, M["white"], 5))
    p += [rod((a, b, Z + t + 2.2), (a, b, Z + t + 4.4), 0.05, M["dark"], 6), ball(0.16, (a, b, Z + t + 4.45), M["redlamp"], 10), cyl(0.5, 0.12, (a + 0.9, b, Z + t + 2.7), M["steel"], "X", 14), box((1.0, 0.1, 2.0), (a, b + 1.36, Z + 1.0), M["door"], 0)]
    # hangar: a round roof, its gate towards the apron
    a, b, w, d = -20.5, -7.0, 11.0, 8.6; n = 13
    arc = [(-w / 2 * math.cos(math.pi * i / (n - 1)), 1.7 + 3.4 * math.sin(math.pi * i / (n - 1))) for i in range(n)]
    p += [loft([[(a + u, b + s * d / 2, Z + v) for u, v in arc] for s in (-1, 1)], M["steel"], "hall")] + [box((0.16, d, 1.75), (a + s * w / 2, b, Z + 0.87), M["white"], 0) for s in (1, -1)]
    for k in range(5): yy = b - d / 2 + 0.1 + k * (d - 0.2) / 4; p += [rod((a + arc[i][0] * 1.01, yy, Z + arc[i][1] + 0.03), (a + arc[i + 1][0] * 1.01, yy, Z + arc[i + 1][1] + 0.03), 0.07, M["white"], 5) for i in range(n - 1)]
    for s, m in ((-1, "white"), (1, "dark")):
        e = b + s * (d / 2 - (0.05 if s < 0 else 0.7)); p.append(loft([[(a + u, e, Z) for u, v in arc], [(a + u, e, Z + v) for u, v in arc]], M[m], "end"))
    p += [box((w + 0.1, 0.3, 0.5), (a, b + d / 2 + 0.02, Z + 4.0), M["team"], 0)] + [box((1.9, 0.12, 3.75), (a + s * 4.3, b + d / 2 - 0.1, Z + 1.87), M["white"], 0) for s in (1, -1)]
    p += [box((7.0, 5.4, 0.07), (-21.55, 0, Z + 0.03), M["grey"], 0)]
    # fuel tanks, crates, a tug with its carts, a car park and trees
    for k in range(3): p += [cyl(0.85, 3.6, (-31.0, -5.0 - k * 2.1, Z + 1.15), M["white"], "X", 18, 0.12), cyl(0.87, 0.35, (-31.0, -5.0 - k * 2.1, Z + 1.15), M["team"], "X", 18)] + [box((0.25, 1.3, 0.6), (-31.0 + s, -5.0 - k * 2.1, Z + 0.3), M["steel"], 0) for s in (1, -1)]
    for i, (q, r, k) in enumerate(((-11.6, -3.7, 0), (-12.4, -3.8, 0), (-12.0, -3.75, 1), (-13.2, -3.7, 0), (-11.6, -4.6, 0), (-12.5, -4.7, 0))): p += crate(M, q, r, Z + 0.05 + k * 0.44, ("wood", "blue", "wood", "yellow", "blue", "wood")[i], 0.72)
    p += [box((1.5, 0.95, 0.6), (9.0, -4.2, Z + 0.5), M["yellow"], 0.06, 2), box((0.5, 0.85, 0.5), (8.6, -4.2, Z + 1.0), M["dark"], 0.03, 1)] + [box((1.5, 0.95, 0.12), (10.9 + k * 1.8, -4.2, Z + 0.45), M["steel"], 0) for k in range(2)] + [box((0.6, 0.6, 0.4), (10.9 + k * 1.8, -4.2, Z + 0.72), M[("blue", "wood")[k]], 0.02, 1) for k in range(2)]
    p += [cyl(0.2, 0.16, (q, -4.2 + s * 0.45, Z + 0.24), M["tyre"], "Y", 10) for q in (8.5, 9.5, 10.4, 11.4, 12.2, 13.2) for s in (1, -1)]
    p += [box((13.5, 7.0, 0.06), (30.0, -7.2, Z + 0.03), M["road"], 0)] + [box((0.1, 2.6, 0.05), (24.2 + k * 2.3, -9.0, Z + 0.06), M["white"], 0) for k in range(6)]
    for k, m in ((0, "blue"), (1, "barn"), (3, "white"), (4, "yellow")): p += car(M, 25.35 + k * 2.3, -9.0, m, math.pi / 2)
    for q, r in ((23.5, -1.6), (27.5, -2.0), (32.0, -1.6), (36.8, -2.4), (-36.6, -2.2), (-36.4, -9.6), (-27.4, -1.4)): p += tree(M, q, r, 2.9, 0.85)
    for q in (-14.5, 15.0, 23.0, 37.4): p += lamp(M, q, -4.9 if q < 20 else -4.0)
    p += [rod((-34.0, 1.2, Z), (-34.0, 1.2, Z + 2.6), 0.05, M["white"], 6), cyl(0.26, 1.3, (-33.3, 1.2, Z + 2.5), M["orange"], "X", 10, 0, 0.12)] # a windsock
    return p

# x along the body, half its width, its bottom and its top
BODY = [(-5.6, 0.06, 1.95, 2.15), (-4.6, 0.30, 1.45, 2.25), (-3.0, 0.68, 0.92, 2.32), (-1.5, 0.82, 0.70, 2.35), (2.2, 0.82, 0.70, 2.35), (3.5, 0.76, 0.76, 2.30), (4.4, 0.56, 0.90, 1.95), (5.0, 0.30, 1.08, 1.62), (5.3, 0.04, 1.30, 1.36)]
def ringof(x, b, lo, hi, n=16): m, h = (lo + hi) / 2, (hi - lo) / 2; return [(x, b * math.cos(2 * math.pi * k / n), m + h * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
def wing(M, root, tip, thick, mat): # root, tip: (x front, x back, y, z)
    rows = []
    for a, b, y, z in (root, tip):
        t = thick * (a - b); rows.append([(a, y, z), (a - 0.25 * (a - b), y, z + t), (b, y, z), (a - 0.3 * (a - b), y, z - t * 0.45), (a, y, z)])
    return [loft(rows, mat, "wing"), loft([[rows[1][0], rows[1][1]], [rows[1][3], rows[1][2]]], mat, "tip")]
def craft(M, cargo): # its nose is +X, its wheels stand on 0
    p = [loft([ringof(*s) for s in BODY], M["white"], "body")]
    band = lambda x0, x1, m, z, h: [box((x1 - x0, 0.05, h), ((x0 + x1) / 2, s * 0.815, z), M[m], 0) for s in (1, -1)]
    p += band(-2.2, 3.0, "team", 1.32, 0.22)
    if cargo: p += [box((1.5, 0.05, 0.8), (-0.9, s * 0.81, 1.55), M["yellow"], 0) for s in (1, -1)] + [box((2.6, 1.2, 0.06), (-3.2, 0, 1.06), M["grey"], 0, 1, (0, 0.33, 0))]
    else: p += [box((0.34, 0.05, 0.34), (-2.0 + k * 0.62, s * 0.805, 1.72), M["room"], 0.02, 1) for k in range(8) for s in (1, -1)] + [box((0.6, 0.05, 1.2), (3.15, 0.79, 1.45), M["steel"], 0)]
    p += [box((0.5, 1.05, 0.42), (3.72, 0, 2.02), M["glass"], 0.10, 2, (0, 0.45, 0))]
    for s in (1, -1):
        p += wing(M, (1.5, -0.7, 0, 2.38), (1.05, -0.35, s * 5.2, 2.52), 0.09, M["white"])
        p += [box((1.2, 0.5, 0.05), (0.33, s * 4.95, 2.56), M["team"], 0), ball(0.08, (1.0, s * 5.2, 2.52), M["green" if s < 0 else "redlamp"], 8)]
        p += [cyl(0.36, 2.0, (1.25, s * 2.1, 2.28), M["white"], "X", 14, 0.08, 0.30), cyl(0.31, 0.12, (2.27, s * 2.1, 2.28), M["dark"], "X", 14), rod((0.4, s * 2.35, 2.05), (0.0, s * 2.35, 1.95), 0.07, M["dark"], 7)]
        p += [cyl(0.27, 0.2, (0.1, s * 1.05, 0.27), M["tyre"], "Y", 14), rod((0.1, s * 1.05, 0.3), (0.2, s * 0.65, 0.95), 0.07, M["steel"], 6), box((1.3, 0.42, 0.4), (0.1, s * 0.78, 0.86), M["white"], 0.12, 2)]
        p += wing(M, (-4.55, -5.5, 0, 3.72), (-4.85, -5.5, s * 1.9, 3.74), 0.07, M["white"])
        p.append(loft([[(-3.6, 0, 2.25), (-3.9, s * 0.09, 2.2), (-5.4, 0, 2.1)], [(-4.75, 0, 3.8), (-4.95, s * 0.07, 3.8), (-5.6, 0, 3.8)]], M["team"], "fin"))
    p += [cyl(0.2, 0.16, (3.6, 0, 0.2), M["tyre"], "Y", 12), rod((3.6, 0, 0.2), (3.55, 0, 0.9), 0.06, M["steel"], 6), ball(0.11, (4.75, 0, 1.08), M["room"], 8)]
    return p
def plane(M): return craft(M, False)
def cargo_plane(M): return craft(M, True)
def propeller(M): # turns round X
    p = [cyl(0.14, 0.34, (0.1, 0, 0), M["steel"], "X", 12, 0, 0.03)]
    for k in range(4): a = k * math.pi / 2; c, s = math.cos(a), math.sin(a); p.append(box((0.04, 0.16, 0.84), (0.02, -s * 0.5, c * 0.5), M["dark"], 0, 1, (a, 0, 0)))
    return p

C, cells = 192, {}
reset(); M = sea(more(city_mats())); made = []
for f in (airport, plane, cargo_plane, propeller):
    o = join(f(M), f.__name__ + "_lod0"); made.append((f.__name__, o)); triangles(o)
shade([made[0][1]], 2.5, 0.5)
for n, o in made[1:]:
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    for c in at.data: c.color = (1, 1, 1, 1)
far = []
for n, o in made:
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.45; bpy.ops.object.modifier_apply(modifier="d"); far.append(q)
    print("MODEL", n, tris(o), tris(q), "height", round(max(v.co.z for v in o.data.vertices), 1), "reach", [round(max(abs(v.co[k]) for v in o.data.vertices), 2) for k in range(2)])
export(OUT + "airport.glb")
for q in far: bpy.data.objects.remove(q)
sc, cam = scene_for(None, 0)
bpy.ops.mesh.primitive_plane_add(size=300); hold = bpy.context.object; hold.is_holdout = True
def only(*names):
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = q.name not in names
only("airport_lod0", hold.name)
picture(sc, cam, "airport", 1200, (0, 0, 2), 72, (40, 52, 46)); picture(sc, cam, "airport_near", 1100, (4, -4, 2), 34, (20, 40, 26)); picture(sc, cam, "airport_back", 900, (-6, -4, 2), 50, (-22, -40, 26))
# the picture for the menu: the middle of it, with a plane on the apron
pl = bpy.data.objects["plane_lod0"]; pl.location = (0, -0.6, Z); only("airport_lod0", "plane_lod0", hold.name)
cells[45] = picture(sc, cam, "icon_airport", C, (4, -3.4, 2.4), 27, (18, 34, 24)); pl.location = (0, 0, 0)
for n in ("plane", "cargo_plane"): only(n + "_lod0"); picture(sc, cam, n, 800, (0, 0, 1.8), 12, (13, -11, 7)); picture(sc, cam, n + "_back", 600, (0, 0, 1.8), 12, (-11, 12, 7))
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
need = (max(cells) // 5 + 1) * C
if H < need: sheet = np.concatenate([sheet, np.zeros((need - H, W, 4), np.float32)]); H = need
for k, pic in cells.items():
    y, x = (k // 5) * C, (k % 5) * C
    sheet[y:y + C, x:x + C] = pic
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
