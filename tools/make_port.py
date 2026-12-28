# Builds assets/models/port.glb: the marina with its jetty and boat, and the airport with its planes, as they would really look.
# A model here takes the place of the one with the same name in the older files (make_marina.py, make_airport.py).
# Where things stand must agree with src/client/planes.h, src/app/boats.cpp and src/app/planes.cpp. Y here is -Z there.
# Run: Blender -b --factory-startup -P tools/make_port.py -- <repo dir> <preview dir> [names, separated by commas: only a test]
import sys, os
argv = sys.argv[sys.argv.index("--") + 1:]; wanted = argv[2].split(",") if len(argv) > 2 else None
sys.argv = ["", "--", argv[0], argv[1], "library"]
exec(compile(open(os.path.join(argv[0], "tools/make_town.py")).read(), "make_town.py", "exec"))
R = random.Random(59)
T = .30 # these yards lie higher than the others: the jetty starts at this height, and planes roll .07 above it
IN_THE_AIR = ("jetty", "jetty_head", "boat", "airport", "plane", "cargo_plane", "propeller")
mat("ribblue", (0.075, 0.15, 0.20), 0.6, 0, 0, "ribs"); mat("hullblue", (0.05, 0.15, 0.25), 0.35); mat("hullwhite", (0.58, 0.57, 0.53), 0.45); mat("hullred", (0.20, 0.045, 0.03), 0.7); [mat("plank%d" % i, c, 0.9) for i, c in enumerate(((0.30, 0.235, 0.165), (0.34, 0.275, 0.20), (0.265, 0.21, 0.15)))]; mat("pile", (0.175, 0.13, 0.09), 0.95); mat("weed", (0.05, 0.06, 0.03), 0.95); mat("net", (0.035, 0.12, 0.10), 0.95); mat("rope", (0.36, 0.29, 0.18), 0.95)
mat("orange", (0.70, 0.17, 0.03), 0.55); mat("boxblue", (0.04, 0.13, 0.26), 0.55); mat("ice", (0.72, 0.78, 0.80), 0.35); mat("redlamp", (1.0, 0.10, 0.06), 0.4, 0, 3.0); mat("runway", (0.058, 0.058, 0.061), 0.95, 0, 0, "soil"); mat("tyremark", (0.030, 0.030, 0.032), 0.9)
mat("skinwhite", (0.63, 0.63, 0.61), 0.32); mat("alu", (0.45, 0.46, 0.47), 0.35, 0.7); mat("boot", (0.045, 0.045, 0.05), 0.55); mat("cockpit", (0.02, 0.03, 0.04), 0.06); mat("line", (0.30, 0.30, 0.30), 0.5); mat("teamgloss", (0.9, 0.35, 0.08), 0.35); M["teamgloss"] = material("team", (0.9, 0.35, 0.08), 0.35)

# ---- parts --------------------------------------------------------------------------------------------
def closed(vs, fs, m, smooth=False): # a solid whose faces are turned outwards
    o = mesh(vs, fs, m, smooth); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT"); return o
def skin(loops, m, smooth=True): # a solid through closed loops of equally many points, with flat ends
    n = len(loops[0]); return closed([q for l in loops for q in l], [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(len(loops) - 1) for k in range(n)] + [tuple(range(n)), tuple(range((len(loops) - 1) * n, len(loops) * n))], m, smooth)
def along_x(poly, x0, x1, m, smooth=False): return skin([[(x, y, z) for y, z in poly] for x in (x0, x1)], m, smooth)
def along_y(poly, y0, y1, m, smooth=False): return skin([[(x, y, z) for x, z in poly] for y in (y0, y1)], m, smooth)
def smoothly(rows, steps): # a soft curve through rows of numbers
    out = []
    for i in range(len(rows) - 1):
        a, c, d, e = rows[max(i - 1, 0)], rows[i], rows[i + 1], rows[min(i + 2, len(rows) - 1)]
        for s in range(steps): t = s / steps; out.append(tuple(.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - w) * t * t + (3 * q - p - 3 * r + w) * t ** 3) for p, q, r, w in zip(a, c, d, e)))
    return out + [tuple(rows[-1])]
def torus(at, r, thick, m, axis="Z", n=16): bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=thick, major_segments=n, minor_segments=7, location=at, rotation={"Z": (0, 0, 0), "X": (0, pi / 2, 0), "Y": (pi / 2, 0, 0)}[axis]); return finish(bpy.context.object, M[m])
def coil(x, y, z, r=.24): return [torus((x, y, z + .04 + k * .06), r - k * .02, .04, "rope", "Z", 14) for k in range(3)]
def lifering(x, y, z, axis): return [torus((x, y, z), .24, .06, "orange", axis, 16)] + [box((.13, .13, .13), (x, y + s * .24, z) if axis == "X" else (x + s * .24, y, z), M["hullwhite"], .02) for s in (-1, 1)]
def tub(x, y, z, m="boxblue", w=.80, d=.50, h=.30, full=True): # a fish box with ice in it
    return [b(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z, z + .03, M[m])] + ringbox(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z, z + h, .035, m, 0) + ([b(x - w / 2 + .03, x + w / 2 - .03, y - d / 2 + .03, y + d / 2 - .03, z + .03, z + h - .06, M["ice"])] if full else [])
def pot(x, y, z, a=0.0): # a lobster pot: a wooden floor, hoops and netting
    p = [box((.80, .46, .04), (0, 0, .03), M["wood1"], 0)]
    for k in (-.38, 0, .38): p += (arcband(.21, 0, pi, .03, .025, "wood0", (k, 0, .06), pi / 2, 8))
    return spin(p + [along_x([(.20 * cos(pi * i / 8), .05 + .20 * sin(pi * i / 8)) for i in range(9)], -.36, .36, M["net"])], a, x, y, z)
def buoy(x, y, z, m="orange", r=.17): return [ball(r, (x, y, z), M[m], 12), cyl(.04, .10, (x, y, z + r), M["black"], "Z", 6)]
def iron_bollard(x, y, z): return [cyl(.20, .05, (x, y, z + .02), M["black"], "Z", 14), cyl(.10, .34, (x, y, z + .19), M["black"], "Z", 12, 0, .085), cyl(.15, .09, (x, y, z + .38), M["black"], "Z", 12, .02)]
def digits(text, x, y, z, h, turn, m="mark"): # painted figures, read from their foot
    SEG = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abfgcd"}; w, t = h * .5, h * .13; p = []
    at = {"a": (0, h - t / 2, w, t), "g": (0, h / 2, w, t), "d": (0, t / 2, w, t), "f": (-w / 2 + t / 2, h * .75, t, h / 2), "b": (w / 2 - t / 2, h * .75, t, h / 2), "e": (-w / 2 + t / 2, h * .25, t, h / 2), "c": (w / 2 - t / 2, h * .25, t, h / 2)}
    for i, ch in enumerate(text):
        for s in SEG[ch]: a, c, e, f = at[s]; p.append(box((e, f, .012), (a + (i - (len(text) - 1) / 2) * w * 1.5, c - h / 2, 0), M[m], 0))
    return spin(p, turn, x, y, z)

