# Builds assets/models/outdoors.glb: what lies about on Mars and what flies over it. Piles of ice, regolith and metal ore, the armfuls
# people carry of them, and the cargo drone with its rotor, cable and grab.
# They take the place of the same models in buildings.glb (make_buildings.py) and drone.glb (make_drone.py).
# Rock, grit and ice are calculated in shaders/mesh.frag.hlsl; there are no pictures. The drone's arms and hub must agree with src/app/drones.cpp.
# Run: Blender -b --factory-startup -P tools/make_outdoors.py -- <repo dir> <preview dir> [names: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; mine = argv[2:]
sys.argv = ["", "--", argv[0], argv[1], "x"]
src = open(os.path.join(argv[0], "tools/make_living.py")).read(); exec(compile(src[:src.index("# ---- wheels")] + src[src.index("def finished("):src.index("# ---- people: ")], "make_living.py", "exec")) # its parts only
only = mine[0].split(",") if mine else None
mat("basalt", (0.135, 0.105, 0.092), 0.85, 0, 0, "rock"); mat("orerock", (0.120, 0.098, 0.090), 0.75, 1, 0, "rock"); mat("grit", (0.335, 0.165, 0.085), 0.95, 0, 0, "grit"); mat("gritrock", (0.25, 0.135, 0.080), 0.9, 0, 0, "rock"); mat("ice", (0.42, 0.62, 0.72), 0.2, 0, 0, "ice"); mat("snow", (0.72, 0.78, 0.82), 0.8, 0, 0, "ice")

# ---- stones ------------------------------------------------------------------------------------------------
def stone(seed, size, at, m, target, cuts=16, scale=(1, 1, .75), tilt=(0, 0, 0), wear=.05, keen=.55): # a lump split along flat faces, its edges a little worn
    dice = random.Random(seed); off = Vector((seed % 97 * 3.7, seed % 31 * 1.9, 0)); sub = 5 if target > 900 else 4 if target > 200 else 3 if target > 60 else 2
    planes = [(Vector((dice.gauss(0, 1), dice.gauss(0, 1), dice.gauss(0, 1))).normalized(), dice.uniform(.50, .92)) for _ in range(cuts)]
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1); o = bpy.context.object
    for v in o.data.vertices:
        d = v.co.normalized(); r = 1.0
        for n, h in planes:
            c = d.dot(n)
            if c > .05: r = min(r, h / c)
        r *= 1 + wear * (1.4 * noise.noise(d * 2.3 + off) + .8 * noise.noise(d * 6 + off) + (.4 * noise.noise(d * 14 + off) if sub > 4 else 0))
        v.co = Vector((d.x * r * scale[0], d.y * r * scale[1], d.z * r * scale[2])) * size
    if len(o.data.polygons) > target: q = o.modifiers.new("d", "DECIMATE"); q.ratio = target / len(o.data.polygons); bpy.ops.object.modifier_apply(modifier="d")
    o.data.transform(Matrix.Translation(Vector(at)) @ Matrix.Rotation(tilt[2], 4, "Z") @ Matrix.Rotation(tilt[1], 4, "Y") @ Matrix.Rotation(tilt[0], 4, "X"))
    o.data.materials.clear(); o.data.materials.append(M[m]); bpy.ops.object.shade_smooth_by_angle(angle=keen); return o
