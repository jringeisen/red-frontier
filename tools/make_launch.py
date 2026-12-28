# Builds assets/models/launch.glb: the launch site of the Space age, the rocket in six pieces, the hook of the crane and the truck
# with provisions. The site looks along +X. The rocket stands on the ring at (ROCKET, 0), its foot DECK high; its pieces have their
# own places in it, so each is drawn at the same spot. These numbers must agree with src/client/launchsite.h. Y here is -Z there.
# Run: Blender -b --factory-startup -P tools/make_launch.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; wanted = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_town.py")).read(), "make_town.py", "exec"))
R = random.Random(83)
T, ROCKET, TOWER, DECK, JIB = .30, -2.0, -10.5, 3.2, 56.0
CUTS = (0, 6.0, 14.5, 22.0, 27.5, 34.0, 42.0) # where the rocket's pieces meet
HULL = 2.6
IN_THE_AIR = tuple("rocket%d" % i for i in range(6)) + ("crane_hook", "rocket_frost", "launch_crane", "launch_arms")
mat("hull", (0.66, 0.655, 0.63), 0.36, 0, 0, "round"); mat("tiles", (0.030, 0.030, 0.034), 0.62, 0, 0, "slate"); mat("inox", (0.50, 0.505, 0.51), 0.28, 0.85); mat("nozzle", (0.15, 0.125, 0.11), 0.38, 0.85); mat("soot", (0.05, 0.047, 0.045), 0.9)
mat("cockpit", (0.02, 0.03, 0.04), 0.06); mat("redlamp", (1.0, 0.10, 0.06), 0.4, 0, 3.0); mat("flood", (1.0, 0.95, 0.85), 0.3, 0, 2.6); mat("steelred", (0.29, 0.066, 0.038), 0.6); mat("steelwhite", (0.52, 0.52, 0.50), 0.5); mat("tankwhite", (0.60, 0.60, 0.58), 0.4, 0, 0, "round"); mat("frost", (0.80, 0.84, 0.86), 0.7); mat("line", (0.50, 0.49, 0.46), 0.9)
M["teamgloss"] = material("team", (0.9, 0.35, 0.08), 0.4)

def around(n, r, start=0.0): return [(start + 2 * pi * i / n, r * cos(start + 2 * pi * i / n), r * sin(start + 2 * pi * i / n)) for i in range(n)]
def turnabout(prof, m, n=40): return lathe(prof, (0, 0, 0), m, n)
def patch(a0, a1, z0, z1, r, m, n=6, r1=None): # a piece of the skin, a little outside it
    r1 = r if r1 is None else r1; vs = [((r if k == 0 else r1) * cos(a0 + (a1 - a0) * i / n), (r if k == 0 else r1) * sin(a0 + (a1 - a0) * i / n), (z0, z1)[k]) for k in (0, 1) for i in range(n + 1)]
    return mesh(vs, [(i, i + 1, i + n + 2, i + n + 1) for i in range(n)], M[m], True)
def shell(z0, z1, m="hull"): # hull with flat ends, a seam ring at both
    return [turnabout([(0, z0), (HULL - .12, z0), (HULL, z0 + .03), (HULL, z1 - .03), (HULL - .12, z1), (0, z1)], m), cyl(HULL + .025, .10, (0, 0, z0 + .10), M["steel"], "Z", 40), cyl(HULL + .025, .08, (0, 0, z1 - .10), M["steel"], "Z", 40)]
def cable_duct(z0, z1, a): c, s = cos(a), sin(a); return [box((.20, .34, z1 - z0 - .3), (c * (HULL + .06), s * (HULL + .06), (z0 + z1) / 2), M["steelwhite"], .05, 2, (0, 0, a))]
def belly(z0, z1): # dark tiles on the side that meets the air
    return [patch(pi / 2 - 1.05, pi / 2 + 1.05, z0 + .16, z1 - .15, HULL + .022, "tiles", 14)]

# ---- the rocket ---------------------------------------------------------------------------------------
def nozzle(x, y, z, r, h):
    prof = [(r * (.30 + .70 * math.sqrt(k / 9)), -h * k / 9) for k in range(10)]; full = prof + [(q * .93, u) for q, u in prof[::-1]]
    p = [lathe([(r * .30, .5), (r * .42, .42), (r * .42, .12), (r * .30, 0)][::-1], (x, y, z), "inox", 14), lathe(full[::-1], (x, y, z), "nozzle", 22), torus_at((x, y, z - h * .45), r * .80, .035, "copper"), torus_at((x, y, z - h), r * .985, .03, "inox")]
    return p + [rod((x + cos(a) * r * .5, y + sin(a) * r * .5, z + .35), (x + cos(a) * r * .75, y + sin(a) * r * .75, z - h * .42), .035, M["copper"], 6) for a in (.4, 2.5, 4.6)]