# ---- the fishing boat: its bow is +X, the water at 0 ---------------------------------------------------
LINES = smoothly([(-3.4, 1.00, .52, .80), (-2.6, 1.14, .62, .78), (-1.0, 1.24, .66, .80), (.6, 1.20, .66, .90), (1.9, .94, .60, 1.06), (2.9, .50, .44, 1.24), (3.6, .06, .10, 1.42)], 4) # x, half its width, draught, height of the side
def hull(lines, body, low, top, plank="plank1", floor=.34, wall=.07):
    hold = lambda v: max(.012, v); p = []
    p.append(skin([[(x, h, .10), (x, h * .97, -k * .22), (x, h * .80, -k * .62), (x, h * .42, -k * .88), (x, .05 * h + .02, -k), (x, -.05 * h - .02, -k), (x, -h * .42, -k * .88), (x, -h * .80, -k * .62), (x, -h * .97, -k * .22), (x, -h, .10)] for x, h, k, u in lines], M[low]))
    for s in (1, -1):
        p.append(skin([[(x, s * h, .09), (x, s * (h * 1.02 + .005), .22), (x, s * h * .9, .22), (x, s * h * .9, .09)] for x, h, k, u in lines], M["hullwhite"])) # the painted waterline
        p.append(skin([[(x, s * h * 1.01, .20), (x, s * h * 1.05, u * .62), (x, s * h * 1.08, u - .20), (x, s * hold(h * 1.08 - wall), u - .20), (x, s * hold(h * 1.05 - wall), u * .62), (x, s * hold(h - wall), .20)] for x, h, k, u in lines], M[body]))
        p.append(skin([[(x, s * h * 1.08, u - .21), (x, s * h * 1.10, u - .03), (x, s * hold(h * 1.10 - wall), u - .03), (x, s * hold(h * 1.08 - wall), u - .21)] for x, h, k, u in lines], M[top]))
        p.append(skin([[(x, s * (h * 1.10 + .03), u - .04), (x, s * (h * 1.10 + .03), u + .02), (x, s * hold(h * 1.10 - wall - .04), u + .02), (x, s * hold(h * 1.10 - wall - .04), u - .04)] for x, h, k, u in lines], M["plank0"])) # the rail
        p.append(skin([[(x, s * (h * 1.075 + .045), u - .27), (x, s * (h * 1.075 + .045), u - .20), (x, s * h * 1.0, u - .20), (x, s * h * 1.0, u - .27)] for x, h, k, u in lines], M["black"])) # rubbing strake
    x, h, k, u = lines[0]; p += [along_x([(-h * 1.05, .16), (h * 1.05, .16), (h * 1.08, u - .2), (-h * 1.08, u - .2)], x - .03, x + .05, M[body]), b(x - .03, x + .05, -h * 1.09, h * 1.09, u - .21, u - .03, M[top]), b(x - .06, x + .08, -h * 1.12, h * 1.12, u - .04, u + .02, M["plank0"])]
    return p + [skin([[(x, h * .99, floor - .04), (x, h * .99, floor), (x, -h * .99, floor), (x, -h * .99, floor - .04)] for x, h, k, u in lines], M[plank], False)]
def boat():
    p = hull(LINES, "hullblue", "hullred", "teamgloss")
    for k in range(-5, 6): # seams between the planks of the deck
        y = k * .20; e = max([l[0] for l in LINES if l[1] * .93 > abs(y)] or [0]); p.append(b(-3.3, min(e, 3.2), y - .008, y + .008, .335, .346, M["black"]))
    # The wheelhouse: a cabin with a band of windows under a roof that shades them
    x0, x1, w = -.15, 1.55, .72
    p += [b(x0, x1, -w, w, .30, 1.32, M["hullwhite"], .03), b(x0, x1, -w, w, 1.86, 1.95, M["hullwhite"], .02), b(x0 + .05, x1 - .05, -w + .05, w - .05, 1.30, 1.88, M["winlit"]), b(x0 - .20, x1 + .28, -w - .13, w + .13, 1.94, 2.00, M["teamgloss"], .02), b(x0 - .015, x1 + .015, -w - .015, w + .015, 1.18, 1.25, M["wood0"])]
    p += [b(x - .035, x + .035, s * w - .035, s * w + .035, 1.30, 1.90, M["hullwhite"]) for s in (-1, 1) for x in (x0 + .03, .42, .98, x1 - .03)] + [b(x1 - .065, x1 + .002, y - .03, y + .03, 1.30, 1.90, M["hullwhite"]) for y in (-.24, .24)]
    p += [b(x0 - .02, x0 + .02, -.05, .55, .36, 1.78, M["wood1"], .01), b(x0 - .03, x0 - .015, .08, .42, 1.25, 1.65, M["cockpit"]), cyl(.02, .06, (x0 - .04, .02, 1.02), M["steel"], "X", 6)] + [cyl(.11, .03, (x, s * (w + .005), .82), M["steel"], "Y", 14) for x in (.35, 1.05) for s in (-1, 1)] + [cyl(.08, .04, (x, s * (w + .006), .82), M["cockpit"], "Y", 12) for x in (.35, 1.05) for s in (-1, 1)]
    # On its roof: radar, lamps, a raft; the funnel
    p += [cyl(.05, .30, (1.15, 0, 2.15), M["hullwhite"], "Z", 8), box((.12, .75, .07), (1.15, 0, 2.33), M["hullwhite"], .02), cyl(.17, .55, (.75, -.42, 2.18), M["hullwhite"], "X", 14, .04), cyl(.075, .10, (1.55, .30, 2.07), M["lampwarm"], "X", 10), cyl(.09, .08, (1.49, .30, 2.07), M["black"], "X", 10), cyl(.10, .70, (-.02, -.50, 2.25), M["black"], "Z", 10), cyl(.115, .16, (-.02, -.50, 2.40), M["teamgloss"], "Z", 12), rod((.9, .55, 2.0), (.86, .57, 3.5), .008, M["hullwhite"], 4)]
    p += [box((.14, .06, .10), (1.5, s * .84, 2.06), M["green" if s > 0 else "redlamp"], .01) for s in (-1, 1)] + lifering(.45, w + .06, .82 + .28, "Y")
    # Mast, boom and stays
    p += [rod((.18, 0, 1.95), (.18, 0, 4.15), .045, M["wood2"], 8), rod((.12, 0, 2.35), (-2.65, 0, 3.05), .038, M["wood2"], 7), rod((.18, -.45, 3.45), (.18, .45, 3.45), .02, M["wood2"], 5), cyl(.05, .12, (.18, 0, 4.20), M["lampwarm"], "Z", 8), box((.02, .60, .36), (.18, .32, 3.80), M["teamgloss"], 0)]
    p += [rod(u, v, .009, M["cable"], 4) for u, v in (((.18, 0, 4.1), (-2.62, 0, 3.08)), ((.18, 0, 4.1), (3.45, 0, 1.45)), ((.18, 0, 3.9), (-.6, 1.24, .86)), ((.18, 0, 3.9), (-.6, -1.24, .86)), ((-2.6, 0, 3.05), (-2.6, 0, 1.9)))] + [box((.09, .05, .14), (-2.6, 0, 1.88), M["steel"], .01)]
    # The gantry at the stern, the drum with the net, the boards that hold it open
    p += [rod((-3.15, s * .92, .5), (-3.15, s * .80, 2.0), .045, M["markyellow"], 8) for s in (-1, 1)] + [rod((-3.15, -.84, 2.0), (-3.15, .84, 2.0), .05, M["markyellow"], 8)] + [cyl(.09, .07, (-3.15, s * .45, 1.88), M["steel"], "Y", 12) for s in (-1, 1)]
    p += [cyl(.13, 1.3, (-2.45, 0, .85), M["steel"], "Y", 12), cyl(.30, .98, (-2.45, 0, .85), M["net"], "Y", 18, .05)] + [cyl(.40, .035, (-2.45, s * .54, .85), M["markyellow"], "Y", 20) for s in (-1, 1)] + [b(-2.58, -2.32, s * .66 - .04, s * .66 + .04, .33, .92, M["steel"]) for s in (-1, 1)] + [torus((-2.45, y, .85), .305, .022, "rope", "Y", 16) for y in (-.3, -.05, .22)]
    p += [box((.62, .06, .46), (-2.9, s * 1.05, .72), M["wood0"], .01, 1, (.1 * s, 0, 0)) for s in (-1, 1)]
    # The hatch and the catch, ropes, fenders, the anchor at the bow
    p += [b(-1.62, -.92, -.42, .30, .33, .50, M["hullwhite"], .02), b(-1.66, -.88, -.46, .34, .50, .55, M["wood1"], .01)] + tub(-.62, .78, .35, "boxblue", .55, .38, .24) + tub(-1.25, .78, .35, "orange", .55, .38, .24) + tub(-1.25, .78, .60, "boxblue", .55, .38, .24) + coil(-.62, -.75, .34, .19) + coil(2.25, .22, .34, .16) + buoy(1.95, -.35, .48, "orange", .13) + buoy(2.2, -.22, .48, "hullwhite", .11)
    p += [torus((x, s * (1.36 if x > -2 else 1.30), .42), .15, .06, "rubber", "Y", 14) for x in (-2.1, -.7, .5) for s in (-1, 1)] + [rod((x, s * (1.36 if x > -2 else 1.30), .55), (x, s * 1.30, .82), .012, M["rope"], 4) for x in (-2.1, -.7, .5) for s in (-1, 1)]
    rails = [[(x, s * max(.05, h * 1.05), u + .30) for x, h, k, u in LINES if x > 1.7] for s in (-1, 1)]
    for q in rails: p += [rod(u, v, .016, M["steel"], 5) for u, v in zip(q, q[1:])] + [rod((x, y, z - .30), (x, y, z), .013, M["steel"], 5) for x, y, z in q[::2]]
    return p + [cyl(.10, .18, (2.75, 0, .46), M["steel"], "Y", 10), rod((3.05, .22, .75), (3.35, .16, .35), .03, M["black"], 6), rod((3.25, .32, .36), (3.42, .02, .36), .028, M["black"], 6)], []