def slab(seed, size, at, m, scale, tilt): # a piece of broken ice: flat faces that meet in sharp edges
    import bmesh
    dice = random.Random(seed); g = bmesh.new(); bmesh.ops.create_cube(g, size=2.4); n = dice.choice((5, 6, 7))
    planes = [(Vector((s, dice.gauss(0, .10), dice.gauss(0, .10))), dice.uniform(.8, 1.0)) for s in (1, -1)] + [(Vector((dice.gauss(0, .22), cos(a), sin(a))), dice.uniform(.68, 1.0)) for a in [(k + dice.uniform(-.32, .32)) * 2 * pi / n for k in range(n)]] + [(Vector((dice.choice((-1, 1)) * .8, dice.gauss(0, 1), dice.gauss(.4, .8))), dice.uniform(.85, 1.0)) for _ in range(2)]
    for d, h in planes:
        d.normalize(); q = bmesh.ops.bisect_plane(g, geom=g.verts[:] + g.edges[:] + g.faces[:], plane_co=d * h, plane_no=d, clear_outer=True); bmesh.ops.contextual_create(g, geom=[e for e in q["geom_cut"] if isinstance(e, bmesh.types.BMEdge)])
    bmesh.ops.recalc_face_normals(g, faces=g.faces[:]); me = bpy.data.meshes.new("slab"); g.to_mesh(me); g.free(); me.materials.append(M[m]); o = bpy.data.objects.new("slab", me); bpy.context.scene.collection.objects.link(o)
    me.transform(Matrix.Translation(Vector(at)) @ Matrix.Rotation(tilt[2], 4, "Z") @ Matrix.Rotation(tilt[1], 4, "Y") @ Matrix.Rotation(tilt[0], 4, "X") @ Matrix.Diagonal((size * scale[0], size * scale[1], size * scale[2], 1))); return o
def heap(height, reach, m, around, rings): # ground that rises to a mound: height(x, y) above it, reach(angle) its edge
    vs = [(0, 0, height(0, 0))]
    for i in range(1, rings + 1):
        for k in range(around):
            a = 2 * pi * (k + (i % 2) / 2) / around; r = reach(a) * (i / rings) ** .85; x, y = r * cos(a), r * sin(a); vs.append((x, y, height(x, y) if i < rings else min(-.12, height(x, y) - .06)))
    at = lambda i, k: 1 + (i - 1) * around + k % around; fs = [(0, at(1, k), at(1, k + 1)) for k in range(around)]
    for i in range(1, rings):
        for k in range(around): fs += [(at(i, k), at(i + 1, k), at(i + 1, k + 1)), (at(i, k), at(i + 1, k + 1), at(i, k + 1))] if i % 2 == 0 else [(at(i, k), at(i + 1, k), at(i, k + 1)), (at(i, k + 1), at(i + 1, k), at(i + 1, k + 1))]
    return mesh(vs, fs, M[m], True)
def edge(seed, r, rough): return lambda a: r * (1 + rough * noise.noise(Vector((cos(a) * 1.3, sin(a) * 1.3, seed))) + rough * .5 * noise.noise(Vector((cos(a) * 4, sin(a) * 4, seed + 9))))
def spread(dice, n, r0, r1): return [(d * cos(a), d * sin(a)) for a, d in ((dice.random() * 2 * pi, r0 + (r1 - r0) * dice.random() ** .8) for _ in range(n))]
def tilted(dice, k=.5): return (dice.uniform(-k, k), dice.uniform(-k, k), dice.random() * 6.28)
def dep_metals(l): # boulders shot through with ore, broken out of the ground
    dice = random.Random(41); p = []
    for i, (x, y, r) in enumerate([(-.5, .2, 1.55), (1.35, .9, 1.25), (.9, -1.35, 1.35), (-1.9, -1.2, 1.1), (-1.5, 1.9, 1.15), (2.7, -.4, .95), (.5, 2.6, .9), (-3.0, .4, .85), (-.4, -2.8, .85)]):
        p.append(stone(100 + i, r, (x, y, r * .28), "orerock", (400, 64)[l], 13, (1, .85, .82), tilted(dice), .035, .38))
    for i, (x, y) in enumerate(spread(dice, 20, 1.2, 4.1)): r = dice.uniform(.30, .62); p.append(stone(200 + i, r, (x, y, r * .25), "orerock" if i % 3 else "basalt", (70, 16)[l], 10, (1, .8, .75), tilted(dice), .04, .4))
    for i, (x, y) in enumerate(spread(dice, 48, 1.5, 4.8)):
        r = dice.uniform(.09, .24); q = tilted(dice)
        if l == 0 or i % 3 == 0: p.append(stone(300 + i, r, (x, y, r * .2), "basalt" if i % 2 else "orerock", (20, 8)[l], 9, (1, .85, .7), q))
    return p