def torus_at(at, r, thick, m, n=22): bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=thick, major_segments=n, minor_segments=6, location=at); return finish(bpy.context.object, M[m])
def rocket0(): # engines, skirt, legs folded against it, fins
    z0, z1 = 1.6, CUTS[1]; p = [turnabout([(0, z0 + .35), (HULL - .25, z0 + .35), (HULL - .10, z0), (HULL + .06, z0), (HULL + .06, z0 + 1.0), (HULL, z0 + 1.1), (HULL, z1 - .03), (HULL - .12, z1), (0, z1)], "hull"), cyl(HULL + .07, .34, (0, 0, z0 + .22), M["soot"], "Z", 40), cyl(HULL + .025, .08, (0, 0, z1 - .1), M["steel"], "Z", 40)]
    p += nozzle(0, 0, z0 + .3, .62, 1.75) + [q for a, x, y in around(6, 1.62) for q in nozzle(x, y, z0 + .3, .62, 1.75)]
    for a, c, s in around(4, 1, pi / 4): # legs
        q = lambda r, u: Vector((c * r, s * r, u)); w = Vector((-s, c, 0))
        p += [box((.42, .95, 3.9), q(HULL + .16, 3.9), M["steelwhite"], .10, 2, (0, 0, a)), box((.12, .62, 3.3), q(HULL + .38, 3.95), M["tiles"], .03, 1, (0, 0, a)), rod(q(HULL + .30, 2.1) + w * .3, q(HULL + .30, 5.6) + w * .3, .06, M["inox"], 8), rod(q(HULL + .30, 2.1) - w * .3, q(HULL + .30, 5.6) - w * .3, .06, M["inox"], 8), cyl(.42, .16, tuple(q(HULL + .22, 1.85)), M["inox"], "Z", 14, .02)]
    for s in (1, -1): # fins, to the left and right of the belly
        v = [(s * (HULL - .05), y, z) for y in (-.13, .13) for z in (1.75, 5.9)] + [(s * (HULL + 2.5), y, z) for y in (-.05, .05) for z in (1.75, 3.1)]
        p += [solid(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "tiles"), rod((s * (HULL + 2.5), 0, 1.72), (s * (HULL + 2.5), 0, 3.15), .09, M["inox"], 8)]
    return p + belly(z0 + 1.0, z1), []
def solid(vs, fs, m): o = mesh(vs, fs, M[m]); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT"); return o
def rocket1(): z0, z1 = CUTS[1:3]; return shell(z0, z1) + belly(z0, z1) + cable_duct(z0, z1, -1.0) + cable_duct(z0, z1, -2.2) + [cyl(HULL + .02, .05, (0, 0, z), M["steelwhite"], "Z", 40) for z in (z0 + 2.8, z0 + 5.6)] + [box((.16, .5, .5), (cos(pi) * HULL, 0, z0 + .9), M["inox"], .03)], []
def rocket2(): # a coloured band, an emblem: the green planet
    z0, z1 = CUTS[2:4]; p = shell(z0, z1) + belly(z0, z1) + cable_duct(z0, z1, -1.0) + cable_duct(z0, z1, -2.2) + [patch(pi / 2 + 1.06, 5 * pi / 2 - 1.06, z1 - 1.5, z1 - .5, HULL + .018, "teamgloss", 26)]
    for a in (0, -pi / 2, pi): # Mars, half green, with a ring
        k = lambda u, w: (cos(a + u / HULL) * (HULL + .03), sin(a + u / HULL) * (HULL + .03), z0 + 3.0 + w)
        for lo, hi, m in ((-pi / 2, pi / 2, "crossgreen2"), (pi / 2, 3 * pi / 2, "marsred")): n = 14; p.append(mesh([k(0, 0)] + [k(1.05 * cos(lo + (hi - lo) * i / n), 1.05 * sin(lo + (hi - lo) * i / n)) for i in range(n + 1)], [(0, i + 1, i + 2) for i in range(n)], M[m], True))
    return p, []
def rocket3(): # between the tanks and the crew: thrusters, radiators, folded sun wings
    z0, z1 = CUTS[3:5]; p = shell(z0, z1) + belly(z0, z1)
    for a in (-.75, -2.39): p += [patch(a - .42, a + .42, z0 + .7, z1 - .7, HULL + .05, "steelwhite", 6), patch(a - .38, a + .38, z0 + .8, z1 - .8, HULL + .07, "solar", 6)]
    for a in (0, pi, -pi / 2): p += [box((.3, .7, .7), (cos(a) * HULL, sin(a) * HULL, z1 - 1.0), M["steel"], .06, 2, (0, 0, a))] + [cyl(.11, .22, (cos(a) * (HULL + .22) - sin(a) * u, sin(a) * (HULL + .22) + cos(a) * u, z1 - 1.0 + w), M["nozzle"], "Z", 10, 0, .06) for u, w in ((-.2, .25), (.2, .25), (-.2, -.25), (.2, -.25))]
    return p + [patch(-.16, .16, z0 + .6, z0 + 2.6, HULL + .03, "grey", 3), patch(pi - .16, pi + .16, z0 + .6, z0 + 2.6, HULL + .03, "grey", 3)], []
