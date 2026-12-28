# Builds what the rest of a colony turns into once the air can be breathed: assets/models/modern.glb (town hall, farm, warehouse,
# substation, factory, truck depot, university, street lamp) and assets/models/truck.glb, and puts pictures of them into free
# cells of assets/ui/icons.png. Every building stands on the plot of the one it replaces.
# Run after make_city.py: Blender -b --factory-startup -P tools/make_modern.py -- <repo dir> <preview dir>
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]
exec(compile(open(os.path.join(argv[0], "tools/make_city.py")).read().split("# ---- people ---")[0], "make_city.py", "exec"))
R = random.Random(23)

def more(M):
    M.update(barn=material("barn", (0.36, 0.055, 0.035), 0.85), soil=material("soil2", (0.10, 0.055, 0.03), 0.95), crop=material("crop", (0.12, 0.30, 0.045), 0.9), wheat=material("wheat", (0.62, 0.43, 0.13), 0.9),
        steel=material("steel", (0.50, 0.52, 0.54), 0.45, 0.6), yellow=material("yellow", (0.80, 0.42, 0.05), 0.5), grey=material("grey", (0.27, 0.28, 0.29), 0.7), stone=material("stone", (0.62, 0.57, 0.48), 0.85),
        copper=material("copper", (0.15, 0.36, 0.29), 0.6), tyre=material("tyre2", (0.028, 0.028, 0.03), 0.9), clock=material("clock", (0.85, 0.83, 0.75), 0.5, 0, 0.6), foil=material("foil", (0.83, 0.52, 0.16), 0.3, 0.95))
    return M
def yard(M, size, ground="path"): e = size - 1.0; return [box((e, e, 2.5), (0, 0, Z - 1.25), M["concrete"], 0.08, 2), box((e - 0.9, e - 0.9, 0.06), (0, 0, Z + 0.01), M[ground], 0)]
def column(M, x, y, z, h, r=0.17): return [cyl(r, h, (x, y, z + h / 2), M["white"], "Z", 14, 0, r * 0.85), box((r * 2.7, r * 2.7, 0.14), (x, y, z + 0.07), M["white"], 0), box((r * 2.6, r * 2.6, 0.14), (x, y, z + h - 0.05), M["white"], 0)]
def half_ball(r, loc, mat, zs=1.0): # only what is above its middle
    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=14, radius=r); o = bpy.context.object
    for v in o.data.vertices: v.co.z = max(0, v.co.z) * zs
    o.location = loc; return finish(o, mat)
def roller(M, x, y, w, h, z=None): # a gate that rolls up, facing +X
    z = Z if z is None else z
    return [box((0.10, w + 0.3, h + 0.15), (x, y, z + h / 2 + 0.07), M["white"], 0), box((0.12, w, h), (x + 0.02, y, z + h / 2), M["steel"], 0)] + [box((0.14, w, 0.05), (x + 0.03, y, z + 0.3 + k * 0.42), M["grey"], 0) for k in range(int(h / 0.42))]

