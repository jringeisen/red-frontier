# Builds what replaces domes and space suits once the air can be breathed: assets/models/city.glb (three kinds of homes on
# the plot of a dome) and assets/models/people.glb (two people in everyday clothes), and puts a picture of the homes into
# a free cell of assets/ui/icons.png.
# Run after make_buildings.py: Blender -b --factory-startup -P tools/make_city.py -- <repo dir> <preview dir>
import bpy, math, random, sys, os
import numpy as np
argv = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["", "--", argv[0], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_models.py")).read(), "make_models.py", "exec"))
PRE = argv[1]
os.makedirs(PRE, exist_ok=True)
R = random.Random(11)

def city_mats():
    M = mats()
    M.update(
        concrete=material("concrete", (0.40, 0.39, 0.37), 0.92),
        path=material("path", (0.52, 0.49, 0.44), 0.9),
        road=material("road", (0.085, 0.085, 0.09), 0.9),
        lawn=material("lawn", (0.13, 0.27, 0.06), 0.95),
        hedge=material("hedge", (0.06, 0.17, 0.04), 0.95),
        leaf=material("leaf", (0.065, 0.19, 0.035), 0.9),
        bark=material("bark", (0.13, 0.08, 0.05), 0.9),
        white=material("white", (0.78, 0.76, 0.71), 0.75),
        cream=material("cream", (0.70, 0.58, 0.40), 0.8),
        brick=material("brick", (0.40, 0.13, 0.075), 0.88),
        sand=material("sand", (0.55, 0.38, 0.24), 0.85),
        blue=material("blue", (0.20, 0.32, 0.42), 0.8),
        tile=material("tile", (0.30, 0.085, 0.045), 0.8),
        slate=material("slate", (0.075, 0.085, 0.10), 0.7),
        wood=material("wood", (0.26, 0.13, 0.06), 0.7),
        door=material("door", (0.10, 0.17, 0.14), 0.5),
        pane=material("pane2", (0.05, 0.085, 0.12), 0.08),
        room=material("room", (0.62, 0.40, 0.20), 0.35, 0, 2.6),       # a window with somebody at home: lit after dark
        flower=material("flower", (0.75, 0.12, 0.16), 0.8),
        flower2=material("flower2", (0.85, 0.62, 0.10), 0.8))
    return M

Z = 0.3 # top of the plot
def plot(M, ground="lawn"): # as large as the slab of a dome, with a pavement round it
    return [box((15.0, 15.0, 2.5), (0, 0, Z - 1.25), M["concrete"], 0.10, 2), box((13.0, 13.0, 0.08), (0, 0, Z + 0.02), M[ground], 0)]
def prism(w, d, h, loc, mat, over=0.0): # a gabled roof, its ridge along Y
    x, y, z = loc; a, b = w / 2 + over, d / 2 + over
    me = bpy.data.meshes.new("roof")
    me.from_pydata([(-a, -b, 0), (a, -b, 0), (a, b, 0), (-a, b, 0), (0, -b, h), (0, b, h)], [], [(0, 3, 2, 1), (0, 1, 4), (2, 3, 5), (1, 2, 5, 4), (3, 0, 4, 5)])
    o = bpy.data.objects.new("roof", me); bpy.context.scene.collection.objects.link(o); o.location = (x, y, z)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    return finish(o, mat, 0, 1, False)
def window(M, at, face, w=0.9, h=1.1, frame="white"): # face: "+x", "-x", "+y", "-y"
    x, y, z = at; s = 1 if face[0] == "+" else -1; m = M["room"] if R.random() < 0.55 else M["pane"]
    if face[1] == "x": return [box((0.08, w + 0.16, h + 0.16), (x + s * 0.02, y, z), M[frame], 0), box((0.08, w, h), (x + s * 0.05, y, z), m, 0), box((0.09, 0.05, h), (x + s * 0.055, y, z), M[frame], 0), box((0.16, w + 0.24, 0.06), (x + s * 0.07, y, z - h / 2 - 0.10), M[frame], 0)]
    return [box((w + 0.16, 0.08, h + 0.16), (x, y + s * 0.02, z), M[frame], 0), box((w, 0.08, h), (x, y + s * 0.05, z), m, 0), box((0.05, 0.09, h), (x, y + s * 0.055, z), M[frame], 0), box((w + 0.24, 0.16, 0.06), (x, y + s * 0.07, z - h / 2 - 0.10), M[frame], 0)]
def tree(M, x, y, h=3.4, r=1.15):
    p = [cyl(0.11, h * 0.6, (x, y, Z + h * 0.3), M["bark"], "Z", 7, 0, 0.07)]
    for dx, dy, dz, k in ((0, 0, 0, 1), (0.5, 0.2, -0.35, 0.7), (-0.42, 0.34, -0.25, 0.72), (0.02, -0.5, -0.3, 0.68)):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=r * k, location=(x + dx * r, y + dy * r, Z + h - r * 0.55 + dz * r)); o = bpy.context.object
        for v in o.data.vertices: v.co *= 1 + 0.32 * noise.noise(v.co * 1.7 + Vector((x * 3, y, dz * 9)))
        p.append(finish(o, M["leaf"], 0, 1, False))
    return p