def rocket4(): # where the crew lives: a row of windows, the hatch towards the tower
    z0, z1 = CUTS[4:6]; p = shell(z0, z1) + belly(z0, z1)
    for z, n in ((z0 + 4.4, 9),):
        for i in range(n): a = pi / 2 + 1.25 + (2 * pi - 2.5) * (i + .5) / n; c, s = cos(a), sin(a); p += [rod((c * (HULL - .1), s * (HULL - .1), z), (c * (HULL + .06), s * (HULL + .06), z), .40, M["steel"], 18), rod((c * (HULL - .1), s * (HULL - .1), z), (c * (HULL + .075), s * (HULL + .075), z), .31, M["winlit" if i % 3 else "cockpit"], 18)]
    a = pi; p += [patch(a - .24, a + .24, z0 + .35, z0 + 2.65, HULL + .03, "steel", 4), patch(a - .20, a + .20, z0 + .45, z0 + 2.55, HULL + .05, "steelwhite", 4), rod((-HULL - .10, .25, z0 + 1.4), (-HULL - .10, -.1, z0 + 1.4), .04, M["yellow"], 6)]
    return p + [patch(-1.1, -.30, z0 + 1.2, z0 + 2.4, HULL + .02, "teamgloss", 5)], []
def nose_r(t): return HULL * math.sqrt(max(0, 1 - t ** 2.0)) * (1 - .06 * t) # radius of the nose at t = 0 .. 1
def rocket5():
    z0, z1 = CUTS[5:7]; L = z1 - z0; prof = [(0, z0), (HULL - .12, z0)] + [(nose_r(k / 18), z0 + .03 + (L - .03) * k / 18) for k in range(18)] + [(nose_r(.975), z0 + L * .975), (0, z1)]
    p = [turnabout(prof, "hull"), cyl(HULL + .025, .10, (0, 0, z0 + .10), M["steel"], "Z", 40)]; at = lambda a, t, o: (cos(a) * (nose_r(t) + o), sin(a) * (nose_r(t) + o), z0 + .03 + (L - .03) * t)
    def cap(a0, a1, t0, t1, m, o=.03, n=10, k=8): return mesh([at(a0 + (a1 - a0) * i / n, t0 + (t1 - t0) * j / k, o) for j in range(k + 1) for i in range(n + 1)], [(j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i) for j in range(k) for i in range(n)], M[m], True)
    p.append(cap(pi / 2 - 1.05, pi / 2 + 1.05, .02, .93, "tiles", .022, 14))
    for i in range(4): a = -pi / 2 + (i - 1.5) * .44; p += [cap(a - .20, a + .20, .30, .52, "steel", .025, 4, 4), cap(a - .165, a + .165, .325, .495, "cockpit", .045, 4, 4)] # the pilots' windows
    for s in (1, -1): # small wings that steer
        v = [(s * (nose_r(t) - .1), y, z0 + L * t) for y in (-.10, .10) for t in (.06, .50)] + [(s * (HULL + 1.35), y, z) for y in (-.04, .04) for z in (z0 + .7, z0 + 2.2)]
        p.append(solid(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "tiles"))
    return p + [rod((0, 0, z1 - .1), (0, 0, z1 + .55), .035, M["inox"], 6)], []
mat("crossgreen2", (0.05, 0.30, 0.12), 0.45); mat("marsred", (0.52, 0.13, 0.05), 0.45)

# ---- the site -----------------------------------------------------------------------------------------
def sphere_tank(x, y, r): # deep-cold fuel, on legs
    z = T + r + 1.3; bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=18, radius=r, location=(x, y, z)); p = [finish(bpy.context.object, M["tankwhite"])]; bpy.ops.object.shade_smooth()
    p += [rod((x + cos(a) * r * .98, y + sin(a) * r * .98, T - .1), (x + cos(a) * r * .98, y + sin(a) * r * .98, z), .15, M["steelwhite"], 10) for a, _, _ in around(8, 1)] + [torus_at((x, y, z), r + .03, .09, "steelwhite", 32), torus_at((x, y, z + r * .97), r * .28, .03, "yellow", 16)]
    p += [q for (a, _, _), (c, _, _) in zip(around(8, 1), around(8, 1, pi / 4)) for q in [rod((x + cos(a) * r * .98, y + sin(a) * r * .98, T + .2), (x + cos(c) * r * .98, y + sin(c) * r * .98, z - .5), .03, M["steel"], 5)]]
    p += [cyl(.35, .5, (x, y, z + r + .15), M["steel"], "Z", 12), rod((x, y, z + r + .4), (x, y, z + r + 1.5), .05, M["steel"], 6), torus_at((x, y, z + r * .55), r * .838, .025, "teamplain", 32)]
    n = 13; st = [(x + cos(-.3 + k * .16) * (r + .5), y + sin(-.3 + k * .16) * (r + .5), T + (z + .1 - T) * k / n) for k in range(n + 1)] # stairs that wind round it
    for u, v in zip(st, st[1:]): p += [rod(u, v, .05, M["yellow"], 5), rod((u[0], u[1], u[2] + 1), (v[0], v[1], v[2] + 1), .025, M["yellow"], 5), rod(u, (u[0], u[1], u[2] + 1), .02, M["yellow"], 4)]
    return p