# ---- the jetty ----------------------------------------------------------------------------------------
def deck(w, piles, L=2.0): # along X; its top is at 0
    n = 11; p = [b(-L / 2 + L * i / n + .009, -L / 2 + L * (i + 1) / n - .009, -w / 2 - R.uniform(0, .03), w / 2 + R.uniform(0, .03), -.065 - R.uniform(0, .006), -R.uniform(0, .008), M["plank%d" % R.randrange(3)]) for i in range(n)]
    p += [b(-L / 2 - .01, L / 2 + .01, s * (w / 2 - .28) - .07, s * (w / 2 - .28) + .07, -.27, -.065, M["pile"]) for s in (-1, 0, 1)] + [b(-L / 2, L / 2, s * (w / 2 - .06) - .05, s * (w / 2 - .06) + .05, 0, .075, M["plank2"]) for s in (-1, 1)]
    for q in piles:
        for s in (1, -1): y = s * (w / 2 + .05); p += [cyl(.125, 1.05, (q, y, -.18), M["pile"], "Z", 10, 0, .12), cyl(.131, 3.6, (q, y, -2.45), M["weed"], "Z", 10), cyl(.135, .03, (q, y, .35), M["lead"], "Z", 10), cyl(.129, .05, (q, y, -.18), M["steel"], "Z", 10)]
        p += [b(q - .06, q + .06, -w / 2, w / 2, -.42, -.27, M["pile"])] + [rod((q, s * w / 2, -.45), (q, -s * w / 2, -1.45), .045, M["pile"], 6) for s in (-1, 1)]
    return p
def jetty(): return deck(2.3, (0.0,)), []
def jetty_head(): # with its lamp; X is still the way out
    p = deck(3.4, (-.7, .7)) + [cyl(.10, .16, (.72, 0, .08), M["black"], "Z", 10, 0, .07), cyl(.045, 2.7, (.72, 0, 1.35), M["black"], "Z", 8, 0, .035), cyl(.10, .28, (.72, 0, 2.82), M["lampwarm"], "Z", 8, 0, .13), cyl(.19, .10, (.72, 0, 3.0), M["black"], "Z", 8, 0, .05)] + lifering(.66, 0, 1.25, "X")
    for s in (1, -1): p += iron_bollard(-.42, s * 1.28, 0) + coil(.22, s * 1.12, 0, .21) + [torus((x, s * 1.79, -.30), .20, .075, "rubber", "Y", 14) for x in (-.25, .35)] + [rod((.98, s * .5, .05), (.98, s * .5, -1.6), .025, M["steel"], 5)]
    return p + [rod((.98, -.5, -.15 - k * .3), (.98, .5, -.15 - k * .3), .02, M["steel"], 5) for k in range(5)] + tub(-.62, .30, .0, "boxblue", .55, .40, .26) + tub(-.62, .30, .27, "orange", .55, .40, .26, False), []