def bed(M, x, y, n=5, along="y"):
    p = []
    for i in range(n):
        d = (i - (n - 1) / 2) * 0.34; q = (x, y + d) if along == "y" else (x + d, y)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=0.19, location=(q[0], q[1], Z + 0.17)); p.append(finish(bpy.context.object, M[("flower", "hedge", "flower2")[i % 3]], 0, 1, False))
    return p
def car(M, x, y, paint, a=0.0):
    c, s = math.cos(a), math.sin(a); at = lambda dx, dz: (x + dx * c, y + dx * s, Z + dz)
    p = [box((3.7, 1.6, 0.55), at(0, 0.52), M[paint], 0.14, 2, (0, 0, a)), box((2.0, 1.44, 0.52), at(-0.15, 0.98), M["glass"], 0.18, 2, (0, 0, a)), box((1.5, 1.36, 0.06), at(-0.15, 1.24), M[paint], 0.02, 1, (0, 0, a))]
    for dx in (-1.15, 1.15):
        for dy in (-0.74, 0.74): p.append(cyl(0.32, 0.2, (x + dx * c - dy * s, y + dx * s + dy * c, Z + 0.32), M["dark"], "Y" if abs(c) > 0.5 else "X", 14))
    return p
def lamp(M, x, y): return [rod((x, y, Z), (x, y, Z + 2.7), 0.05, M["dark"], 7), ball(0.17, (x, y, Z + 2.8), M["room"], 10)]
def number(M, x, y, z): return [box((0.06, 0.42, 0.42), (x, y, z), M["team"], 0.02, 1)] # the colour of the colony, by each front door

def house(M, x, y, w, d, floors, wall, roof): # a family house; its front is +X
    h = 0.35 + floors * 2.45; f = x + w / 2; p = [box((w, d, h), (x, y, Z + h / 2), M[wall], 0.04, 1), box((w + 0.1, d + 0.1, 0.3), (x, y, Z + 0.15), M["concrete"], 0)]
    p += [prism(w + 0.7, d + 0.5, w * 0.36, (x, y, Z + h - 0.02), M[roof]), prism(w - 0.05, d + 0.02, w * 0.30, (x, y, Z + h - 0.01), M[wall])]
    p += [box((0.6, 0.6, 1.7), (x - w * 0.22, y + d * 0.24, Z + h + w * 0.30), M["brick"], 0.03, 1), box((0.7, 0.7, 0.12), (x - w * 0.22, y + d * 0.24, Z + h + w * 0.30 + 0.86), M["concrete"], 0)]
    p += [box((0.10, 0.95, 2.05), (f + 0.02, y, Z + 1.35), M["door"], 0.02, 1), box((1.0, 1.7, 0.18), (f + 0.45, y, Z + 0.22), M["path"], 0), box((1.1, 1.9, 0.12), (f + 0.5, y, Z + 2.65), M[roof], 0.02, 1)] + number(M, f + 0.05, y + 0.85, Z + 1.75)
    for s in (1, -1): p.append(rod((f + 0.92, y + s * 0.8, Z + 0.3), (f + 0.92, y + s * 0.8, Z + 2.6), 0.05, M["white"], 6))
    for k in range(floors):
        z = Z + 1.75 + k * 2.45
        for s in (1, -1): p += window(M, (f, y + s * d * 0.32, z), "+x", 1.15) + window(M, (x - w / 2, y + s * d * 0.25, z), "-x", 1.1) + window(M, (x + w * 0.05, y + s * d / 2, z), "+y" if s > 0 else "-y", 1.2)
        if k: p += window(M, (f, y, z), "+x", 0.8)
    return p