def lightmast(x, y, a, h=13.0):
    p = truss((x, y, T - .1), (x, y, T + h), 1.0, .5, "steelwhite", 8, .05, 4, .022) + [b(x - .8, x + .8, y - .8, y + .8, T - .1, T + .25, M["concrete"], .04)]
    return p + spin([b(-.12, .05, -1.5, 1.5, -.2, 1.2, M["steel"], .02)] + [box((.18, .62, .48), (.12, -1.0 + i, .15 + j * .65), M["flood"], .02, 1, (0, .35, 0)) for i in range(3) for j in range(2)], a, x, y, T + h)
def arm(z, wide, m, crew=False): # from the tower to the skin of the rocket
    x0, x1 = TOWER + 2.3, ROCKET - HULL - (.12 if crew else .35); p = [b(x0, x1, -wide / 2, wide / 2, z - .12, z, M["steel"])]
    for s in (-1, 1):
        y = s * wide / 2; n = 4; p += [rod((x0, y, z + u), (x1, y, z + u), .06, M[m], 6) for u in (-.75, .0, 1.1)] + [rod((x0 + (x1 - x0) * i / n, y, z - .75 * (i % 2)), (x0 + (x1 - x0) * (i + 1) / n, y, z - .75 * ((i + 1) % 2)), .04, M[m], 5) for i in range(n)] + [rod((x0 + (x1 - x0) * i / n, y, z - .75), (x0 + (x1 - x0) * i / n, y, z + 1.1), .035, M[m], 5) for i in range(n + 1)]
    if crew: p += [b(x0 + .3, x1 - 2.0, -wide / 2 + .04, wide / 2 - .04, z + 2.3, z + 2.42, M["steelwhite"], .02), b(x1 - 1.9, x1, -1.0, 1.0, z - .05, z + 2.55, M["white"], .05), b(x1 - 1.4, x1 - .6, -1.02, 1.02, z + 1.1, z + 1.9, M["winlit"])] + [rod((x0 + .4 + i, s * wide / 2, z + 1.1), (x0 + .4 + i, s * wide / 2, z + 2.35), .03, M[m], 5) for i in range(3) for s in (-1, 1)]
    else: p += tube([(x0, -.25, z + .2), (x1 + .1, -.25, z + .2)], .13, "silver", 8) + tube([(x0, .25, z + .2), (x1 + .1, .25, z + .2)], .10, "ring", 8) + [b(x1 - .1, x1 + .33, -.5, .5, z - .05, z + .55, M["steel"], .04)]
    return p