# ---- the marina: its front is +X, where the lake is ----------------------------------------------------
def marina():
    p = [b(-5.5, 5.5, -5.5, 5.5, -2.0, T - .03, M["kerb"], .05), b(-5.2, 3.35, -5.2, 5.2, T - .08, T, M["concrete"])] + [b(3.42, 5.55, -5.45 + i * .182 + .008, -5.45 + (i + 1) * .182 - .008, T - .06, T + .02 - R.uniform(0, .008), M["plank%d" % R.randrange(3)]) for i in range(60)] + [b(5.45, 5.62, -5.5, 5.5, T - .32, T + .05, M["wood2"], .02)]
    # The boathouse: painted sheet steel under a gabled roof; its ridge runs towards the water
    x0, x1, y0, y1, h = -4.7, 1.7, -1.0, 4.4, T + 3.25; cx, cy = (x0 + x1) / 2, (y0 + y1) / 2; f = x1
    wide = lambda q: [b(-.24, .05, q[0] - .13, q[0], q[2], q[3] + .13, M["timber"]), b(-.24, .05, q[1], q[1] + .13, q[2], q[3] + .13, M["timber"]), b(-.24, .05, q[0], q[1], q[3], q[3] + .13, M["timber"])]
    side = [(a - .55, a + .55, T + 1.35, T + 2.35) for a in (-2.1, 0, 2.1)]
    p += walls(x0, x1, y0, y1, T + .32, h, "ribblue", {"+x": [(-1.75, 1.75, T + .32, T + 2.85, wide)], "+y": side, "-y": side[1:] + [(-2.55, -1.6, T + .33, T + 2.4, leafdoor("grey", False, .0, "timber"))], "-x": [(-.7, .7, T + 1.35, T + 2.35)]}, lambda q: newwin(q, 2, "timber"))
    p += [b(x0 - .04, x1 + .04, *sorted((cy + s * 2.74, cy + s * 1.76)), T - .1, T + .34, M["stonepale"], .012) for s in (-1, 1)] + [b(x0 - .04, x0 + .3, y0, y1, T - .1, T + .34, M["stonepale"], .012), b(x0 + .2, x1, y0 + .2, y1 - .2, T, T + .015, M["concrete"])]
    r = roof(y1 - y0, x1 - x0, 1.75, "ribgrey", "ribblue", .34, .42, "timber"); p += spin(r, pi / 2, cx, cy, h)
    p += [cyl(.24, .28, (cx + q, cy, h + 1.95), M["steel"], "Z", 14) for q in (-1.6, 1.4)] + [cyl(.33, .14, (cx + q, cy, h + 2.16), M["zinc"], "Z", 14, 0, .05) for q in (-1.6, 1.4)]
    # the doors, folded back against the wall, and a sign with an anchor over them
    for s in (-1, 1): p += [b(f + .03, f + .10, *sorted((cy + s * 1.92, cy + s * 2.66)), T + .1, T + 2.85, M["wood1"])] + [b(f + .10, f + .13, *sorted((cy + s * 1.92, cy + s * 2.66)), T + z, T + z + .10, M["timber"]) for z in (.2, 1.4, 2.65)]
    z = h + .62; p += [cyl(.56, .06, (f + .06, cy, z), M["teamflat"], "X", 28), torus((f + .09, cy, z), .54, .035, "timber", "X", 28), b(f + .09, f + .14, cy - .035, cy + .035, z - .34, z + .24, M["hullwhite"]), b(f + .09, f + .14, cy - .17, cy + .17, z + .10, z + .16, M["hullwhite"]), torus((f + .11, cy, z + .31), .07, .022, "hullwhite", "X", 12), *arcband(.27, pi * 1.08, pi * 1.92, .05, .055, "hullwhite", (f + .115, cy, z - .06), pi / 2, 12)]
    p += [rod((f, cy + 1.2, h + .05), (f + .42, cy + 1.2, h + .18), .02, M["black"], 5), cyl(.15, .12, (f + .46, cy + 1.2, h + .12), M["black"], "Z", 12, 0, .05), cyl(.07, .06, (f + .46, cy + 1.2, h + .05), M["lampwarm"], "Z", 10)]
    # inside: a small boat on trestles, and a bench along the back
    small = [(x * .42, w * .52, k * .5, u * .62) for x, w, k, u in LINES[::2]]; p += spin(hull(small, "hullwhite", "wood1", "wood0", "wood1", .16, .05), 0, f - 1.35, cy, T + .80) + [b(f - 1.35 + k - .05, f - 1.35 + k + .05, cy - .6, cy + .6, T + .42, T + .52, M["wood0"]) for k in (-.8, .7)] + [rod((f - 1.35 + k, cy + s * .55, T), (f - 1.35 + k, cy + s * .42, T + .48), .04, M["wood0"], 5) for k in (-.8, .7) for s in (-1, 1)] + [b(x0 + .3, x0 + 1.0, y0 + .4, y1 - .4, T + .75, T + .85, M["wood1"]), b(x0 + .26, x0 + .30, y0 + .3, y1 - .3, T + 2.4, T + 2.5, M["lampwarm"])]
    # rails down to the water, and a cradle on them
    p += [b(f - 2.2, 5.6, cy + s * .62 - .04, cy + s * .62 + .04, T + .01, T + .07, M["steel"]) for s in (-1, 1)]
    # The fish hall: white walls, a cold store on its roof
    a0, a1, c0, c1, e = -4.9, -.5, -5.0, -2.2, T + 2.75
    p += walls(a0, a1, c0, c1, T - .1, e, "stucco", {"+x": [(-.95, .95, T + .05, T + 2.2, gate)], "-y": [(-1.6, -.5, T + 1.1, T + 2.0), (.5, 1.6, T + 1.1, T + 2.0)], "+y": [(-1.5, -.6, T + .05, T + 2.2, leafdoor("doorgreen", False, .4, "timber"))]}, newwin) + flatroof(a0, a1, c0, c1, e, "zinc", .22) + ringbox(a0 - .025, a1 + .025, c0 - .025, c1 + .025, e - .36, e - .06, .06, "teamflat", 0) + [b(a0 - .02, a1 + .02, c0 - .02, c1 + .02, T - .1, T + .22, M["stonepale"])]
    p += [b(-3.9, -2.5, -4.2, -3.1, e - .25, e + .55, M["zincflat"], .03)] + fan(-3.55, -3.65, e + .55, .26) + fan(-2.88, -3.65, e + .55, .26) + tube([(-2.5, -3.6, e + .2), (-1.7, -3.6, e + .2), (-1.7, -3.6, e - .25)], .05, "steel", 8, False) + [b(a1, a1 + 1.0, -4.75, -2.45, T + 2.38, T + 2.44, M["zinc"], .01)] + [rod((a1 + .95, y, T + 2.40), (a1 + .02, y, T + 2.70), .015, M["steel"], 5) for y in (-4.7, -2.5)]
    # fish boxes on a pallet, a trolley, pots and buoys
    for i, (x, y, k) in enumerate(((.95, -4.75, 0), (.95, -4.75, 1), (.95, -4.75, 2), (.95, -4.2, 0), (.95, -4.2, 1), (1.85, -4.75, 0), (1.85, -4.75, 1), (1.85, -4.2, 0))): p += tub(x, y, T + .02 + k * .31, "orange" if i % 3 == 1 else "boxblue", .80, .50, .30, i in (2, 4, 6, 7))
    for x, y, k, a in ((2.75, -4.85, 0, .1), (2.75, -4.30, 0, -.05), (2.75, -4.58, 1, 0), (3.65, -4.85, 0, .05), (3.65, -4.3, 0, .1)): p += pot(x, y, T + .02 + k * .30, a)
    # nets hung up to dry
    for x in (.35, 2.55, 4.75): p += [rod((x, -2.15, T), (x, -2.15, T + 2.05), .05, M["wood2"], 7)]
    p += [rod((.25, -2.15, T + 2.0), (4.85, -2.15, T + 2.0), .035, M["wood2"], 6)]; n = 44; top = []; low = []
    for i in range(n + 1): x = .45 + 4.2 * i / n; w = .05 * sin(i * 1.7) + .03 * sin(i * .6); top.append((x, -2.15 + w * .5, T + 2.0)); low.append((x + .02 * sin(i), -2.15 + w * 2.1, T + .55 + .32 * abs(sin(i * .145)) + .05 * sin(i * 2.1)))
    p.append(closed([(x, y + d, z) for d in (-.012, .012) for q in (top, low) for x, y, z in q], [(j * (n + 1) + i, j * (n + 1) + i + 1, k * (n + 1) + i + 1, k * (n + 1) + i) for j, k in ((0, 1), (2, 3), (0, 2), (1, 3)) for i in range(n)] + [(0, n + 1, 3 * (n + 1), 2 * (n + 1)), (n, 2 * n + 1, 4 * n + 3, 3 * n + 2)], M["net"]))
    for i in range(0, n, 5): p.append(cyl(.055, .10, (low[i][0], low[i][1], low[i][2]), M["orange"], "X", 8))
    for i in range(4): p += buoy(.8 + i * .42, -2.05, T + .20 + .02 * (i % 2), ("orange", "hullwhite", "orange", "markyellow")[i], .16)
    # A crane by the water
    x, y = 4.45, 4.55; tip = Vector((5.35, 2.6, T + 3.75)); p += [cyl(.42, .28, (x, y, T + .10), M["concrete"], "Z", 20, .02), cyl(.24, .05, (x, y, T + .26), M["steel"], "Z", 16), cyl(.15, 2.6, (x, y, T + 1.55), M["markyellow"], "Z", 14), cyl(.19, .22, (x, y, T + 2.55), M["steel"], "Z", 14), box((.44, .36, .40), (x - .12, y + .26, T + 2.72), M["markyellow"], .03)] + truss((x, y, T + 2.85), tip, .30, .12, "markyellow", 6, .028, 4, .013)
    p += [rod((x, y, T + 1.7), Vector((x, y, T + 2.9)).lerp(tip, .5), .045, M["steel"], 8), rod(tip, tip - Vector((0, 0, 1.75)), .012, M["cable"], 4), cyl(.09, .06, tip, M["steel"], "X", 12), box((.10, .10, .20), tip - Vector((0, 0, 1.8)), M["markyellow"], .02), torus(tip - Vector((0, 0, 1.98)), .07, .02, "steel", "Y", 10)]
    # The flag, lamps, iron bollards, a heap of rope, a life ring
    p += [cyl(.10, .10, (-5.05, 5.05, T + .05), M["steel"], "Z", 10), rod((-5.05, 5.05, T), (-5.05, 5.05, T + 6.2), .04, M["hullwhite"], 8), ball(.07, (-5.05, 5.05, T + 6.25), M["gold"], 8)]; k = 9
    p.append(skin([[(-5.05 + .07 * sin(i * .9) * i / k, 5.0 - 1.25 * i / k, T + z - .05 * i / k) for z in (5.35, 6.1)] + [(-5.03 + .07 * sin(i * .9) * i / k, 5.0 - 1.25 * i / k, T + z - .05 * i / k) for z in (6.1, 5.35)] for i in range(k + 1)], M["teamplain"], False))
    p += parklamp(4.95, -5.1) + parklamp(4.95, 5.2) + [q for y in (-3.6, -.9, 3.5) for q in iron_bollard(5.15, y, T + .02)] + coil(4.6, -.75, T + .02, .30) + coil(4.55, -3.45, T + .02, .26)
    return p + [b(3.45, 3.53, 4.95, 5.03, T, T + 1.35, M["timber"])] + lifering(3.56, 4.99, T + 1.12, "X") + bench(2.6, 5.0, -pi / 2), []