def fence(M, a, b, n):
    p = [rod((a[0], a[1], Z + z), (b[0], b[1], Z + z), 0.035, M["white"], 5) for z in (0.35, 0.68)]
    for i in range(n + 1): t = i / n; p.append(box((0.10, 0.10, 0.9), (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, Z + 0.45), M["white"], 0))
    return p

def home_villas(M): # two family houses with gardens
    p = plot(M) + house(M, -1.9, -3.5, 5.2, 5.0, 2, "white", "tile") + house(M, -1.9, 3.5, 5.2, 5.0, 2, "blue", "slate")
    p += [box((6.0, 1.1, 0.06), (3.6, y, Z + 0.06), M["path"], 0) for y in (-3.5, 3.5)] + [box((5.4, 2.1, 0.06), (3.8, 0.0, Z + 0.06), M["road"], 0)]
    p += car(M, 3.5, 0.0, "team") + tree(M, 4.4, -5.6) + tree(M, 4.4, 5.6, 3.0, 1.0) + tree(M, -5.7, 0.2, 4.0, 1.25)
    p += bed(M, 1.05, -5.3, 4) + bed(M, 1.05, -2.0, 3) + bed(M, 1.05, 5.3, 4) + bed(M, 1.05, 2.0, 3)
    p += fence(M, (6.4, -6.4), (6.4, -4.3), 3) + fence(M, (6.4, -2.7), (6.4, -1.3), 2) + fence(M, (6.4, 6.4), (6.4, 4.3), 3) + fence(M, (6.4, 2.7), (6.4, 1.3), 2)
    for y in (-6.45, 6.45): p.append(box((12.6, 0.45, 0.95), (-0.1, y, Z + 0.47), M["hedge"], 0.10, 2))
    p.append(box((0.45, 12.4, 1.2), (-6.4, 0, Z + 0.6), M["hedge"], 0.10, 2))
    return p + lamp(M, 6.8, 0.0 + 1.9)
def home_row(M): # five town houses, wall to wall
    p = plot(M); w, d = 6.2, 2.5
    for i, (wall, roof, fl) in enumerate((("brick", "slate", 3), ("cream", "tile", 3), ("white", "slate", 3), ("sand", "tile", 3), ("brick", "slate", 3))):
        y, x = -5.0 + i * d, -1.6 + (0.25 if i % 2 else 0); h = 0.35 + fl * 2.35 + (0.35 if i % 2 else 0); f = x + w / 2
        p += [box((w, d, h), (x, y, Z + h / 2), M[wall], 0, 1), prism(w + 0.4, d - 0.04, 1.7, (x, y, Z + h - 0.02), M[roof]), box((0.55, 0.45, 1.3), (x - 1.0, y + 0.9, Z + h + 1.4), M["brick"], 0.02, 1), box((0.14, d, 0.16), (f + 0.04, y, Z + 2.85), M["white"], 0)]
        p += [box((0.10, 0.85, 2.0), (f + 0.02, y - 0.62, Z + 1.35), M["team" if i == 2 else "door"], 0.02, 1), box((0.8, 1.05, 0.34), (f + 0.36, y - 0.62, Z + 0.17), M["path"], 0)] + window(M, (f, y + 0.52, Z + 1.7), "+x", 0.95, 1.3) + number(M, f + 0.03, y - 0.62, Z + 2.65)[0:1]
        for k in range(1, fl):
            for s in (1, -1): p += window(M, (f, y + s * 0.6, Z + 1.75 + k * 2.35), "+x", 0.72, 1.25)
        for k in range(fl): p += window(M, (x - w / 2, y, Z + 1.75 + k * 2.35), "-x", 1.3, 1.1)
        p += bed(M, f + 0.45, y + 0.52, 3) + [box((1.9, 0.9, 0.06), (f + 1.6, y - 0.62, Z + 0.06), M["path"], 0)]
    for s in (1, -1):
        for k in range(3): p += window(M, (-1.7, s * 6.25, Z + 1.75 + k * 2.35), "+y" if s > 0 else "-y", 0.9)
    p += [box((1.7, 13.0, 0.06), (5.4, 0, Z + 0.06), M["path"], 0)] + tree(M, 5.2, -3.6, 3.6, 1.0) + tree(M, 5.2, 3.6, 3.6, 1.0) + lamp(M, 6.2, 0) + fence(M, (-6.4, -6.3), (-6.4, 6.3), 9)
    for y in (-3.75, -1.25, 1.25, 3.75): p.append(box((1.7, 0.14, 1.1), (-5.6, y, Z + 0.55), M["hedge"], 0.03, 1))
    return p