def tower():
    x, w, H, m = TOWER, 2.2, 54.0, "steelred"; n = 15; s = (H - T) / n; p = [b(x - 3.4, x + 3.0, -3.4, 3.4, T - .1, T + .5, M["concrete"], .06)]
    for a in (-1, 1):
        for c in (-1, 1): p += [box((.42, .42, H - T), (x + a * w, c * w, (H + T) / 2), M[m], .03), b(x + a * w - .5, x + a * w + .5, c * w - .5, c * w + .5, T + .4, T + .85, M["concretedark"], .03)]
    for k in range(n):
        z0, z1 = T + .5 + k * s, T + .5 + (k + 1) * s - (.5 if k == n - 1 else 0)
        for (a, c), (d, e) in (((1, 1), (-1, 1)), ((-1, 1), (-1, -1)), ((-1, -1), (1, -1)), ((1, -1), (1, 1))): p += [rod((x + a * w, c * w, z1), (x + d * w, e * w, z1), .13, M[m], 6), rod((x + a * w, c * w, z0 if k % 2 else z1), (x + d * w, e * w, z1 if k % 2 else z0), .075, M[m], 5)]
        if k % 2: p += [b(x - w, x + w, -w, w, z1 - .04, z1 + .04, M["steel"])] + [q for i in range(4) for u, v in [((-1, -1), (1, -1)) if i == 0 else ((1, -1), (1, 1)) if i == 1 else ((1, 1), (-1, 1)) if i == 2 else ((-1, 1), (-1, -1))] for q in [rod((x + u[0] * w, u[1] * w, z1 + 1), (x + v[0] * w, v[1] * w, z1 + 1), .03, M["yellow"], 5)]]
        if k % 3 == 1: p += [box((.25, .5, .3), (x + w + .2, c * (w - .5), z1 - .4), M["flood"], .03) for c in (-1, 1)]
    p += [b(x - .95, x + .95, -.95, .95, T + .5, H + 2.4, M["ribgrey"], .02), b(x + .95, x + 1.05, -.6, .6, DECK - .85, DECK + 1.4, M["yellow"], .02), b(x + 1.05, x + 1.08, -.03, .03, DECK - .8, DECK + 1.35, M["black"])] # the lift
    p += [b(x - w - .3, x + w + .3, -w - .3, w + .3, H, H + .3, M["steel"], .03)] + ladder(x - w - .25, 1.0, T + .5, H, pi, .5, "yellow")
    return p + tube([(x + 1.6, 1.5, T), (x + 1.6, 1.5, DECK + 20.1), (x + 2.4, .3, DECK + 20.2)], .16, "silver", 8) + tube([(x + 1.6, -1.5, T), (x + 1.6, -1.5, DECK + 9.6), (x + 2.4, -.3, DECK + 9.7)], .16, "silver", 8)
def launch_crane(): # stands on top of the tower and swings aside before the ship leaves: its axis is the tower's
    x, H, q = TOWER, 54.0, JIB; p = truss((x, 0, H + .3), (x, 0, q + 4.2), 1.9, 1.2, "yellow", 4, .09, 4, .04) + [b(x + .5, x + 2.0, -1.7, -.6, q - .7, q + .9, M["white"], .06), b(x + 1.95, x + 2.03, -1.6, -.7, q - .1, q + .7, M["cockpit"])]
    for c in (-.55, .55): p += [rod((x - 6.5, c, q), (ROCKET + 2.2, c, q), .10, M["yellow"], 6)]
    p += [rod((x - 6.5, 0, q + 1.15), (ROCKET + 2.0, 0, q + 1.15), .10, M["yellow"], 6)]; L = ROCKET + 2.2 - (x - 6.5); k = 14
    for i in range(k):
        u, v = x - 6.5 + L * i / k, x - 6.5 + L * (i + 1) / k; p += [rod((u, c, q), ((u + v) / 2, 0, q + 1.15), .04, M["yellow"], 5) for c in (-.55, .55)] + [rod(((u + v) / 2, 0, q + 1.15), (v, c, q), .04, M["yellow"], 5) for c in (-.55, .55)] + [rod((v, -.55, q), (v, .55, q), .035, M["yellow"], 5)]
    p += [rod((x, 0, q + 4.2), (ROCKET - .5, 0, q + 1.2), .035, M["cable"], 5), rod((x, 0, q + 4.2), (x - 6.3, 0, q + 1.2), .035, M["cable"], 5), b(x - 6.6, x - 4.6, -.8, .8, q - 1.7, q - .1, M["concretedark"], .04), b(ROCKET - .7, ROCKET + .7, -.65, .65, q - .32, q - .08, M["steel"], .03), rod((x, 0, q + 4.2), (x, 0, q + 7.5), .05, M["steel"], 6), cyl(.16, .3, (x, 0, q + 7.6), M["redlamp"], "Z", 10)]
    return spin(p, 0, -TOWER), []
def launch_arms(): # so do the arms
    m = "steelred"; return spin(arm(DECK + 9.5, 1.6, m) + arm(DECK + 20.0, 1.6, m) + arm(DECK + CUTS[4] + .35, 2.0, m, True), 0, -TOWER), []