# ---- the airport ---------------------------------------------------------------------------------------
RUN, STAND = 6.5, -1.0 # the middles of the runway and of the line the planes stand on; both see src/client/planes.h
def edgelight(x, y, m): return [cyl(.11, .05, (x, y, T + .03), M["markyellow"], "Z", 8), cyl(.035, .16, (x, y, T + .12), M["steel"], "Z", 6), cyl(.07, .11, (x, y, T + .24), M[m], "Z", 8, 0, .05)]
def stripe(x0, x1, y0, y1, m="mark", z=.082): return b(x0, x1, y0, y1, T + .05, T + z, M[m])
def airport(): # wings sweep all within 9 m of the ends of the stand line, higher than 2.4 m: nothing tall may stand nearer the apron than y = -6.4
    p = [b(-39.5, 39.5, -11.5, 11.5, -4.9, T - .06, M["kerb"], .06), b(-39.3, 39.3, -11.3, 11.3, T - .10, T, M["turf"])] + ringbox(-39.62, 39.62, -11.62, 11.62, T - .32, T + .03, .34, "concrete", .02)
    p += [b(-38 + k * 4 - .2, -38 + k * 4 + .2, s * 11.65 - .15, s * 11.65 + .15, -4.9, T - .32, M["concrete"]) for k in range(20) for s in (1, -1)] + [b(s * 39.65 - .15, s * 39.65 + .15, -10 + k * 4 - .2, -10 + k * 4 + .2, -4.9, T - .32, M["concrete"]) for k in range(6) for s in (1, -1)]
    # The runway: asphalt with a paler shoulder, marks, and the rubber of many landings
    p += [b(-38.9, 38.9, RUN - 4.45, RUN + 4.45, T - .05, T + .045, M["asphalt"]), b(-38.6, 38.6, RUN - 4.0, RUN + 4.0, T - .05, T + .07, M["runway"])] + [stripe(-38.2, 38.2, RUN + s * 3.7 - .09, RUN + s * 3.7 + .09) for s in (1, -1)] + [stripe(-20.2 + k * 5.2, -17.2 + k * 5.2, RUN - .13, RUN + .13) for k in range(8)]
    for s in (1, -1):
        p += [stripe(*sorted((s * 34.2, s * 37.7)), RUN + q - .22, RUN + q + .22) for q in (-3.05, -2.3, -1.55, -.8, .8, 1.55, 2.3, 3.05)] + digits("27" if s > 0 else "09", s * 31.9, RUN, T + .078, 2.4, pi / 2 if s > 0 else -pi / 2) + [stripe(*sorted((s * 23.6, s * 26.4)), RUN + q - .42, RUN + q + .42) for q in (-2.0, 2.0)]
        for i in range(26): q = (-1.05, 1.05, 0)[i % 3] + R.gauss(0, .10); a = s * R.uniform(21, 30.0); L = R.uniform(2.5, 6.5); p.append(b(max(a - L / 2, -30.3), min(a + L / 2, 30.3), RUN + q - .07, RUN + q + .07, T + .05, T + .0735 + .0002 * i, M["tyremark"]))
        p += [q for y in (-3.4, -2.0, -.7, .7, 2.0, 3.4) for q in edgelight(s * 39.0, RUN + y, "green" if s < 0 else "redlamp")]
    for k in range(13): p += edgelight(-36 + k * 6, RUN + 4.6, "lampwarm") + (edgelight(-36 + k * 6, RUN - 4.6, "lampwarm") if abs(-36 + k * 6) not in (12, 18, 24) else [])
    # Taxiways and the apron, of concrete slabs, with the line the planes follow
    p += [b(-28.8, 28.8, -4.7, 2.2, T - .05, T + .045, M["asphalt"]), b(-26.7, -15.3, -6.6, -4.6, T - .05, T + .044, M["asphalt"]), b(-18.0, 18.0, -6.5, 2.15, T - .05, T + .062, M["concrete"])] + [b(-18 + k * 4, -17.96 + k * 4, -6.5, 2.15, T, T + .066, M["black"]) for k in range(1, 9)] + [b(-18, 18, y, y + .04, T, T + .066, M["black"]) for y in (-3.6, -.75)]
    p += [b(-25.25, 25.25, STAND - .06, STAND + .06, T + .04, T + .072, M["markyellow"])]
    for s in (1, -1): # its turns round to the runway
        n = 20; v = []
        for i in range(n + 1): a = -pi / 2 + pi * i / n; v += [(s * (25.25 + rr * cos(a)), 2.75 + rr * sin(a), T + .078) for rr in (3.69, 3.81)]
        p.append(mesh(v, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2)[::s] for i in range(n)], M["markyellow"])); w = []
        for i in range(n + 1): a = -pi / 2 + pi * i / n; w += [(s * (25.25 + rr * cos(a)), 2.75 + rr * sin(a), T + .042) for rr in (.4, 6.6)]
        p.append(mesh(w, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2)[::s] for i in range(n)], M["asphalt"]))
    p += [stripe(-.06, .06, -2.7, .7, "markyellow", .078), stripe(-.9, .9, -4.3, -4.18, "markyellow", .078)] + [stripe(-17.6 + k * 1.2, -17.0 + k * 1.2, -6.15, -6.03, "mark", .078) for k in range(30)]
    # The terminal: glass between white posts, under a roof that rises towards the planes
    x0, x1, y0, y1, h = -11.5, 13.5, -10.9, -6.75, T + 3.7; cx = (x0 + x1) / 2; bays = 10; w = (x1 - x0) / bays; at = [-(x1 - x0) / 2 + (i + .5) * w for i in range(bays)]
    glass = lambda q: newwin(q, 3, "timber") + [b(-.18, -.105, q[0], q[1], T + 2.25, T + 2.31, M["timber"])]
    way = lambda q: [pane(q, True)] + frame(q, "black", .07) + [b(-.18, -.10, (q[0] + q[1]) / 2 - .03, (q[0] + q[1]) / 2 + .03, q[2], q[3], M["black"]), b(-.2, .9, q[0] - .2, q[1] + .2, q[3] + .02, q[3] + .12, M["zinc"], .01)]
    front = [(a - 1.08, a + 1.08, T + .35, T + 3.3) if i not in (1, 4, 8) else (a - .95, a + .95, T + .05, T + 2.5, way) for i, a in enumerate(at)]
    p += walls(x0, x1, y0, y1, T - .1, h, "plaster", {"+y": front, "-y": [(a - 1.08, a + 1.08, T + .9, T + 3.0) if i not in (4, 5) else (a - 1.0, a + 1.0, T + .05, T + 2.6, way) for i, a in enumerate(at)], "+x": [(-1.4, 1.4, T + .9, T + 3.0)], "-x": [(-1.4, 1.4, T + .9, T + 3.0)]}, glass) + [b(x0 - .04, x1 + .04, y0 - .04, y1 + .04, h - .30, h + .02, M["teamflat"], .01), b(x0 + .25, x1 - .25, y0 + .25, y1 - .25, T, T + .05, M["paving"])]
    n = 14; line = [(y0 - .45 + (y1 + 1.55 - y0 + .45) * i / n, h + .08 + 1.35 * (i / n) ** 1.6 + .28 * sin(pi * i / n)) for i in range(n + 1)]
    p += [along_x(line + [(y, z - .17) for y, z in line[::-1]], x0 - .9, x1 + .9, M["ribgrey"], False), along_x([(y, z - .17) for y, z in line] + [(y, z - .21) for y, z in line[::-1]], x0 - .8, x1 + .8, M["hullwhite"])] + [skin([[(x + k, y - .02, z - .2), (x + k, y + .02, z + .06), (x + k + .1, y + .02, z + .06), (x + k + .1, y - .02, z - .2)] for y, z in line], M["hullwhite"], False) for x, k in ((x0 - .92, -.08), (x1 + .92, -.02))]
    p += [b(x0 - .95, x1 + .95, line[e][0] - .08, line[e][0] + .08, line[e][1] - .22, line[e][1] + .05, M["hullwhite"], .02) for e in (0, n)] + [rod((x0 - .9, line[i][0], line[i][1] + .02), (x1 + .9, line[i][0], line[i][1] + .02), .035, M["zinc"], 5) for i in (4, 8, 11)]
    roofat = lambda y: next(z0 + (z1 - z0) * (y - a) / (c - a) for (a, z0), (c, z1) in zip(line, line[1:]) if a <= y <= c); high = roofat(y1 - .1) - .2
    p += [b(x0 + .1, x1 - .1, y1 - .14, y1 - .10, h, high, M["winlit"])] + [b(x0 + i * w / 2 - .035, x0 + i * w / 2 + .035, y1 - .16, y1 - .02, h, high, M["timber"]) for i in range(2 * bays + 1)] # the light above the doors
    for x in (x0 + .06, x1 - .06): p.append(skin([[(x + d, y0, h), (x + d, y1 - .05, h), (x + d, y1 - .05, high)] + [(x + d, y, roofat(y) - .2) for y in (-7.8, -8.8, -9.8)] + [(x + d, y0, roofat(y0) - .2)] for d in (-.06, .06)], M["plaster"], False))
    for i in range(bays + 1): x = x0 + i * w; p += [b(x - .09, x + .09, y1 - .02, y1 + .10, T, h, M["hullwhite"], .01), rod((x, y1 + .06, h - .45), (x, y1 + 1.40, roofat(y1 + 1.40) - .22), .05, M["hullwhite"], 7), b(x - .09, x + .09, y0 - .10, y0 + .02, T, h, M["hullwhite"], .01)]
    p += [b(x - .9, x + .9, -9.6, -8.6, roofat(-9.1) - .05, roofat(-9.1) + .55, M["zincflat"], .03) for x in (-7, 8)] + [q for x in (-7, 8) for s in (-.42, .42) for q in fan(x + s, -9.1, roofat(-9.1) + .55, .32)] + [b(-1.5, 3.5, y0 - .62, y0 + .1, T + 2.75, T + 2.87, M["teamflat"], .02)]
    p += [q for x in (-2.2, 4.4) for q in [b(x - .5, x + .5, y1 + .08, y1 + .22, T + .02, T + .60, M["zincflat"], .02)]]
    # The tower: a shaft of concrete, a gallery, and a cabin of slanted glass
    a, c, t = 18.6, -8.75, 8.3
    p += [b(a - 2.2, a + 2.2, c - 1.9, c + 1.75, T - .1, T + 2.7, M["plaster"], .02), b(a - 2.28, a + 2.28, c - 1.98, c + 1.83, T + 2.7, T + 2.84, M["zinc"], .01), b(a - 2.23, a + 2.23, c - 1.93, c + 1.78, T + 2.35, T + 2.62, M["teamflat"])] + spin(newwin((-.7, .7, T + 1.0, T + 2.0), 2), pi / 2, a - 1.1, c + 1.9) + spin([b(-.14, .02, -.5, .5, T, T + 2.1, M["doorgreen"], .02)], pi / 2, a + .9, c + 1.77)
    p += [cyl(1.18, t, (a, c, T + t / 2), M["concrete"], "Z", 8, .03, 1.0), cyl(1.12, .5, (a, c, T + 5.2), M["teamflat"], "Z", 8)] + [b(a - .16, a + .16, c + .98, c + 1.06, T + z, T + z + .8, M["winlit"]) for z in (3.2, 5.8, 7.0)]
    z = T + t; p += [cyl(1.05, .55, (a, c, z - .1), M["concrete"], "Z", 12, 0, 1.75), cyl(2.15, .12, (a, c, z + .22), M["concrete"], "Z", 24, .02)] + rail([(a + 2.05 * cos(i * pi / 8), c + 2.05 * sin(i * pi / 8)) for i in range(17)], z + .28, .55, "steel")
    p += [cyl(1.50, .55, (a, c, z + .55), M["hullwhite"], "Z", 12, 0, 1.55), cyl(1.52, 1.15, (a, c, z + 1.40), M["winlit"], "Z", 12, 0, 1.84), cyl(2.12, .16, (a, c, z + 2.05), M["zincflat"], "Z", 12, .03), cyl(1.95, .10, (a, c, z + 2.17), M["gritroof"], "Z", 12)] + [rod((a + 1.54 * cos(q), c + 1.54 * sin(q), z + .82), (a + 1.86 * cos(q), c + 1.86 * sin(q), z + 1.98), .045, M["black"], 5) for q in [i * pi / 6 for i in range(12)]]
    p += truss((a - .4, c, z + 2.2), (a - .4, c, z + 4.0), .34, .16, "steel", 5, .022, 3, .011) + beacon(a - .4, c, z + 4.05) + [rod((a + .9, c + .7, z + 2.2), (a + .9, c + .7, z + 3.9), .014, M["steel"], 5), rod((a + .3, c - 1.1, z + 2.2), (a + .3, c - 1.1, z + 3.5), .014, M["steel"], 5), cyl(.12, .35, (a + .8, c - .3, z + 2.4), M["steel"], "Z", 10), box((.18, 1.7, .26), (a + .8, c - .3, z + 2.68), M["hullwhite"], .04, 1, (0, 0, .5))]
    # The hangar: a round roof of sheet steel; one half of its gate stands open
    a, c0, c1, r, n = -21.0, -11.0, -6.55, 5.6, 20; arc = lambda o: [(a - (r - o) * cos(pi * i / n), T + 1.5 + (3.5 - o) * sin(pi * i / n)) for i in range(n + 1)]
    ro, ri = arc(0), arc(.14); out = [(a - r, T - .1)] + ro + [(a + r, T - .1)]; ins = [(a - r + .14, T - .1)] + ri + [(a + r - .14, T - .1)]
    p += [along_y(out + ins[::-1], c0, c1 + .25, M["ribwhite"]), along_y(out, c0 + .05, c0 + .2, M["ribwhite"]), b(a - r + .1, a + r - .1, c0 + .1, c1, T, T + .05, M["concrete"])] + [along_y([(x + (x - a) * .012, z + .05) for x, z in out] + [(x, z - .05) for x, z in ins[::-1]], y, y + .16, M["hullwhite"]) for y in (c0 - .03, c1 + .16)] + [b(a - r - .05, a + r + .05, *k, T - .1, T + .30, M["stonepale"]) for k in ((c0 - .05, c0 + .1),)]
    gz = T + 3.55; top = [(x, z) for x, z in ri if z > gz]; p += [along_y([(top[0][0] - .5, gz)] + top + [(top[-1][0] + .5, gz)], c1 + .02, c1 + .12, M["ribwhite"]), b(a - 4.7, a + 4.7, c1 + .10, c1 + .24, gz - .10, gz + .42, M["teamflat"], .02)]
    for k, (x, d) in enumerate(((-4.65, 0), (-3.35, .10), (3.35, .10), (4.65, 0), (2.05, .20))): p += [b(a + x - .68, a + x + .68, c1 - .12 - d, c1 - .04 - d, T + .06, gz - .05 if abs(x) < 4 else T + 2.95, M["ribgrey"])] + [b(a + x - .4, a + x + .4, c1 - .05 - d, c1 - .02 - d, T + 2.0, T + 2.5, M["winlit" if k % 2 else "win"])]
    p += [b(a - 3.6, a + 3.6, c0 + .25, c0 + .29, T + 2.9, T + 3.0, M["lampwarm"]), b(a - 4.6, a - 3.2, c0 + .3, c0 + .8, T, T + 1.0, M["doorred"], .02), b(a - 2.6, a - .4, c0 + .3, c0 + .9, T + .7, T + .8, M["wood1"]), b(a - 2.5, a - .5, c0 + .35, c0 + .85, T, T + .7, M["zincflat"])] + [cyl(.28, .85, (a + .9 + k * .62, c0 + .7, T + .43), M["boxblue" if k else "markyellow"], "Z", 14, .02) for k in range(2)] + [cyl(.30, .4, (a + x, (c0 + c1) / 2, T + 5.05), M["zinc"], "Z", 14) for x in (-1.2, 1.2)]
    # Fuel: three tanks inside a low wall
    p += [b(-37.4, -28.6, -10.9, -5.4, T - .05, T + .04, M["concrete"])] + ringbox(-37.4, -28.6, -10.9, -5.4, T, T + .55, .16, "concrete", .02)
    for k in range(3): p += lying(-33.3, -9.9 + k * 1.75, T + .05, .72, 6.4, "ring", "X", "teamflat")
    p += tube([(-29.7, -9.9, T + .5), (-29.2, -9.9, T + .5), (-29.2, -6.4, T + .5), (-29.2, -6.4, T + 1.0)], .06, "steel", 8, False) + [b(-28.3, -27.3, -6.3, -5.5, T, T + 1.3, M["white"], .03), b(-28.2, -27.4, -5.51, -5.47, T + .75, T + 1.1, M["blue"])]
    # On the apron: a tug with two carts, cases of cargo, steps for the passengers; low, for wings pass above them
    p += [b(8.3, 9.9, -5.95, -5.05, T + .28, T + .72, M["markyellow"], .06), b(8.35, 8.85, -5.9, -5.1, T + .72, T + 1.0, M["black"], .04), rod((9.15, -5.5, T + .72), (9.0, -5.5, T + 1.05), .02, M["black"], 5)]
    for k in range(2): x = 11.2 + k * 2.1; p += [b(x - .85, x + .85, -5.95, -5.05, T + .36, T + .44, M["zincflat"], .01), rod((x - 1.25, -5.5, T + .36), (x - .85, -5.5, T + .38), .025, M["steel"], 5)] + [b(x + q, x + q + .48, -5.8 + e, -5.45 + e, T + .44, T + .44 + d, M[m], .03) for q, e, d, m in ((-.75, 0, .32, "hullblue"), (-.2, .05, .26, "doorred"), (.32, 0, .30, "black"), (-.6, .38, .28, "wood1"), (.1, .36, .34, "grey"))]
    p += [cyl(.19, .16, (x, y, T + .22), M["rubber"], "Y", 12, .02) for x in (8.65, 9.55, 10.65, 11.75, 12.75, 13.85) for y in (-5.92, -5.08)]
    for i, (x, y) in enumerate(((-12.9, -7.4), (-12.9, -8.5), (-14.1, -7.4), (-14.1, -8.6))): p += pallet(x, y, T, ("canvas", "boxblue", "grey", "wood1")[i], (.9, .7, .8, .6)[i])
    p += [b(-3.9 + k * .30, -3.55 + k * .30, -5.55, -4.75, T + .15, T + .32 + k * .13, M["zincflat"]) for k in range(6)] + [b(-3.95, -1.95, -5.6, -4.7, T + .16, T + .26, M["markyellow"], .02)] + [cyl(.14, .12, (x, y, T + .14), M["rubber"], "Y", 10) for x in (-3.7, -2.2) for y in (-5.62, -4.68)] + [cone for x in (-6.4, 6.4) for cone in (cyl(.16, .03, (x, -4.6, T + .08), M["black"], "Z", 10), cyl(.11, .42, (x, -4.6, T + .28), M["orange"], "Z", 10, 0, .03), cyl(.085, .09, (x, -4.6, T + .30), M["hullwhite"], "Z", 10, 0, .065))]
    # Cars beside the tower, behind a hedge
    p += [b(22.3, 37.6, -10.9, -4.6, T - .05, T + .05, M["asphalt"])] + ringbox(22.15, 37.75, -11.05, -4.45, T - .05, T + .13, .15, "stonepale", .01) + [stripe(23.1 + k * 2.45 - .05, 23.1 + k * 2.45 + .05, -10.8, -6.7) for k in range(6)] + [stripe(23.1, 35.4, -6.75, -6.65)]
    for k, m in ((0, "hullblue"), (1, "doorred"), (3, "hullwhite"), (4, "teamcar")): p += car(24.32 + k * 2.45, -8.75, pi / 2 if k != 1 else -pi / 2, m)
    p += hedge(22.9, 36.8, -4.2, -3.75, .75) + [q for x, y, k in ((36.7, -9.9, 1), (36.6, -7.0, 0), (-38.4, -10.3, 1), (-38.5, -7.0, 0), (15.4, -10.2, 0)) for q in growth(x, y, T, 3.6 + .4 * k, 1.05, "leaves" if k else "leaves2")]
    p += [q for x, y in ((-14.9, -10.6), (14.9, -7.0), (22.0, -7.4), (37.3, -5.2), (-27.0, -10.9)) for q in parklamp(x, y, 3.4)]
    # A windsock, and signs that name the taxiways
    p += [rod((-35.0, .9, T), (-35.0, .9, T + 1.95), .035, M["hullwhite"], 7), torus((-34.95, .9, T + 1.90), .20, .02, "steel", "X", 12)] + [cyl(.20 - k * .028, .30, (-34.78 + k * .29, .9, T + 1.89 - k * .025), M["orange" if k % 2 == 0 else "hullwhite"], "X", 12, 0, .20 - (k + 1) * .028) for k in range(4)]
    return p + [q for x in (-20.6, 20.6) for q in (b(x - .55, x + .55, 1.3 + 1.05, 1.42 + 1.05, T + .12, T + .50, M["black"], .01), b(x - .48, x + .48, 1.42 + 1.05, 1.43 + 1.05, T + .17, T + .45, M["markyellow"]), b(x - .48, x + .48, 1.29 + 1.05, 1.30 + 1.05, T + .17, T + .45, M["markyellow"]), b(x - .4, x - .34, 1.33 + 1.05, 1.39 + 1.05, T, T + .14, M["steel"]), b(x + .34, x + .4, 1.33 + 1.05, 1.39 + 1.05, T, T + .14, M["steel"]))], []