def home_flats(M): # five floors with balconies over a shop
    p = plot(M, "path"); w, d, fl = 8.0, 10.6, 5; x = -1.3; f = x + w / 2; h = 0.5 + fl * 2.55
    p += [box((w, d, h - 2.90), (x, 0, Z + 2.80 + (h - 2.90) / 2), M["white"], 0, 1), box((w + 0.08, d + 0.08, 2.75), (x, 0, Z + 1.38), M["brick"], 0.02, 1), box((w + 0.5, d + 0.5, 0.28), (x, 0, Z + h + 0.05), M["slate"], 0.03, 1), box((w + 0.12, 2.3, h - 2.8), (x, 0, Z + 2.8 + (h - 2.8) / 2), M["sand"], 0, 1)]
    p += [box((3.0, 2.6, 1.5), (x - 1, 0, Z + h + 0.8), M["concrete"], 0.05, 1), box((3.2, 2.8, 0.14), (x - 1, 0, Z + h + 1.6), M["slate"], 0), box((2.4, 3.0, 0.06), (x + 1.6, 3.2, Z + h + 0.55), M["solar"], 0, 1, (0, 0.25, 0)), box((2.4, 3.0, 0.06), (x + 1.6, -3.2, Z + h + 0.55), M["solar"], 0, 1, (0, 0.25, 0))]
    for y in (-3.3, 3.3): # the shops
        p += [box((0.10, 3.4, 1.8), (f + 0.07, y, Z + 1.35), M["room"], 0), box((1.2, 3.9, 0.10), (f + 0.6, y, Z + 2.55), M["team"], 0.02, 1, (0, 0.22, 0))] + [box((0.12, 0.07, 1.8), (f + 0.09, y + k, Z + 1.35), M["dark"], 0) for k in (-1.7, -0.55, 0.55, 1.7)]
    p += [box((0.12, 1.5, 2.2), (f + 0.07, 0, Z + 1.25), M["door"], 0.02, 1), box((1.3, 2.2, 0.14), (f + 0.65, 0, Z + 2.6), M["slate"], 0.02, 1)]
    for k in range(1, fl):
        z = Z + 0.45 + k * 2.55
        for y in (-3.4, 3.4): # balconies
            p += window(M, (f, y, z + 1.12), "+x", 2.1, 1.75) + [box((1.25, 3.2, 0.14), (f + 0.62, y, z), M["concrete"], 0.02, 1), box((0.05, 3.2, 0.12), (f + 1.2, y, z + 0.95), M["dark"], 0), box((0.04, 3.1, 0.72), (f + 1.2, y, z + 0.50), M["blue"], 0)] + [box((1.2, 0.05, 0.12), (f + 0.62, y + s * 1.57, z + 0.95), M["dark"], 0) for s in (1, -1)]
            if (k + (y > 0)) % 2: p += [box((0.3, 1.4, 0.26), (f + 1.02, y, z + 0.2), M["wood"], 0)] + [q for q in bed(M, f + 1.02, y, 4)]; [setattr(q, "location", (q.location.x, q.location.y, z + 0.42)) for q in p[-4:]]
            p += window(M, (x - w / 2, y, z + 1.1), "-x", 1.5, 1.2)
        p += window(M, (f + 0.05, 0, z + 1.1), "+x", 1.1, 1.3) + window(M, (x - w / 2 - 0.05, 0, z + 1.1), "-x", 0.8, 1.2)
        for s in (1, -1):
            for q in (-2.2, 1.6): p += window(M, (x + q, s * d / 2, z + 1.1), "+y" if s > 0 else "-y", 1.3, 1.2)
    p += tree(M, 5.5, -4.6, 3.8, 1.05) + tree(M, 5.5, 4.6, 3.8, 1.05) + lamp(M, 6.0, 1.6) + lamp(M, 6.0, -1.6)
    for y in (-1.9 - 1.3, 1.9 + 1.3): p += [box((0.45, 1.6, 0.08), (5.5, y, Z + 0.48), M["wood"], 0), box((0.35, 0.10, 0.42), (5.5, y - 0.6, Z + 0.22), M["dark"], 0), box((0.35, 0.10, 0.42), (5.5, y + 0.6, Z + 0.22), M["dark"], 0)]
    p += [box((10.5, 0.5, 0.8), (-1.0, y, Z + 0.4), M["hedge"], 0.10, 2) for y in (-6.1, 6.1)]
    return p