def dep_regolith(l): # loose soil that has slid down to rest, with the stones that rolled to its foot
    dice = random.Random(52); tops = [(.1, -.2, 2.0), (2.1, 1.2, 1.45), (-1.9, 1.4, 1.55), (-1.6, -1.9, 1.15), (1.8, -2.1, 1.05), (.2, 2.8, .85)]
    def height(x, y):
        z = max(h - .60 * math.sqrt((x - a) ** 2 + (y - c) ** 2 + .16) for a, c, h in tops); z = max(z, .05); v = Vector((x, y, 0)); d = math.hypot(x, y)
        return z + .16 * noise.noise(v * .8) + .07 * noise.noise(v * 2.1) + .10 * noise.noise(Vector((math.atan2(y, x) * 5, d * .5, 3))) * min(1, z) * min(1, d / 1.5) - .45 * max(0, d / 4.7 - .6)
    p = [heap(height, edge(3, 4.7, .16), "grit", (64, 30)[l], (22, 9)[l])]
    for i, (x, y) in enumerate([(x, y) for x, y in spread(dice, 74, 1.4, 5.2) if math.hypot(x, y) > 3.3 or dice.random() < .4]):
        r = dice.uniform(.06, .20) * (1.7 if i % 9 == 0 else 1); q = tilted(dice)
        if l == 0 or i % 4 == 0: p.append(stone(400 + i, r, (x, y, max(height(x, y), 0) + r * .15), "gritrock", (30, 10)[l], 9, (1, .85, .7), q))
    return p
def dep_ice(l): # a buried sheet of ice that has burst open: slabs pushed up against each other
    dice = random.Random(63)
    def height(x, y): v = Vector((x, y, 5)); d = math.hypot(x, y); return .42 * max(0, 1 - (d / 4.6) ** 2) + .12 * noise.noise(v * 1.1) + .05 * noise.noise(v * 3.1)
    p = [heap(height, edge(7, 4.5, .22), "snow", (56, 26)[l], (14, 6)[l])]
    for i, (x, y, r, t) in enumerate([(-.4, .3, 1.55, .5), (.9, -.5, 1.35, -.45), (-1.4, -.9, 1.25, .65), (.6, 1.4, 1.2, -.6), (2.1, .6, 1.05, .55), (-2.3, .9, 1.0, -.5), (.1, -2.0, 1.05, .6), (-.9, 2.3, .85, .7), (2.3, -1.6, .8, -.7), (-2.9, -.8, .7, .5), (-.6, -.5, 1.2, -.35), (1.4, .6, 1.0, .3)]):
        a = math.atan2(y, x) + dice.uniform(-.5, .5); p.append(slab(500 + i, r, (x, y, r * .45), "ice", (.30, .85, 1.15), (dice.uniform(-.25, .25), t, a)))
    for i, (x, y) in enumerate(spread(dice, 34, .8, 4.0)):
        r = dice.uniform(.24, .55); q = (dice.uniform(-.5, .5), dice.uniform(-.8, .8), dice.random() * 6.28)
        if l == 0 or i % 2 == 0: p.append(slab(600 + i, r, (x, y, .20 + r * .3), "ice", (.42, .8, 1.0), q))
    for i, (x, y) in enumerate(spread(dice, 44, 2.0, 5.0)):
        r = dice.uniform(.06, .18); q = tilted(dice, .8)
        if l == 0: p.append(slab(700 + i, r, (x, y, r * .3 + max(0, height(x, y))), "ice", (.6, .9, .7), q))
    return p