# ---- the planes: their noses are +X, their wheels stand on 0 -------------------------------------------
FORM = smoothly([(-5.60, .05, 2.02, 2.16), (-4.70, .28, 1.50, 2.25), (-3.10, .67, .94, 2.32), (-1.60, .81, .72, 2.35), (.4, .82, .70, 2.35), (2.40, .82, .70, 2.35), (3.40, .77, .74, 2.32), (4.05, .66, .81, 2.10), (4.65, .47, .93, 1.78), (5.08, .25, 1.08, 1.56), (5.30, .05, 1.26, 1.38)], 5) # x, half its width, its bottom and its top
def body_at(x):
    for u, v in zip(FORM, FORM[1:]):
        if u[0] <= x <= v[0]: t = (x - u[0]) / max(v[0] - u[0], 1e-6); return [p + (q - p) * t for p, q in zip(u, v)][1:]
    return FORM[-1][1:]
def on_body(x, a, off=0.0): h, lo, hi = body_at(x); return (x, (h + off) * cos(a), (lo + hi) / 2 + ((hi - lo) / 2 + off) * sin(a))
def patch(x0, x1, a0, a1, m, off=.010, nx=None, na=None, shift=0.0): # a piece of its skin in another colour; shift: how far the upper edge lies back
    nx = nx or max(1, round((x1 - x0) / .3)); na = na or max(1, round(abs(a1 - a0) / .2)); v = [on_body(x0 + (x1 - x0) * i / nx + shift * k / na, a0 + (a1 - a0) * k / na, off) for i in range(nx + 1) for k in range(na + 1)]; w = na + 1
    fs = [(i * w + k, (i + 1) * w + k, (i + 1) * w + k + 1, i * w + k + 1) for i in range(nx) for k in range(na)]; q = [Vector(v[j]) for j in fs[0]]; n = (q[1] - q[0]).cross(q[3] - q[0]); out = q[0] - Vector((q[0].x, 0, sum(body_at(q[0].x)[1:]) / 2))
    return mesh(v, [f if n.dot(out) > 0 else f[::-1] for f in fs], M[m], True)