def person(M, look): # as large as the suit and with the same joints, so that both walk, dig and carry alike
    woman = look == "b"; top, legs, hair, skin = M["shirt_" + look], M["legs_" + look], M["hair_" + look], M["skin_" + look]
    hip, sh = 0.92, 1.46; wide = 0.38 if woman else 0.43
    body = [box((0.24, wide, 0.56), (0, 0, 1.23), top, 0.10, 3), box((0.23, wide - 0.05, 0.20), (0, 0, 0.95), legs, 0.07, 2), box((0.245, wide - 0.03, 0.05), (0, 0, 1.03), M["dark"], 0.015, 1),
            box((0.256, wide * 0.92, 0.40), (0, 0, 1.27), M["team"], 0.08, 3), rod((0, -wide / 2 + 0.03, 1.435), (0, wide / 2 - 0.03, 1.435), 0.078, top, 14), cyl(0.062, 0.14, (0, 0, 1.54), skin, "Z", 12), ball(0.125, (0.015, 0, 1.70), skin, 20, (1.0, 0.86, 1.18)), ball(0.022, (0.142, 0, 1.69), skin, 8),
            ball(0.138, (-0.018, 0, 1.745), hair, 20, (1.0, 0.92, 1.02))]
    for s in (1, -1): body.append(ball(0.014, (0.128, s * 0.045, 1.725), M["dark"], 8))
    if woman: body += [box((0.10, 0.20, 0.34), (-0.115, 0, 1.60), hair, 0.045, 3)]
    else: body += [cyl(0.142, 0.075, (0.0, 0, 1.80), M["team"], "Z", 18, 0.02, 0.120), box((0.15, 0.19, 0.022), (0.165, 0, 1.772), M["team"], 0.01, 1)] # a cap
    parts = [("body", join(body, "body"))]
    for n, y in (("legL", 0.10), ("legR", -0.10)):
        p = [cyl(0.072, 0.44, (0, y, 0.71), legs, "Z", 12, 0.01, 0.092), cyl(0.056, 0.46, (0, y, 0.30), legs, "Z", 12, 0.01, 0.073), ball(0.074, (0, y, 0.50), legs, 12), box((0.27, 0.105, 0.09), (0.045, y, 0.065), M["shoe"], 0.03, 2), box((0.28, 0.11, 0.03), (0.045, y, 0.015), M["white"], 0)]
        parts.append((n, join(p, n, (0, y, hip))))
    arm = wide / 2 + 0.035
    for n, y in (("armL", arm), ("armR", -arm)):
        p = [ball(0.072, (0, y, sh - 0.03), top, 14), cyl(0.060, 0.26, (0, y, 1.30), top, "Z", 14, 0, 0.071), cyl(0.036, 0.36, (0.01, y, 1.04), skin, "Z", 10, 0, 0.048), ball(0.05, (0.015, y, 0.83), skin, 10, (0.8, 0.6, 1.25))]
        parts.append((n, join(p, n, (0, y, sh))))
    p = [rod((-0.12, -arm, 0.79), (0.72, -arm, 0.79), 0.022, M["wood"], 8), rod((0.70, -arm, 0.55), (0.70, -arm, 1.02), 0.026, M["metal"], 6)]
    parts.append(("tool", join(p, "tool", (0, -arm, sh))))
    return parts