def launchsite():
    p = [b(-19.5, 19.5, -19.5, 19.5, -4.6, T - .03, M["concretedark"], .06), b(-19.1, 19.1, -19.1, 19.1, T - .08, T, M["concrete"])]
    seams = [b(-19.1, 19.1, k * 4.8 - .03, k * 4.8 + .03, T - .02, T + .006, M["black"]) for k in range(-3, 4) if k] + [b(k * 4.8 - .03, k * 4.8 + .03, -19.1, 19.1, T - .02, T + .006, M["black"]) for k in range(-3, 4) if k]; p += seams
    p += [b(6.5, 19.4, -3.4, 3.4, T - .05, T + .02, M["asphalt"]), b(9.5, 15.5, -15.5, 15.5, T - .05, T + .018, M["asphalt"])] + [b(17.5 - k * 2.4, 18.9 - k * 2.4, -.08, .08, T, T + .03, M["line"]) for k in range(5)] + [b(9.7, 15.3, s * 15.3 - .06, s * 15.3 + .06, T, T + .028, M["line"]) for s in (-1, 1)]
    # The pad: a raised ring over the flame trench
    x = ROCKET; p += [lathe([(0, DECK - .55), (2.15, DECK - .55)], (x, 0, 0), "scorched", 32), lathe([(4.6, T - .1), (4.6, DECK - 1.0), (4.3, DECK - .55), (3.15, DECK - .35), (2.75, DECK - .35), (2.3, DECK - 1.3)], (x, 0, 0), "concrete", 40)]
    p += [box((.5, .9, 2.6), (x + c * 3.05, s * 3.05, DECK + .35), M["steelred"], .05, 1, (0, 0, a)) for a, c, s in around(4, 1, 0)] + [box((.55, .7, .4), (x + c * 2.82, s * 2.82, DECK + 1.62), M["steel"], .05, 1, (0, 0, a)) for a, c, s in around(4, 1, 0)] + [torus_at((x, 0, DECK - .22), 3.42, .09, "ring", 40)]
    p += [rod((x + c * 3.42, s * 3.42, DECK - .4), (x + c * 3.0, s * 3.0, DECK + .15), .05, M["steel"], 6) for a, c, s in around(16, 1, .2)]
    for k in (1, -1): p += rail([(x + cos(a) * 4.45, k * sin(a) * 4.45) for a in [.24 + i * .3375 for i in range(9)]], DECK - .85, 1.0, "yellow") # open in front and towards the tower
    p += [b(TOWER + 1.05, x - 4.3, -.8, .8, DECK - .97, DECK - .85, M["steel"], .02)] + [q for k in (.78, -.78) for q in rail([(TOWER + 1.1, k), (x - 4.4, k)], DECK - .85, 1.0)] # the bridge to the lift
    for s in (1, -1): p += [solid([(x - 1.9, s * 4.0, T - .06), (x + 1.9, s * 4.0, T - .06), (x + 2.3, s * 10.5, T - .06), (x - 2.3, s * 10.5, T - .06), (x - 1.9, s * 4.0, T + .035), (x + 1.9, s * 4.0, T + .035), (x + 2.3, s * 10.5, T + .035), (x - 2.3, s * 10.5, T + .035)], [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], "scorched"), b(x - 1.6, x + 1.6, min(s * 4.0, s * 4.72), max(s * 4.0, s * 4.72), T, DECK - 1.25, M["soot"], .03)] + [b(x + q * 2.45 - .25, x + q * 2.45 + .25, min(s * 4.6, s * 10.8), max(s * 4.6, s * 10.8), T - .05, T + .95, M["concretedark"], .06) for q in (-1, 1)]
    p += [b(x + 4.3 + i * .36, x + 4.66 + i * .36, -1.0, 1.0, T - .05, DECK - .85 - i * .29, M["concrete"]) for i in range(7)] + rail([(x + 4.5, 1.05), (x + 6.9, 1.05)], T, 1.0) + rail([(x + 4.5, -1.05), (x + 6.9, -1.05)], T, 1.0) # steps up to it
    p += tower() + sphere_tank(-13.2, 13.2, 3.6) + sphere_tank(-4.6, 14.4, 3.2)
    for i in range(4): p += vessel(-16.6 + i * 3.0, -14.6, T, 1.15, 9.2 if i % 2 else 8.4, "tankwhite", "teamflat", pi / 2 if i in (0, 3) else None)
    p += rail([(-18.3, -12.6), (-6.0, -12.6), (-6.0, -17.0), (-18.3, -17.0), (-18.3, -12.6)], T, 1.0) + tube([(-17, -13.0, T + .35), (-11.4, -13.0, T + .35), (-11.4, -3.6, T + .35), (TOWER + 1.6, -1.5, T + .35)], .15, "silver", 8) + tube([(-13.2, 9.0, T + .45), (-11.6, 6.0, T + .45), (-11.6, 3.0, T + .45), (TOWER + 1.6, 1.5, T + .45)], .17, "silver", 8) + tube([(-4.6, 10.8, T + .45), (-7.6, 7.6, T + .45), (-11.6, 6.0, T + .45)], .15, "silver", 8)
    # The control building, half in the ground, with a sloping row of windows towards the rocket
    x0, x1, y0, y1 = 3.0, 8.8, 9.2, 18.2; p += [b(x0, x1, y0, y1, T - .1, T + 3.2, M["stone"], .04), b(x0 - .3, x1 + .3, y0 - .3, y1 + .3, T + 3.15, T + 3.45, M["zincflat"], .03), b(x0 + .5, x1 - .6, y0 + .8, y1 - 2.4, T + 3.4, T + 5.4, M["white"], .04), b(x0 + .2, x1 - .3, y0 + .5, y1 - 2.1, T + 5.35, T + 5.6, M["zincflat"], .03), b(x0 + .44, x0 + .52, y0 + 1.0, y1 - 2.6, T + 4.0, T + 5.0, M["winlit"]), b(x0 + .7, x1 - .8, y0 + .74, y0 + .82, T + 4.0, T + 5.0, M["winlit"]), b(x0 - .02, x1 + .02, y0 - .02, y1 + .02, T + 2.6, T + 2.95, M["teamplain"])]
    p += [b(x0 + .43, x0 + .50, y0 + 1.0 + i * 1.12 - .04, y0 + 1.0 + i * 1.12 + .04, T + 3.95, T + 5.05, M["black"]) for i in range(6)] + door(x1, 13.2, T + .05, 0, "white", 1.3, 2.1) + [window(x1, y, T + 1.1, 0, 1.4, 1.0, k % 2 == 0) for k, y in enumerate((10.4, 11.8, 14.9, 16.6))][0] + [q for y in (11.6, 15.6, 17.0) for q in window(x1, y, T + 1.1, 0, 1.2, 1.0, y > 12)]
    p += [cyl(1.3, .10, (6.8, 16.9, T + 3.5), M["steel"], "Z", 20)] + spin([lathe([(0, 0), (.6, .07), (1.1, .25), (1.45, .55), (1.42, .57), (1.08, .29), (.58, .11), (0, .04)], (0, 0, 0), "white", 24), rod((0, 0, .05), (0, 0, .9), .04, M["steel"], 6)], 0, 6.8, 16.9, T + 4.4) + [rod((6.8, 16.9, T + 3.4), (6.8, 16.9, T + 4.45), .14, M["steel"], 8)]
    # A water tower: water dampens the thunder of the engines
    x, y = 14.0, -15.6 + .9; x = 4.0; p += [q for a in (-1, 1) for c in (-1, 1) for q in [rod((x + a * 1.7, y + c * 1.7, T - .1), (x + a * 1.1, y + c * 1.1, T + 10.2), .13, M["steelwhite"], 8)]] + [rod((x + a * 1.4, y + c * 1.4, T + 5), (x + d * 1.4, y + e * 1.4, T + 5), .06, M["steelwhite"], 6) for (a, c), (d, e) in (((1, 1), (-1, 1)), ((-1, 1), (-1, -1)), ((-1, -1), (1, -1)), ((1, -1), (1, 1)))]
    p += [lathe([(0, 0), (1.2, .25), (2.0, 1.0), (2.1, 1.4), (2.1, 3.6), (1.9, 4.0), (0, 4.7)], (x, y, T + 10.0), "tankwhite", 28), cyl(2.12, .5, (x, y, T + 12.6), M["teamplain"], "Z", 28)] + tube([(x, y, T + 10.2), (x, y, T + .4), (x - 3.0, y + 4.6, T + .4), (ROCKET + 2.6, -5.4, T + .4)], .22, "ring", 10) + ladder(x + 2.3, y, T, T + 13.5, 0, .45)
    p += lightmast(17.6, 17.6, -2.45) + lightmast(17.6, -17.6, 2.45) + lightmast(-17.9, 6.0, -.35, 11.0) + lightmast(-17.9, -8.6, .55, 11.0)
    # Where trucks unload: a ramp with crates and a forklift's worth of drums
    p += [b(7.2, 9.3, -9.8, -5.2, T - .05, T + 1.0, M["concretedark"], .05), b(9.27, 9.34, -9.7, -5.3, T + .75, T + .95, M["markyellow"])] + [box((.95, .95, .85), q, M[m], .03, 1, (0, 0, a)) for q, m, a in (((7.8, -9.0, T + 1.43), "wood1", 0), ((7.8, -7.95, T + 1.43), "wood0", .05), ((7.85, -8.5, T + 2.28), "wood2", .2), ((8.0, -6.6, T + 1.43), "steelwhite", 0))]
    fence = [((-19, -19), (19, -19)), ((-19, 19), (19, 19)), ((-19, -19), (-19, 19)), ((19, 4.2), (19, 19)), ((19, -19), (19, -4.2))]
    for u, v in fence:
        u, v = Vector((*u, T)), Vector((*v, T)); d = v - u; k = round(d.length / 3.2)
        p += [rod(u + d * i / k - Vector((0, 0, .1)), u + d * i / k + Vector((0, 0, 1.9)), .04, M["steel"], 6) for i in range(k + 1)] + [rod(u + Vector((0, 0, z)), v + Vector((0, 0, z)), .014, M["steel"], 4) for z in (.15, .6, 1.05, 1.5, 1.85)]
    return p + [b(18.8, 19.2, s * 4.0 - .2, s * 4.0 + .2, T - .1, T + 2.2, M["concretedark"], .03) for s in (-1, 1)] + [cyl(.14, .22, (19.0, s * 4.0, T + 2.3), M["lampwarm"], "Z", 8) for s in (-1, 1)], []