def city_lander(M): # the town hall, with the ship that brought the first people in its square
    p = yard(M, 12); x = -2.7; f = x + 2.1; h = 5.6
    p += [box((4.2, 9.4, h), (x, 0, Z + h / 2), M["stone"], 0.03, 1), box((4.5, 9.7, 0.35), (x, 0, Z + 0.17), M["concrete"], 0), box((4.7, 9.9, 0.3), (x, 0, Z + h), M["white"], 0.03, 1), box((4.3, 9.5, 0.14), (x, 0, Z + 2.95), M["white"], 0)]
    p += [prism(4.5, 9.6, 1.1, (x, 0, Z + h + 0.14), M["slate"])]
    for s in (1, -1):
        for q in (2.3, 3.8):
            for k in range(2): p += window(M, (f, s * q, Z + 1.65 + k * 2.55), "+x", 0.85, 1.45)
        for k in range(2):
            for q in (-0.95, 0.95): p += window(M, (x + q, s * 4.7, Z + 1.65 + k * 2.55), "+y" if s > 0 else "-y", 0.85, 1.4)
    for q in (-3.6, -1.2, 1.2, 3.6):
        for k in range(2): p += window(M, (x - 2.1, q, Z + 1.65 + k * 2.55), "-x", 0.9, 1.4)
    for y in (-1.35, -0.48, 0.48, 1.35): p += column(M, f + 0.95, y, Z + 0.3, 4.3)
    p += [box((1.4, 3.4, 0.3), (f + 0.65, 0, Z + 0.15), M["concrete"], 0), box((0.5, 3.0, 0.15), (f + 1.55, 0, Z + 0.07), M["concrete"], 0), box((1.35, 3.3, 0.35), (f + 0.62, 0, Z + 4.75), M["white"], 0.02, 1), box((0.1, 1.3, 2.4), (f + 0.03, 0, Z + 1.5), M["door"], 0.02, 1)]
    p += [box((1.9, 1.9, 3.0), (x + 0.6, 0, Z + h + 1.4), M["stone"], 0.03, 1), box((2.2, 2.2, 0.2), (x + 0.6, 0, Z + h + 2.95), M["white"], 0.02, 1), cyl(0.95, 1.0, (x + 0.6, 0, Z + h + 3.5), M["white"], "Z", 8), half_ball(1.05, (x + 0.6, 0, Z + h + 3.95), M["copper"], 1.15), rod((x + 0.6, 0, Z + h + 5.0), (x + 0.6, 0, Z + h + 7.0), 0.04, M["dark"], 6), box((0.04, 1.2, 0.7), (x + 0.6, 0.62, Z + h + 6.6), M["team"], 0)]
    for a, b, ax in ((0.97, 0, "X"), (0, 0.97, "Y"), (0, -0.97, "Y")): p += [cyl(0.62, 0.06, (x + 0.6 + a, b, Z + h + 1.95), M["clock"], ax, 24)] + ([box((0.05, 0.05, 0.42), (x + 1.62, 0, Z + h + 2.12), M["dark"], 0), box((0.05, 0.3, 0.05), (x + 1.62, 0.13, Z + h + 1.95), M["dark"], 0)] if a else [])
    q = 3.1 # the old ship
    p += [cyl(1.5, 0.35, (q, 0, Z + 0.17), M["stone"], "Z", 24, 0.04), cyl(0.62, 0.45, (q, 0, Z + 1.25), M["foil"], "Z", 8), cyl(0.58, 0.8, (q, 0, Z + 1.85), M["hull"], "Z", 20, 0.03), cyl(0.59, 0.08, (q, 0, Z + 1.6), M["team"], "Z", 20), cyl(0.57, 0.45, (q, 0, Z + 2.46), M["hull"], "Z", 20, 0, 0.26), cyl(0.26, 0.3, (q, 0, Z + 0.92), M["dark"], "Z", 14, 0, 0.13)]
    for i in range(4): a = math.pi / 4 + i * math.pi / 2; c, s = math.cos(a), math.sin(a); p += [rod((q + c * 0.5, s * 0.5, Z + 1.35), (q + c * 1.1, s * 1.1, Z + 0.38), 0.045, M["metal"], 6), cyl(0.16, 0.05, (q + c * 1.12, s * 1.12, Z + 0.38), M["dark"], "Z", 10)]
    for s in (1, -1): p += [box((3.2, 1.9, 0.08), (3.4, s * 3.9, Z + 0.05), M["lawn"], 0)] + tree(M, 3.5, s * 4.0, 3.3, 0.95) + lamp(M, 4.9, s * 2.3) + bed(M, 2.0, s * 3.9, 4)
    return p