# An armful, as carried by one person: about half a metre
def load_ice(l): return [slab(810, .25, (0, 0, .20), "ice", (.8, 1, .75), (.2, .2, .4)), slab(811, .13, (.12, .12, .35), "ice", (.7, 1, .9), (.4, .5, 0)), slab(812, .11, (-.10, -.12, .34), "ice", (1, .7, .9), (.7, 0, 1))]
def load_regolith(l): return [stone(820, .28, (0, 0, .17), "grit", (110, 30)[l], 5, (1, 1, .72), (0, 0, 0), .16, 1.2), stone(821, .12, (.10, .15, .27), "gritrock", (30, 10)[l], 9), stone(822, .08, (-.13, -.05, .32), "gritrock", (20, 8)[l], 9)]
def load_metals(l): return [stone(830, .28, (0, 0, .20), "orerock", (120, 36)[l], 14, (1, .9, .85)), stone(831, .11, (.12, .13, .36), "orerock", (30, 10)[l], 10), stone(832, .09, (-.12, .10, .37), "orerock", (24, 8)[l], 10)]

# ---- the cargo drone: stands on its skids, X is forward ----------------------------------------------------------
ARM, HUB = 1.42, 1.62   # rotors: how far out along X and Y, and how high. Game::drawDrones knows them too
mat("carbon", (0.030, 0.031, 0.034), 0.45); mat("blade", (0.055, 0.056, 0.060), 0.35); mat("tip", (0.62, 0.36, 0.03), 0.5); mat("navred", (1.0, 0.10, 0.05), 0.4, 0, 3.0); mat("navgreen", (0.10, 1.0, 0.35), 0.4, 0, 3.0)
def band(x, y, r, z0, z1, thick, m, n): # a thin hoop round a rotor
    vs = [(x + q * cos(2 * pi * k / n), y + q * sin(2 * pi * k / n), z) for k in range(n) for q, z in ((r, z0), (r + thick, z0), (r + thick, z1), (r, z1))]
    return closed(vs, [(k * 4 + j, k * 4 + (j + 1) % 4, (k + 1) % n * 4 + (j + 1) % 4, (k + 1) % n * 4 + j) for k in range(n) for j in range(4)], M[m], True)