def rocket_frost(): # ice on the cold tanks: a skin with holes, thicker towards the foot of each tank
    vs, fs, n = [], [], 96
    for lo, hi in ((CUTS[1] + .2, CUTS[2] - .15), (CUTS[2] + .2, CUTS[2] + 1.75)): # the emblem stays free
        k = round((hi - lo) / .17); at = len(vs); vs += [((HULL + .035) * cos(2 * pi * i / n), (HULL + .035) * sin(2 * pi * i / n), lo + (hi - lo) * j / k) for j in range(k + 1) for i in range(n)]
        def thick(i, j): a = 2 * pi * i / n; q = Vector((cos(a) * 2.2, sin(a) * 2.2, (lo + (hi - lo) * j / k) * .55)); return noise.noise(q) + .55 * noise.noise(q * 2.7) + .35 * noise.noise(q * 6.1) + .10 - .75 * (j / k) ** 1.6
        for j in range(k):
            for i in range(n): # each square is cut where the ice ends
                c = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]; t = [thick(*q) for q in c]; f = []
                for u in range(4):
                    w = (u + 1) % 4
                    if t[u] > 0: f.append(at + c[u][1] * n + c[u][0] % n)
                    if (t[u] > 0) != (t[w] > 0): s = t[u] / (t[u] - t[w]); a, y = 2 * pi * (c[u][0] + (c[w][0] - c[u][0]) * s) / n, lo + (hi - lo) * (c[u][1] + (c[w][1] - c[u][1]) * s) / k; f.append(len(vs)); vs.append(((HULL + .035) * cos(a), (HULL + .035) * sin(a), y))
                if len(f) > 2: fs.append(tuple(f))
    return [mesh(vs, fs, M["frost"], True)], []