def city_greenhouse(M): # fields in the open air, and a barn
    p = yard(M, 12, "lawn")
    p += [box((6.4, 10.0, 0.14), (1.9, 0, Z + 0.06), M["soil"], 0.03, 1)]
    for i in range(15):
        y = -4.55 + i * 0.65; gold = i < 7
        for k in range(13):
            x = -0.95 + k * 0.475; hh = R.uniform(0.55, 0.75) if gold else R.uniform(0.32, 0.5)
            p.append(cyl(0.21, hh, (x + R.uniform(-0.05, 0.05), y, Z + 0.1 + hh / 2), M["wheat" if gold else "crop"], "Z", 5, 0, 0.13 if gold else 0.05))
    x, y, w, d, h = -3.3, -1.9, 3.6, 5.2, 2.9
    p += [box((w, d, h), (x, y, Z + h / 2), M["barn"], 0, 1), prism(w + 0.5, d + 0.4, 1.9, (x, y, Z + h - 0.03), M["slate"]), prism(w - 0.02, d + 0.03, 1.72, (x, y, Z + h - 0.02), M["barn"])]
    f = y + d / 2 + 0.03 # the gate is on the +Y side
    p += [box((2.0, 0.08, 2.2), (x, f, Z + 1.1), M["white"], 0), box((1.8, 0.1, 2.0), (x, f, Z + 1.05), M["barn"], 0), box((0.07, 0.13, 2.0), (x, f, Z + 1.05), M["white"], 0)] + [box((2.6, 0.13, 0.09), (x, f, Z + 1.05), M["white"], 0, 1, (0, s * 0.80, 0)) for s in (1, -1)] + [box((0.8, 0.1, 0.8), (x, f, Z + 3.45), M["white"], 0), box((0.6, 0.12, 0.6), (x, f, Z + 3.45), M["dark"], 0)]
    for q in (-1.5, 0.2): p += window(M, (x + w / 2, y + q, Z + 1.7), "+x", 0.7, 0.8)
    for q, hh in ((2.6, 5.0), (4.3, 4.2)): p += [cyl(0.78, hh, (-4.2, q, Z + hh / 2), M["steel"], "Z", 22), half_ball(0.80, (-4.2, q, Z + hh), M["steel"], 0.6), cyl(0.80, 0.12, (-4.2, q, Z + hh * 0.75), M["team"], "Z", 22)] + [cyl(0.795, 0.03, (-4.2, q, Z + 0.6 + k * 0.7), M["grey"], "Z", 22) for k in range(int(hh / 0.7) - 1)]
    for k, (a, b) in enumerate(((-2.6, 2.6), (-2.6, 3.5), (-2.6, 3.05))): p.append(cyl(0.38, 0.75, (a, b, Z + 0.4 + (0.66 if k == 2 else 0)), M["wheat"], "X", 14, 0.03))
    p += fence(M, (5.3, -5.3), (5.3, 5.3), 8) + fence(M, (-1.4, 5.3), (5.3, 5.3), 5) + fence(M, (-1.4, -5.3), (5.3, -5.3), 5)
    return p
def city_storage(M): # a warehouse
    p = yard(M, 8, "grey"); x, h = -0.9, 3.6; f = x + 2.4
    p += [box((4.8, 6.4, h), (x, 0, Z + h / 2), M["white"], 0.02, 1), box((4.9, 6.5, 0.5), (x, 0, Z + 0.25), M["concrete"], 0), box((4.95, 6.55, 0.45), (x, 0, Z + h - 0.2), M["team"], 0.02, 1), prism(5.0, 6.6, 0.7, (x, 0, Z + h), M["steel"])]
    for y in (-2.0, 0, 2.0): p += roller(M, f, y, 1.5, 2.2, Z + 0.35) + [box((0.7, 1.7, 0.35), (f + 0.35, y, Z + 0.17), M["concrete"], 0), box((0.9, 1.8, 0.08), (f + 0.45, y, Z + 2.85), M["slate"], 0)] + [box((0.14, 0.14, 0.4), (f + 0.74, y + s * 0.75, Z + 0.2), M["yellow"], 0) for s in (1, -1)]
    for i in range(8): p.append(box((0.04, 0.05, h - 0.9), (x - 2.42, -2.8 + i * 0.8, Z + 2.0), M["steel"], 0))
    for a, b, c, m in ((2.6, -2.7, 0, "wood"), (2.6, 2.7, 0, "wood"), (2.6, 2.7, 1, "blue"), (3.0, 0.95, 0, "yellow")): p.append(box((0.75, 0.75, 0.68), (a, b, Z + 0.36 + c * 0.7), M[m], 0.03, 1))
    return p