BODY = Shell([(-1.08, .24, 1.08, 1.28, .55), (-1.00, .36, 1.00, 1.38, .5), (-.80, .45, .94, 1.46, .45), (.15, .47, .92, 1.50, .45), (.70, .42, .94, 1.44, .48), (.98, .33, 1.00, 1.33, .55), (1.12, .20, 1.07, 1.23, .7)])
def drone(l):
    near = l == 0; p = [BODY.body("hullw", (24, 12)[l])]; F = (lambda a: a, lambda a: 180 - a)
    for A in F: # the stripe in the colony's colour, and the seams of the covers
        p.append(BODY.patch([(-.95, A(-12)), (.95, A(-12)), (.95, A(8)), (-.95, A(8))], "teamw", .006, 5, 2))
        if near: p += [BODY.patch([(x, A(-30)), (x + .012, A(-30)), (x + .012, A(88)), (x, A(88))], "seal", .004, 1, 8) for x in (-.62, .42)] + [BODY.patch([(-.52, A(18)), (-.22, A(18)), (-.22, A(34)), (-.52, A(34))], "seal", .005, 2, 2)]
    p.append(BODY.patch([(-.55, 60), (.36, 60), (.36, 120), (-.55, 120)], "teamw", .008, 3, 3))
    p += [box((1.15, .70, .17), (-.18, 0, .86), M["goldfoil"], .03 if near else 0, 1), box((.16, .30, .16), (1.06, 0, 1.00), M["carbon"], .02 if near else 0, 1), ball(.095, (1.14, 0, .93), M["screen"], (14, 6)[l])] # battery in gold foil, camera under the nose
    p += [cyl(.055, .05, (1.09, s * .17, 1.13), M["headlamp"], "X", (12, 6)[l]) for s in (1, -1)]
    for sx in (1, -1):
        for sy in (1, -1):
            x, y = sx * ARM, sy * ARM; a = Vector((sx * .46, sy * .34, 1.20)); c = Vector((x, y, 1.33)); d = (c - a).normalized()
            p += [rod(a, c, .062, M["carbon"], (12, 6)[l]), cyl(.150, .20, (x, y, 1.36), M["alloy"], "Z", (20, 8)[l], .015 if near else 0), cyl(.105, .12, (x, y, 1.51), M["frame2"], "Z", (16, 6)[l])]
            p.append(band(x, y, 1.235, 1.45, 1.56, .022, "teamw" if sx > 0 else "hullw", (36, 16)[l]))
            for k in range(3): # what holds the hoop
                t = math.atan2(sy, sx) + pi / 3 + k * 2 * pi / 3; p.append(rod((x + .12 * cos(t), y + .12 * sin(t), 1.30), (x + 1.24 * cos(t), y + 1.24 * sin(t), 1.47), .017, M["carbon"], (6, 4)[l]))
            q = 1.28 / math.sqrt(2); p.append(cyl(.050, .09, (x + sx * q, y + sy * q, 1.55), M["navred" if sy > 0 else "navgreen"], "Z", (10, 5)[l])) # left red, right green
            if near:
                p += [rod(a + d * .05, a + d * .17, .085, M["alloy"], 12), rod(c - d * .30, c - d * .20, .080, M["alloy"], 12), rod(a + Vector((0, 0, .075)), c + Vector((0, 0, .055)), .014, M["seal"], 5)] # clamps and the cable to the motor
                p += [cyl(.165, .012, (x, y, 1.30 + k * .035), M["frame2"], "Z", 20) for k in range(4)] # cooling fins
    for s in (1, -1): # skids of bent tube, with shoes
        p += tube([(-1.10, s * .80, .12), (-.92, s * .80, .045), (.92, s * .80, .045), (1.14, s * .80, .17)], .036, "carbon", (8, 4)[l]) if near else [rod((-1.05, s * .80, .05), (1.08, s * .80, .05), .04, M["carbon"], 4)]
        for x in (-.58, .58): p += tube([(x, s * .80, .05), (x * .97, s * .70, .50), (x * .85, s * .36, .98)], .030, "alloy", 7) if near else [rod((x, s * .80, .05), (x * .85, s * .36, .98), .032, M["alloy"], 4)]
        if near: p += [box((.26, .10, .030), (x, s * .80, .018), M["seal"], .008) for x in (-.75, .75)]
    p += [cyl(.125, .30, (0, 0, .69), M["frame2"], "Y", (18, 8)[l]), *[box((.20, .035, .26), (0, s * .19, .72), M["ochre"], .01 if near else 0, 1) for s in (1, -1)]] # winch
    if near:
        p += [cyl(.165, .022, (0, s * .135, .69), M["alloy"], "Y", 20) for s in (1, -1)] + [cyl(.132, .010, (0, -.10 + k * .025, .69), M["seal"], "Y", 16) for k in range(9)]
        p += [b(-.98, -.66, -.16 + k * .055, -.145 + k * .055, 1.40, 1.50, M["alloy"]) for k in range(7)] # cooling ribs
        p += [cyl(.085, .07, (.62, 0, 1.49), M["seal"], "Z", 16, .01), cyl(.060, .05, (.62, 0, 1.55), M["screen"], "Z", 14, .01), rod((-.86, .26, 1.4), (-.92, .28, 2.02), .008, M["seal"], 5), cyl(.05, .06, (-.88, -.24, 1.48), M["hullw"], "Z", 12)] # eyes and ears
        p += [cyl(.035, .03, (-1.09, s * .13, 1.18), M["taillamp"], "X", 10) for s in (1, -1)]
    return p