def crane_hook(): # hangs down from z = 0; the game cuts the cable off where it reaches the beam
    return [rod((-.12, 0, -.2), (-.12, 0, 50), .022, M["cable"], 4), rod((.12, 0, -.2), (.12, 0, 50), .022, M["cable"], 4), b(-.35, .35, -.22, .22, -.75, -.1, M["yellow"], .05), torus_at((0, 0, -1.0), .2, .06, "steel", 12)] + [rod((0, 0, -1.1), (a * 1.7, c * 1.7, -2.4), .03, M["cable"], 4) for a in (-1, 1) for c in (-1, 1)], []
def supply_truck(): # with a cold box; its foot is on the road, it drives along +X
    p = [b(-3.4, 3.3, -.45, .45, .55, .80, M["black"], .02), b(-3.5, 1.5, -1.15, 1.15, .85, 3.15, M["ribwhite"], .04), b(-3.55, 1.55, -1.18, 1.18, .82, .95, M["steel"], .02), b(-3.53, -3.49, -.02, .02, .95, 3.05, M["black"]), b(1.5, 1.95, -.7, .7, 2.2, 2.95, M["grey"], .05)] + [b(-2.9, .9, s * 1.17 - .012, s * 1.17 + .012, 1.75, 2.25, M["teamgloss"]) for s in (-1, 1)]
    side = [(1.75, .60), (3.42, .60), (3.46, 1.35), (3.12, 2.35), (2.85, 2.48), (1.75, 2.48)]; n = len(side); p.append(solid([(x, s * 1.08, z) for s in (-1, 1) for x, z in side], [tuple(range(n)), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)], "teamgloss"))
    p += [mesh([(3.47, -.95, 1.42), (3.47, .95, 1.42), (3.155, .90, 2.30), (3.155, -.90, 2.30)], [(0, 1, 2, 3)], M["cockpit"])] + [b(2.1, 2.95, s * 1.085 - .008, s * 1.085 + .008, 1.5, 2.25, M["cockpit"]) for s in (-1, 1)]
    for s in (-1, 1): p += [q for x in (-2.7, -1.75, 2.55) for q in (cyl(.48, .32, (x, s * .92, .48), M["rubber"], "Y", 20, .03), cyl(.27, .34, (x, s * .92, .48), M["steel"], "Y", 12))] + [box((.06, .34, .18), (3.45, s * .72, .95), M["lampwarm"], .02), box((.05, .3, .12), (-3.56, s * .85, .9), M["red"], .02), box((.1, .22, .4), (3.1, s * 1.25, 1.8), M["black"], .02)]
    return p, []

ALL = ["launchsite"] + ["rocket%d" % i for i in range(6)] + ["rocket_frost", "crane_hook", "supply_truck", "launch_crane", "launch_arms"]
build(wanted or ALL, (PRE + "/" if wanted else OUT) + "launch.glb")