def city_battery(M): # a substation behind a fence
    p = yard(M, 8, "grey")
    for y in (-1.9, 0.4): # transformers
        p += [box((1.7, 1.3, 1.6), (0.9, y, Z + 1.0), M["steel"], 0.05, 1), box((2.0, 1.6, 0.25), (0.9, y, Z + 0.14), M["concrete"], 0), cyl(0.27, 1.5, (0.9, y, Z + 2.25), M["steel"], "X", 14, 0.05), box((1.72, 1.32, 0.16), (0.9, y, Z + 1.55), M["team"], 0)]
        for k in range(6): p += [box((0.07, 0.28, 1.2), (0.3 + k * 0.24, y + s * 0.78, Z + 0.95), M["grey"], 0) for s in (1, -1)]
        for k in range(3): p += [cyl(0.10, 0.6, (0.4 + k * 0.5, y + 0.35, Z + 2.05), M["barn"], "Z", 10, 0, 0.05), rod((0.4 + k * 0.5, y + 0.35, Z + 2.3), (0.4 + k * 0.5, 2.6, Z + 4.3), 0.02, M["dark"], 5)]
    for x in (-0.4, 2.3): p += [rod((x, 2.6, Z), (x, 2.6, Z + 4.9), 0.09, M["steel"], 8), rod((x - 0.35, 2.6, Z), (x, 2.6, Z + 2.4), 0.05, M["steel"], 6)]
    p += [rod((-0.6, 2.6, Z + 4.6), (2.5, 2.6, Z + 4.6), 0.09, M["steel"], 8)] + [cyl(0.08, 0.3, (0.4 + k * 0.5, 2.6, Z + 4.4), M["barn"], "Z", 8) for k in range(3)]
    p += [box((1.8, 3.4, 2.3), (-2.1, -1.0, Z + 1.15), M["brick"], 0.02, 1), box((2.1, 3.7, 0.18), (-2.1, -1.0, Z + 2.38), M["slate"], 0.02, 1), box((0.08, 0.8, 1.8), (-1.18, -1.8, Z + 0.95), M["door"], 0), box((0.05, 0.42, 0.42), (-1.13, -1.8, Z + 1.35), M["yellow"], 0)] + window(M, (-1.2, -0.3, Z + 1.35), "+x", 0.8, 0.8)
    e = 3.3
    for a, b in (((-e, -e), (e, -e)), ((e, -e), (e, e)), ((e, e), (-e, e)), ((-e, e), (-e, -e))):
        for z in (0.12, 0.8, 1.5): p.append(rod((*a, Z + z), (*b, Z + z), 0.02, M["steel"], 4))
        for i in range(12): t = i / 12; p.append(rod((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, Z), (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, Z + 1.6), 0.045 if i % 3 == 0 else 0.018, M["steel"], 5))
    return p