def outline(x0, x1, a0, a1, m="line", t=.018): d = t / .8; return [patch(x0, x1, a0, a0 + d, m, .006, None, 1), patch(x0, x1, a1 - d, a1, m, .006, None, 1), patch(x0, x0 + t, a0, a1, m, .006, 1), patch(x1 - t, x1, a0, a1, m, .006, 1)]
def foil(a, c, y, z, thick, n=7, upright=False): # the section of a wing from its front a to its back c
    L = a - c; up = [(a - L * u, thick * L * 5 * (.2969 * u ** .5 - .126 * u - .3516 * u * u + .2843 * u ** 3 - .1036 * u ** 4)) for u in [(i / n) ** 1.6 for i in range(n + 1)]]; pts = up + [(x, -.55 * h) for x, h in up[-2:0:-1]]
    return [(x, y + h, z) for x, h in up + [(x, -h) for x, h in up[-2:0:-1]]] if upright else [(x, y, z + h) for x, h in pts]
def craft(cargo):
    n = 22; p = [skin([[(x, h * cos(2 * pi * k / n), (lo + hi) / 2 + (hi - lo) / 2 * sin(2 * pi * k / n)) for k in range(n)] for x, h, lo, hi in FORM], M["skinwhite"])]
    sides = lambda *k, **o: [patch(k[0], k[1], *(k[2:4] if s else (pi - k[3], pi - k[2])), *k[4:], **o) for s in (0, 1)]
    p += sides(-4.6, 4.75, -.34, -.12, "teamgloss") + sides(-4.6, 4.7, -.42, -.375, "teamgloss") + [patch(-4.4, 4.4, -pi / 2 - .75, -pi / 2 + .75, "alu", .006)] # a stripe, and a belly of bare metal
    p += [patch(x, x + .015, -.55, pi + .55, "line", .005, 1, 18) for x in (-3.4, -1.75, 2.62, 3.3)] # joints between its sheets
    # The cockpit: panes between thin posts
    for a0, a1, x0, x1, sh in ((.20, .62, 3.56, 3.98, -.10), (.66, 1.06, 3.62, 4.18, -.26), (1.10, 1.55, 3.60, 4.22, -.30)): p += [patch(x0, x1, a0, a1, "cockpit", .012, 4, 4, sh), patch(x0, x1, pi - a0, pi - a1, "cockpit", .012, 4, 4, sh)]
    if cargo:
        p += outline(-1.9, .5, -.30, .95) + [patch(-1.85, .45, .30, .36, "markyellow", .008), patch(-1.85, .45, -.06, 0, "markyellow", .012)] + outline(2.75, 3.2, pi - .75, pi + .55) + sides(1.4, 2.3, .28, .62, "teamgloss") + [patch(-4.1, -2.3, -pi / 2 - .55, -pi / 2 + .55, "grey", .012)] + sides(-3.2, -2.9, .15, .42, "winlit")
    else:
        for i in range(9): p += sides(-2.45 + i * .54, -2.20 + i * .54, .16, .52, "winlit", off=.012, nx=1, na=2) + sides(-2.49 + i * .54, -2.16 + i * .54, .11, .57, "line", off=.007, nx=1, na=2)
        p += outline(2.72, 3.22, -.60, .72) + outline(-3.3, -2.85, pi - .62, pi + .45)
    # Wings with flaps, engines, wheels
    for s in (1, -1):
        rows = [(1.50, -.70, 0, 2.38), (1.48, -.68, s * .8, 2.39), (1.38, -.60, s * 2.4, 2.43), (1.08, -.36, s * 5.0, 2.51), (.92, -.22, s * 5.18, 2.53), (.55, .0, s * 5.27, 2.55)]
        p += [skin([foil(*r, .115) for r in rows], M["skinwhite"])] + [skin([foil(a + .02, a - (a - c) * .10, y, z, .30, 5) for a, c, y, z in rows[1:4]], M["boot"])] + [skin([foil(*r, .13) for r in ((1.12, -.39, s * 4.72, 2.502), (1.09, -.365, s * 5.01, 2.511))], M["teamgloss"])]
        def over(x, y): # the upper side of the wing
            k = next(k for k in range(len(rows) - 1) if abs(rows[k][2]) <= y <= abs(rows[k + 1][2])); t = (y - abs(rows[k][2])) / (abs(rows[k + 1][2]) - abs(rows[k][2])); a, c, _, z = [u + (v - u) * t for u, v in zip(rows[k], rows[k + 1])]; u = (a - x) / (a - c); return Vector((x, s * y, z + .115 * (a - c) * 5 * (.2969 * u ** .5 - .126 * u - .3516 * u * u + .2843 * u ** 3 - .1036 * u ** 4)))
        p += [rod(over(*u), over(*v), .010, M["line"], 4) for u, v in (((-.20, .85), (-.18, 2.4)), ((-.18, 2.4), (-.12, 2.95)), ((-.10, 3.0), (.02, 4.6)), ((-.60, .88), (-.20, .88)), ((-.50, 2.97), (-.12, 2.97)))] + [rod((-.05, s * y, 2.36), (-.60, s * y, 2.34), .035, M["alu"], 6) for y in (1.4, 2.6, 3.7)] + [rod((.85, s * .72, 1.35), (.65, s * 1.75, 2.36), .028, M["alu"], 6)]
        pod = smoothly([(-.55, .06, .05), (-.1, .21, .20), (.8, .33, .33), (1.7, .33, .34), (2.12, .27, .28), (2.24, .22, .23)], 3); y = s * 2.1
        p += [skin([[(x, y + w * cos(2 * pi * k / 16), 2.27 + h * sin(2 * pi * k / 16)) for k in range(16)] for x, w, h in pod], M["skinwhite"]), cyl(.225, .03, (2.245, y, 2.28), M["boot"], "X", 16), cyl(.13, .04, (2.20, y, 2.05), M["boot"], "X", 12), cyl(.085, .42, (.55, y + s * .32, 2.12), M["scorched"], "X", 10), cyl(.35, .10, (1.55, y, 2.27), M["teamgloss"], "X", 18)] + [b(.2, 1.9, y - .34, y + .34, 2.265, 2.275, M["line"])]
        p += [skin([[(x, s * (.68 + w * cos(2 * pi * k / 12)), .92 + h * sin(2 * pi * k / 12)) for k in range(12)] for x, w, h in smoothly([(-1.15, .03, .03), (-.6, .22, .20), (.1, .30, .26), (.8, .20, .18), (1.2, .03, .03)], 3)], M["skinwhite"]), rod((.1, s * .85, .85), (.1, s * 1.05, .28), .05, M["alu"], 8), rod((-.35, s * .85, .85), (.05, s * 1.03, .35), .03, M["alu"], 6)] + [q for d in (-.11, .11) for q in (cyl(.27, .14, (.1, s * 1.05 + d, .27), M["rubber"], "Y", 18, .035), cyl(.13, .155, (.1, s * 1.05 + d, .27), M["alu"], "Y", 12))]
        p += [skin([foil(*r, .10, 5) for r in ((-4.55, -5.50, 0, 3.72), (-4.78, -5.52, s * 1.75, 3.75), (-5.0, -5.5, s * 1.9, 3.76))], M["skinwhite"]), b(-5.30, -5.28, *sorted((s * .12, s * 1.7)), 3.70, 3.785, M["line"])] + [rod((-.39, s * 4.4, 2.488), (-.55, s * 4.4, 2.488), .008, M["boot"], 4), box((.16, .05, .06), (.72, s * 5.25, 2.55), M["green" if s < 0 else "redlamp"], .02)] # its right wing is -Y
    p += [skin([foil(a, c, 0, z, t, 6, True) for a, c, z, t in ((-2.7, -5.45, 2.20, .03), (-3.55, -5.45, 2.42, .085), (-4.05, -5.52, 2.95, .10), (-4.62, -5.60, 3.72, .10))], M["teamgloss"]), skin([[(x, w * cos(2 * pi * k / 10), 3.74 + w * sin(2 * pi * k / 10)) for k in range(10)] for x, w in ((-4.35, .02), (-4.6, .10), (-5.4, .09), (-5.75, .02))], M["skinwhite"]), b(-5.12, -5.10, -.075, .075, 2.4, 3.6, M["line"])]
    p += [q for d in (-.10, .10) for q in (cyl(.20, .11, (3.6, d, .20), M["rubber"], "Y", 16, .03), cyl(.10, .125, (3.6, d, .20), M["alu"], "Y", 10))] + [rod((3.6, 0, .2), (3.52, 0, .95), .045, M["alu"], 8)] + [b(3.2, 3.85, s * .17 - .01, s * .17 + .01, .52, .84, M["skinwhite"]) for s in (-1, 1)] + [cyl(.07, .05, (3.62, s * .09, .58), M["lampwarm"], "X", 8) for s in (-1, 1)]
    return p + [b(.0, .32, -.01, .01, 2.44, 2.66, M["skinwhite"]), b(-2.1, -1.85, -.01, .01, 2.32, 2.52, M["skinwhite"]), cyl(.045, .08, (-1.2, 0, 2.39), M["red"], "Z", 8), cyl(.045, .08, (.6, 0, .67), M["red"], "Z", 8), rod((4.4, .42, 1.2), (4.72, .46, 1.18), .012, M["alu"], 5)], []
def plane(): return craft(False)
def cargo_plane(): return craft(True)
def propeller(): # turns round X; four blades, twisted, with pale tips
    p = [skin([[(x, r * cos(2 * pi * k / 14), r * sin(2 * pi * k / 14)) for k in range(14)] for x, r in ((-.08, .17), (.02, .172), (.14, .14), (.24, .08), (.29, .015))], M["alu"])]
    for i in range(4):
        rows = []
        for r, w, tw in ((.12, .05, 1.1), (.28, .085, .95), (.55, .095, .62), (.80, .080, .42), (.92, .045, .36)): rows.append([(sin(tw) * u * w + cos(tw) * v * .016, cos(tw) * u * w - sin(tw) * v * .016, r) for u, v in ((-1, 0), (0, 1), (1, 0), (0, -1))])
        for q, m in ((rows[:4], "boot"), (rows[3:], "hullwhite")): o = skin(q, M[m]); o.matrix_basis = Matrix.Rotation(i * pi / 2, 4, "X") @ o.matrix_basis; p.append(o)
    return p, []

ALL = ["marina", "jetty", "jetty_head", "boat", "airport", "plane", "cargo_plane", "propeller"]
build(wanted or ALL, (PRE + "/" if wanted else OUT) + "port.glb")