def drone_rotor(l): # turns about its own origin. Two broad blades above, two below: the air is thin
    p = [cyl(.060, .26, (0, 0, .01), M["alloy"], "Z", (12, 6)[l])]
    for z, a in ((.09, 0.0), (-.07, pi / 2)):
        p.append(cyl(.085, .05, (0, 0, z), M["frame2"], "Z", (14, 6)[l]))
        for s in (0, 1):
            rows = [(.06, .040, .030, .35), (.16, .055, .022, .40), (.34, .130, .014, .36), (.62, .125, .011, .25), (.90, .098, .008, .17), (1.05, .080, .006, .13), (1.17, .046, .004, .11)]; rows = rows if l == 0 else [rows[0], rows[2], rows[5], rows[6]]
            def section(x, w, h, turn): return [(x, u * cos(turn) - v * sin(turn), u * sin(turn) + v * cos(turn)) for u, v in ((-w, 0), (-w * .3, h), (w * .55, h * .7), (w, 0), (w * .55, -h * .4), (-w * .3, -h * .4))]
            for part, m in ((rows[:-1], "blade"), (rows[-2:], "tip")): o = skin([section(*q) for q in part], M[m]); o.data.transform(Matrix.Translation((0, 0, z)) @ Matrix.Rotation(a + s * pi, 4, "Z")); p.append(o)
    return p
def drone_cable(l): return [cyl(.009, 1.0, (0, 0, -.5), M["seal"], "Z", (5, 3)[l])] # hangs down 1 m from its origin; the game stretches it
def drone_hook(l): # the grab at its end: four bent jaws
    p = [cyl(.11, .16, (0, 0, .0), M["ochre"], "Z", (16, 6)[l], .015 if l == 0 else 0), cyl(.055, .10, (0, 0, .11), M["alloy"], "Z", (12, 5)[l]), cyl(.15, .035, (0, 0, -.07), M["frame2"], "Z", (16, 6)[l])]
    for k in range(4):
        c, s = cos(k * pi / 2), sin(k * pi / 2); q = [(c * r, s * r, z) for r, z in ((.13, -.07), (.36, -.17), (.45, -.34), (.40, -.50), (.27, -.60))]
        p += tube(q, .026, "alloy", 7) if l == 0 else [rod(q[0], q[2], .03, M["alloy"], 4), rod(q[2], q[4], .03, M["alloy"], 4)]
        if l == 0: p += [rod((c * .07, s * .07, .03), (c * .30, s * .30, -.13), .016, M["chrome"], 6), box((.11, .11, .03), (c * .27, s * .27, -.60), M["frame2"], .006, 1, (0, 0, k * pi / 2))]
    return p

# ---- all of it ------------------------------------------------------------------------------------------------
THINGS = {k: (f, 2) for k, f in (("dep_ice", dep_ice), ("dep_regolith", dep_regolith), ("dep_metals", dep_metals), ("load_ice", load_ice), ("load_regolith", load_regolith), ("load_metals", load_metals), ("drone", drone), ("drone_rotor", drone_rotor), ("drone_cable", drone_cable), ("drone_hook", drone_hook))}
bpy.ops.object.select_all(action="SELECT"); bpy.ops.object.delete()
groups = [[join(f(l), f"{k}_lod{l}")] for k, (f, n) in THINGS.items() if not only or k in only for l in range(n)]
hung = [g[0] for g in groups if any(w in g[0].name for w in ("rotor", "cable", "hook"))] # these are not on the ground
for o in hung: o.location.z = 4
finished(groups, .38)
for o in hung: o.location.z = 0
if only:
    for k in only:
        h = max(v.co.z for v in bpy.data.objects[k + "_lod0"].data.vertices); w = max(abs(v.co.x) for v in bpy.data.objects[k + "_lod0"].data.vertices)
        for l in (0, 1): look(f"{k}_{l}", f"{k}_lod{l}", (w * 2.0, -w * 2.2, w * 1.3), (0, 0, h * .4), 50)
else: export(OUT + "outdoors.glb")