def city_refinery(M): # a factory: halls with north lights and a chimney
    p = yard(M, 12, "grey"); x, h = -1.3, 3.6; f = x + 3.4
    p += [box((6.8, 8.1, h), (x, -1.0, Z + h / 2), M["brick"], 0.02, 1), box((6.9, 8.2, 0.4), (x, -1.0, Z + 0.2), M["concrete"], 0), box((6.95, 8.25, 0.25), (x, -1.0, Z + h), M["concrete"], 0)]
    def saw(c): # upright glass on one side, a slope on the other
        if c.z > 0: c.y = 0.98
    for i in range(3):
        y = -3.7 + i * 2.7
        p += [box((6.6, 2.6, 1.5), (x, y, Z + h + 0.85), M["slate"], 0, 1, taper=saw)] + [box((1.35, 0.06, 1.05), (x - 2.4 + k * 1.6, y + 1.31, Z + h + 0.85), M["room" if (i + k) % 2 else "pane"], 0) for k in range(4)]
    p += roller(M, f, -3.4, 2.2, 2.6) + [box((0.08, 1.0, 2.0), (f + 0.02, -1.2, Z + 1.0), M["door"], 0)]
    for y in (0.4, 2.0): p += window(M, (f, y, Z + 2.0), "+x", 1.1, 1.5)
    for q in (-2.4, 0, 2.4): p += window(M, (x + q, -5.05, Z + 2.0), "-y", 1.2, 1.5)
    p += [box((0.12, 3.6, 0.65), (f + 0.06, 0.2, Z + 3.15), M["team"], 0.02, 1)]
    p += [cyl(0.72, 9.4, (-3.9, 4.4, Z + 4.7), M["brick"], "Z", 20, 0, 0.46), cyl(0.60, 0.3, (-3.9, 4.4, Z + 8.7), M["white"], "Z", 20), cyl(0.56, 0.2, (-3.9, 4.4, Z + 9.45), M["dark"], "Z", 20), box((1.9, 1.7, 0.7), (-3.9, 4.4, Z + 0.35), M["concrete"], 0.03, 1)]
    for a, hh in ((-1.7, 3.4), (0.1, 3.4)): p += [cyl(0.75, hh, (a, 4.35, Z + hh / 2), M["steel"], "Z", 20, 0.08), cyl(0.77, 0.14, (a, 4.35, Z + hh * 0.7), M["team"], "Z", 20)]
    p += [rod((-1.7, 4.35, Z + 3.5), (0.1, 4.35, Z + 3.5), 0.12, M["steel"], 8), rod((0.1, 4.35, Z + 3.5), (0.1, 3.0, Z + 3.1), 0.12, M["steel"], 8)]
    p += [cyl(1.25, 0.95, (3.6, 4.0, Z + 0.45), M["tile"], "Z", 12, 0, 0.1), box((2.6, 0.55, 0.16), (2.6, 2.9, Z + 1.55), M["dark"], 0, 1, (0, 0.35, 0.5))] # ore
    for k in range(5): p.append(box((1.2, 0.32, 0.26), (3.8, -0.2 + (k % 3) * 0.42 + (0.2 if k > 2 else 0), Z + 0.17 + (k // 3) * 0.27), M["steel"], 0.02, 1))
    return p + lamp(M, 4.9, -5.0)
def city_garage(M): # the truck depot
    p = yard(M, 12, "grey"); x, h = -2.0, 4.5; f = x + 3.2
    p += [box((6.4, 9.6, h), (x, 0, Z + h / 2), M["cream"], 0.02, 1), box((6.5, 9.7, 0.4), (x, 0, Z + 0.2), M["concrete"], 0), box((6.7, 9.9, 0.55), (x, 0, Z + h), M["team"], 0.03, 1), box((6.2, 9.4, 0.2), (x, 0, Z + h + 0.24), M["slate"], 0)]
    for y in (-3.1, 0, 3.1): p += roller(M, f, y, 2.5, 3.3) + [box((0.12, 0.5, 0.5), (f + 0.05, y, Z + 3.85), M["white"], 0)]
    for y in (-4.65, -1.55, 1.55, 4.65): p.append(cyl(0.11, 0.8, (f + 0.35, y, Z + 0.4), M["yellow"], "Z", 10))
    for y in (-3, 0, 3): p += [cyl(0.36, 0.5, (x - 1.4, y, Z + h + 0.55), M["steel"], "Z", 14), box((1.8, 1.3, 0.12), (x + 1.2, y, Z + h + 0.38), M["pane"], 0)]
    for y in (-4.65, -1.55, 1.55, 4.65): p.append(box((3.6, 0.10, 0.02), (3.4, y, Z + 0.05), M["white"], 0))
    p += [box((0.6, 0.85, 1.5), (4.6, 4.3, Z + 0.85), M["barn"], 0.05, 1), box((0.63, 0.55, 0.4), (4.6, 4.3, Z + 1.25), M["clock"], 0), box((1.0, 1.4, 0.16), (4.6, 4.3, Z + 0.08), M["concrete"], 0)] # fuel
    for i in range(4): p.append(cyl(0.5, 0.32, (4.6, -4.6, Z + 0.18 + i * 0.33), M["tyre"], "Z", 18, 0.04))
    return p
def city_lab(M): # the university, with an observatory
    p = yard(M, 12, "lawn"); x, h = -2.4, 5.4; f = x + 2.0
    p += [box((4.0, 9.8, h), (x, 0, Z + h / 2), M["brick"], 0.02, 1), box((4.2, 10.0, 0.4), (x, 0, Z + 0.2), M["stone"], 0), box((4.3, 10.1, 0.3), (x, 0, Z + h), M["white"], 0.02, 1), box((4.08, 9.88, 0.14), (x, 0, Z + 2.85), M["stone"], 0)]
    for y in (-4.0, -2.8, 2.8, 4.0):
        for k in range(2): p += window(M, (f, y, Z + 1.65 + k * 2.5), "+x", 0.8, 1.5) + window(M, (x - 2.0, y, Z + 1.65 + k * 2.5), "-x", 0.8, 1.5)
    for s in (1, -1):
        for q in (-0.9, 0.9):
            for k in range(2): p += window(M, (x + q, s * 4.9, Z + 1.65 + k * 2.5), "+y" if s > 0 else "-y", 0.8, 1.5)
    p += [box((1.5, 3.8, h - 0.4), (f + 0.5, 0, Z + (h - 0.4) / 2), M["stone"], 0.02, 1), box((0.1, 1.2, 2.3), (f + 1.27, 0, Z + 1.5), M["door"], 0), box((1.4, 4.2, 0.34), (f + 1.6, 0, Z + 0.17), M["concrete"], 0)]
    for y in (-1.55, -0.85, 0.85, 1.55): p += column(M, f + 1.95, y, Z + 0.3, 4.1, 0.16)
    ped = prism(4.3, 2.3, 1.2, (f + 1.1, 0, Z + 4.75), M["white"]); ped.rotation_euler = (0, 0, math.pi / 2); p += [box((2.3, 4.3, 0.35), (f + 1.1, 0, Z + 4.6), M["white"], 0.02, 1), ped]
    p += [cyl(1.75, 1.0, (x, 0, Z + h + 0.6), M["stone"], "Z", 28), half_ball(1.7, (x, 0, Z + h + 1.1), M["copper"], 1.0), box((1.9, 0.42, 0.12), (x + 0.75, 0, Z + h + 2.45), M["dark"], 0, 1, (0, 0.62, 0)), rod((x + 0.2, 0, Z + h + 1.7), (x + 1.75, 0, Z + h + 2.95), 0.2, M["steel"], 12)]
    for y in (-3.4, 3.4): p += [cyl(0.26, 0.6, (x, y, Z + h + 0.4), M["steel"], "Z", 12), box((0.05, 1.3, 2.3), (f + 0.05, y, Z + 2.75), M["team"], 0)]
    p += [box((3.0, 1.7, 0.07), (4.0, 0, Z + 0.05), M["path"], 0)]
    for s in (1, -1): p += tree(M, 3.4, s * 3.5, 3.9, 1.2) + lamp(M, 4.9, s * 1.3) + [box((0.45, 1.6, 0.08), (2.4, s * 1.75, Z + 0.45), M["wood"], 0), box((0.35, 0.1, 0.4), (2.4, s * 1.25, Z + 0.22), M["dark"], 0), box((0.35, 0.1, 0.4), (2.4, s * 2.25, Z + 0.22), M["dark"], 0)]
    return p
def street_lamp(M): # its arm reaches out along -Y, over the street
    return [cyl(0.13, 1.2, (0, 0, 0.1), M["dark"], "Z", 10), rod((0, 0, 0), (0, 0, 4.7), 0.06, M["dark"], 8), rod((0, 0, 4.65), (0, -1.1, 4.9), 0.045, M["dark"], 6), box((0.24, 0.62, 0.10), (0, -1.25, 4.9), M["dark"], 0.02, 1), box((0.18, 0.5, 0.05), (0, -1.25, 4.83), M["room"], 0)]

# ---- the truck: as long and wide as a rover, so that everything still fits -------------------
AXLES = (1.72, -0.62, -1.90); TR = 0.60
def truck_wheel(M, x, s, name, lod):
    n = (26, 14, 8)[lod]; y = s * 1.05; p = [cyl(TR, 0.52, (x, y, TR), M["tyre"], "Y", n, 0.05 if lod == 0 else 0)]
    if lod < 2: p += [cyl(0.33, 0.04, (x, y + s * 0.255, TR), M["steel"], "Y", n), cyl(0.14, 0.14, (x, y + s * 0.27, TR), M["dark"], "Y", 10)]
    if lod == 0:
        for i in range(6): a = i * math.pi / 3; p.append(cyl(0.055, 0.03, (x + math.cos(a) * 0.23, y + s * 0.285, TR + math.sin(a) * 0.23), M["dark"], "Y", 6))
        for i in range(24): a = i * math.pi / 12; p.append(box((0.05, 0.54, 0.06), (x + math.cos(a) * (TR - 0.02), y, TR + math.sin(a) * (TR - 0.02)), M["tyre"], 0, 1, (0, -a + math.pi / 2, 0)))
    return join(p, name, (x, y, TR))
def truck_body(M, name, lod):
    b = (lambda v: v) if lod == 0 else (lambda v: 0)
    def cab(c):
        if c.z > 0 and c.x > 0: c.x -= 0.22
        if c.z > 0: c.y *= 0.94
    p = [box((4.9, 0.95, 0.30), (0.0, 0, 0.98), M["dark"], b(0.03)), box((1.55, 2.3, 1.75), (1.78, 0, 1.98), M["team"], b(0.12), 3, taper=cab), box((1.6, 2.32, 0.34), (1.80, 0, 1.02), M["grey"], b(0.05)), box((0.12, 1.95, 0.75), (2.485, 0, 2.32), M["glass"], b(0.03), 2, (0, -0.125, 0))]
    p += [box((0.10, 1.5, 0.42), (2.57, 0, 1.52), M["dark"], b(0.02)), box((0.22, 2.36, 0.30), (2.58, 0, 0.92), M["steel"], b(0.04))]
    for s in (1, -1): p += [box((0.80, 0.05, 0.62), (1.72, s * 1.135, 2.30), M["glass"], b(0.02), 2, (s * 0.075, 0, 0)), box((0.08, 0.34, 0.22), (2.60, s * 0.93, 1.25), M["lamp"], 0)]
    if lod < 2:
        for s in (1, -1):
            p += [box((0.95, 0.42, 0.08), (1.72, s * 1.0, TR * 2 + 0.06), M["dark"], 0), rod((2.3, s * 1.1, 2.6), (2.62, s * 1.36, 2.55), 0.025, M["dark"], 5), box((0.06, 0.18, 0.42), (2.62, s * 1.36, 2.32), M["dark"], b(0.02)), box((0.05, 0.18, 0.14), (-2.55, s * 0.8, 0.98), M["red"], 0)]
        p += [cyl(0.30, 0.95, (0.45, -0.92, 0.90), M["steel"], "X", 14), box((0.8, 0.45, 0.5), (0.45, 0.92, 0.90), M["grey"], b(0.03)), rod((0.86, 0.98, 1.1), (0.86, 0.98, 3.05), 0.075, M["steel"], 10), cyl(0.09, 0.16, (1.55, 0, 2.95), M["yellow"], "Z", 10), rod((-0.4, 0, 1.05), (0.1, 0, 1.3), 0.12, M["steel"], 10)]
    if lod == 0:
        for k in range(4): p.append(box((0.05, 1.45, 0.03), (2.63, 0, 1.37 + k * 0.1), M["steel"], 0))
        for s in (1, -1): p += [box((0.16, 0.03, 0.05), (1.38, s * 1.17, 1.80), M["dark"], 0), box((0.02, 0.03, 1.45), (1.24, s * 1.155, 1.95), M["dark"], 0), box((0.35, 0.10, 0.05), (1.9, s * 1.2, 0.98), M["dark"], 0)]
        p += [box((0.12, 1.1, 0.07), (2.10, 0, 2.88), M["white"], 0.01), box((0.03, 0.5, 0.16), (2.72, 0, 0.92), M["white"], 0)]
    return join(p, name)
def truck_bed(M, name, lod): # turns about its hinge at the back
    b = (lambda v: v) if lod == 0 else (lambda v: 0); L = 3.45; x = -0.86
    p = [box((L, 2.1, 0.12), (x, 0, 1.36), M["yellow"], b(0.02)), box((0.12, 2.3, 1.15), (x + L / 2, 0, 1.90), M["yellow"], b(0.03)), box((0.10, 2.2, 0.80), (x - L / 2, 0, 1.74), M["yellow"], b(0.02)), box((L - 0.1, 2.0, 0.03), (x, 0, 1.435), M["grey"], 0)]
    for s in (1, -1):
        p += [box((L, 0.10, 0.92), (x, s * 1.12, 1.80), M["yellow"], b(0.02), 2, (s * -0.08, 0, 0)), box((L + 0.06, 0.18, 0.11), (x, s * 1.16, 2.27), M["yellow"], b(0.02))]
        if lod < 2: p += [box((0.12, 0.09, 0.82), (x - 1.35 + k * 0.68, s * 1.20, 1.80), M["yellow"], 0, 1, (s * -0.08, 0, 0)) for k in range(5)]
    return join(p, name, (-2.45, 0, 1.28))
def shade(objs, size, floor):
    sc = bpy.context.scene; bpy.ops.mesh.primitive_plane_add(size=60); plane = bpy.context.object
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 32
    w = bpy.data.worlds.new("w"); sc.world = w; w.light_settings.distance = size; sc.render.bake.target = "VERTEX_COLORS"
    for o in objs:
        for q in bpy.data.objects: q.hide_render = q not in (o, plane)
        at = o.data.color_attributes.new("Color", "BYTE_COLOR", "CORNER"); o.data.color_attributes.active_color = at
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type="AO")
        for v in o.data.color_attributes["Color"].data: k = floor + (1 - floor) * v.color[0]; v.color = (k, k, k, 1)
    bpy.data.objects.remove(plane)
def triangles(o): m = o.modifiers.new("t", "TRIANGULATE"); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="t")

src = open(os.path.join(argv[0], "tools/make_city.py")).read()
exec(src[src.index("def scene_for"):src.index("sc, cam = scene_for")])
C, cells = 192, {}

reset(); M = more(city_mats()); lods = []
for lod in range(3):
    objs = [truck_body(M, f"lod{lod}_body", lod), truck_bed(M, f"lod{lod}_bed", lod)] + [truck_wheel(M, x, s, f"lod{lod}_wheel{i}{'ab'[s > 0]}", lod) for i, x in enumerate(AXLES) for s in (1, -1)]
    for o in objs: triangles(o)
    lods.append(objs); print("TRUCK", lod, sum(tris(o) for o in objs))
shade([o for l in lods for o in l], 1.6, 0.35)
for l in lods: # no longer than a rover, so that a queue of them does not run into each other
    for o in l:
        for v in o.data.vertices: v.co *= 0.92
        o.location *= 0.92
export(OUT + "truck.glb")
sc, cam = scene_for(None, 0)
for q in bpy.data.objects:
    if q.type == "MESH": q.hide_render = not q.name.startswith("lod0")
picture(sc, cam, "truck", 900, (0, 0, 1.3), 7.4, (9, -8, 5.5))
bed0 = bpy.data.objects["lod0_bed"]; bed0.rotation_euler = (0, -0.8, 0); picture(sc, cam, "truck_tipped", 700, (0, 0, 1.8), 8.5, (-6, -10, 5))

reset(); M = more(city_mats()); made = []
for f in (city_lander, city_greenhouse, city_storage, city_battery, city_refinery, city_garage, city_lab, street_lamp):
    o = join(f(M), f.__name__ + "_lod0"); made.append((f.__name__, o)); triangles(o)
shade([o for _, o in made], 2.5, 0.5)
far = []
for n, o in made:
    q = o.copy(); q.data = o.data.copy(); q.name = q.data.name = n + "_lod1"; bpy.context.scene.collection.objects.link(q); bpy.context.view_layer.objects.active = q
    m = q.modifiers.new("d", "DECIMATE"); m.ratio = 0.45; bpy.ops.object.modifier_apply(modifier="d"); far.append(q)
    print("MODEL", n, tris(o), tris(q), "height", round(max(v.co.z for v in o.data.vertices), 1), "reach", round(max(max(abs(v.co.x), abs(v.co.y)) for v in o.data.vertices), 2))
export(OUT + "modern.glb")
for q in far: bpy.data.objects.remove(q)
sc, cam = scene_for(None, 0)
bpy.ops.mesh.primitive_plane_add(size=200); hold = bpy.context.object; hold.is_holdout = True
SIZE = dict(city_lander=12, city_greenhouse=12, city_storage=8, city_battery=8, city_refinery=12, city_garage=12, city_lab=12, street_lamp=5)
for i, (n, o) in enumerate(made):
    for q in bpy.data.objects:
        if q.type == "MESH": q.hide_render = q not in (o, hold)
    z = max(v.co.z for v in o.data.vertices); w = SIZE[n]
    picture(sc, cam, n, 700, (0, 0, z * 0.33), max(w * 1.5, z * 1.35))
    if i < 7: cells[36 + i] = picture(sc, cam, "icon_" + n, C, (0, 0, z * 0.30), max(w * 1.42, z * 1.25))
# The small sign of a vehicle in the bar: a tipper from the side
g = (np.arange(C * 4) + 0.5) / 4 / C; X, Y = np.meshgrid(g, g)
def block(x0, y0, x1, y1): return (X > x0) & (X < x1) & (Y > y0) & (Y < y1)
def disc_(x, y, r): return (X - x) ** 2 + (Y - y) ** 2 < r * r
m = ((X > 0.08 + (Y - 0.32) * 0.35) & (X < 0.60) & (Y > 0.32) & (Y < 0.58)) | block(0.10, 0.60, 0.92, 0.68) | (block(0.64, 0.34, 0.92, 0.66) & (X < 0.86 + (Y - 0.34) * 0.4))
m &= ~block(0.75, 0.40, 0.865, 0.50)
for x in (0.23, 0.44, 0.78): m = (m & ~disc_(x, 0.70, 0.115)) | (disc_(x, 0.70, 0.088) & ~disc_(x, 0.70, 0.035))
a = m.astype(np.float32).reshape(C, 4, C, 4).mean((1, 3)); cells[43] = np.dstack([np.ones((C, C, 3), np.float32), a])
path = os.path.join(argv[0], "assets/ui/icons.png")
im = bpy.data.images.load(path); W, H = im.size
sheet = np.array(im.pixels[:], np.float32).reshape(H, W, 4)[::-1].copy()
rows = max(cells) // 5 + 1
if H < rows * C: sheet = np.concatenate([sheet, np.zeros((rows * C - H, W, 4), np.float32)]); H = rows * C
for k, pic in cells.items(): y, x = (k // 5) * C, (k % 5) * C; sheet[y:y + C, x:x + C] = pic
out = bpy.data.images.new("icons", W, H, alpha=True); out.pixels = sheet[::-1].ravel().tolist()
out.filepath_raw = path; out.file_format = "PNG"; out.save()