# ---- people ---------------------------------------------------------------------------------
reset(); M = city_mats()
M.update(shoe=material("shoe", (0.14, 0.09, 0.06), 0.8),
    shirt_a=material("shirt_a", (0.62, 0.60, 0.54), 0.9), legs_a=material("legs_a", (0.07, 0.11, 0.22), 0.9), hair_a=material("hair_a", (0.045, 0.028, 0.02), 0.7), skin_a=material("skin_a", (0.34, 0.17, 0.09), 0.6),
    shirt_b=material("shirt_b", (0.16, 0.34, 0.38), 0.9), legs_b=material("legs_b", (0.30, 0.24, 0.16), 0.9), hair_b=material("hair_b", (0.24, 0.10, 0.035), 0.7), skin_b=material("skin_b", (0.66, 0.40, 0.28), 0.6))
for look in "ab":
    parts = person(M, look)
    bake_ao([o for _, o in parts])
    for n, o in parts: o.name = o.data.name = f"{look}_lod0_{n}"
    for n, o in parts:
        q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = f"{look}_lod1_{n}"; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q
        m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.22; bpy.ops.object.modifier_apply(modifier="d")
    print("PERSON", look, sum(tris(o) for _, o in parts))
export(OUT + "people.glb")

# ---- homes ----------------------------------------------------------------------------------
def scene_for(aim, side):
    sc = bpy.context.scene; w = sc.world; w.use_nodes = True
    M["team"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.125, 0.42, 1)
    M["room"].node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.25
    bpy.ops.object.light_add(type="SUN", rotation=(0.75, 0.25, 0.7)); bpy.context.object.data.energy = 4.5
    bg = next((n for n in w.node_tree.nodes if n.type == "BACKGROUND"), None)
    if bg: bg.inputs[0].default_value = (0.42, 0.46, 0.52, 1); bg.inputs[1].default_value = 0.8
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.render.film_transparent = True; sc.cycles.samples = 48; sc.view_settings.view_transform = "Standard"; sc.render.image_settings.color_mode = "RGBA"
    bpy.ops.object.camera_add(); cam = bpy.context.object; cam.data.type = "ORTHO"; sc.camera = cam
    return sc, cam
def picture(sc, cam, name, side, t, wide, frm=(22, -26, 24)):
    cam.data.ortho_scale = wide; t = Vector(t); cam.location = t + Vector(frm); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x = sc.render.resolution_y = side; sc.render.filepath = f"{PRE}/{name}.png"; bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(sc.render.filepath); return np.array(im.pixels[:], np.float32).reshape(side, side, 4)[::-1]
sc, cam = scene_for(None, 0)
for look in "ab":
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = not q.name.startswith(look + "_lod0")
    picture(sc, cam, "person_" + look, 700, (0, 0, 0.95), 2.3, (3, -2.2, 1.2))

reset(); M = city_mats()
made = []
for f in (home_villas, home_row, home_flats):
    o = join(f(M), f.__name__ + "_lod0"); made.append((f.__name__, o))
    m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")
sc = bpy.context.scene # shade in the corners, as for the other buildings
bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = 2.5; sc.render.bake.target = "VERTEX_COLORS"
for n, o in made:
    for q in bpy.data.objects: q.hide_render = q not in (o, plane)
    at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
    for v in o.data.color_attributes["Color"].data: k = 0.5 + 0.5 * v.color[0]; v.color = (k, k, k, 1) # corners hidden inside another part must not blacken a whole wall
bpy.data.objects.remove(plane)
lods = []
for n, o in made: # a simpler copy for the distance
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; sc.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.45; bpy.ops.object.modifier_apply(modifier="d"); lods.append(q)
    print("MODEL", n, tris(o), tris(q), "height", max(v.co.z for v in o.data.vertices))
export(OUT + "city.glb")
for q in lods: bpy.data.objects.remove(q)
sc, cam = scene_for(None, 0)
bpy.ops.mesh.primitive_plane_add(size=200); hold = bpy.context.object; hold.is_holdout = True
C = 192; icon = None
for n, o in made:
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = q not in (o, hold)
    picture(sc, cam, n, 900, (0, 0, 4 if n != "home_villas" else 2.4), 25)
    if n == "home_villas": icon = picture(sc, cam, "icon_homes", C, (0, 0, 1.9), 22.5)
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
k = 35 # cells of 192 px, five to a row
y, x = (k // 5) * C, (k % 5) * C
if H < y + C: sheet = np.concatenate([sheet, np.zeros((y + C - H, W, 4), np.float32)]); H = y + C
sheet[y:y + C, x:x + C] = icon
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
