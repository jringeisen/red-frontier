#!/usr/bin/env python3
"""Makes every sound in assets/sounds from scratch: noise, sines and filters, nothing recorded.
Needs only Python itself:  python3 tools/make_sounds.py   (about half a minute)
Files are 16-bit mono WAV at 32 kHz. Loops are joined end to start so no click is heard."""
import array, math, os, random, sys, wave
from concurrent.futures import ProcessPoolExecutor

RATE = 32000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "sounds")
TAU = 2 * math.pi

def n(sec): return int(sec * RATE)
def silence(sec): return [0.0] * n(sec)
def noise(sec, r): return [r.uniform(-1, 1) for _ in range(n(sec))]

def band(x, f, q, kind="band"):
    """State-variable filter. f may be a number or a function of time in seconds."""
    low = b = 0.0
    out = []
    move = callable(f)
    g = 0.0 if move else math.tan(math.pi * min(f, RATE * 0.45) / RATE)
    k = 1 / q
    for i, v in enumerate(x):
        if move and i % 16 == 0: g = math.tan(math.pi * min(f(i / RATE), RATE * 0.45) / RATE)
        h = (v - low - (g + k) * b) / (1 + g * (g + k))
        m = g * h + b; b = g * h + m
        l = g * m + low; low = g * m + l
        out.append(l if kind == "low" else h if kind == "high" else m * k)
    return out

def env(x, attack, decay):
    """Quick rise, then falls to a thousandth in `decay` seconds."""
    a = max(1, n(attack)); c = math.log(1000) / (decay * RATE)
    return [v * (i / a if i < a else math.exp(-(i - a) * c)) for i, v in enumerate(x)]

def tone(sec, f, shape=((1, 1),)):
    """f: number or function of time. shape: (multiple of f, loudness)."""
    out, p = [], 0.0
    for i in range(n(sec)):
        p += TAU * (f(i / RATE) if callable(f) else f) / RATE
        out.append(sum(a * math.sin(p * m) for m, a in shape))
    return out

def ring(sec, partials):
    """Struck metal, glass or stone: (frequency, loudness, seconds to die away)."""
    out = silence(sec)
    for f, a, d in partials:
        c = math.exp(-math.log(1000) / (d * RATE)); amp = a; w = TAU * f / RATE
        for i in range(len(out)):
            out[i] += amp * math.sin(w * i); amp *= c
    return out

def add(base, x, at=0.0, gain=1.0):
    s = n(at)
    if len(base) < s + len(x): base.extend([0.0] * (s + len(x) - len(base)))
    for i, v in enumerate(x): base[s + i] += v * gain
    return base

def room(x, amount=0.25, size=1.0, tail=0.5):
    """A few soft echoes, like a small metal room."""
    out = x + silence(tail)
    for d, g in ((0.0231, 0.72), (0.0317, 0.68), (0.0413, 0.62), (0.0539, 0.55)):
        k = n(d * size); buf = [0.0] * k; last = 0.0
        for i in range(len(out)):
            v = x[i] if i < len(x) else 0.0
            y = buf[i % k]; last += (y - last) * 0.45
            buf[i % k] = v + last * g
            out[i] += y * amount
    return out

def loop(x, over=0.6):
    """Fades the end into the start (equal loudness), so it repeats without a seam."""
    k = n(over); body = x[:len(x) - k]
    for i in range(k):
        t = i / k * math.pi / 2
        body[i] = body[i] * math.sin(t) + x[len(x) - k + i] * math.cos(t)
    return body

def save(name, x, peak, fade=True):
    mean = sum(x) / len(x); x = [v - mean for v in x]
    if fade:
        for i in range(min(n(0.02), len(x))): x[-1 - i] *= i / n(0.02)
        for i in range(min(32, len(x))): x[i] *= i / 32
    top = max(abs(v) for v in x)
    data = array.array("h", (int(round(v / top * peak * 32767)) for v in x))
    if sys.byteorder == "big": data.byteswap()
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(data.tobytes())
    return f"{name}: {len(x) / RATE:.2f} s"

# ---- interface --------------------------------------------------------------------
def click(r):
    x = env(band(noise(0.05, r), 2600, 1.5), 0.0005, 0.03)
    return save("click", add(x, ring(0.07, [(1450, 0.5, 0.05), (2900, 0.2, 0.03)])), 0.45)
def card(r):
    x = add(silence(0.25), ring(0.18, [(880, 0.6, 0.16), (1760, 0.12, 0.09)]))
    return save("card", room(add(x, ring(0.2, [(1318, 0.6, 0.2), (2636, 0.1, 0.1)]), 0.055), 0.12, tail=0.15), 0.42)
def fit(r):  # a soft tick: two things that belong together
    x = env(band(noise(0.03, r), 1900, 1.2), 0.0005, 0.012)
    return save("fit", room(add(x, ring(0.22, [(784, 0.55, 0.13), (1568, 0.16, 0.08), (2360, 0.05, 0.04)]), 0.002), 0.10, tail=0.12), 0.45)
def order(r):  # a short radio blip
    x = env(tone(0.07, 1180, ((1, 1), (2, 0.25), (3, 0.12))), 0.003, 0.12)
    add(x, env(tone(0.06, 1570, ((1, 1), (2, 0.25), (3, 0.12))), 0.003, 0.10), 0.065)
    return save("order", band(add(x, env(band(noise(0.16, r), 2400, 1.2), 0.002, 0.14), 0, 0.22), 1700, 0.7), 0.4)
def refuse(r):
    x = env(tone(0.13, 233, ((1, 1), (2, 0.5), (3, 0.35))), 0.004, 0.25)
    return save("refuse", band(add(x, env(tone(0.2, 185, ((1, 1), (2, 0.5), (3, 0.35))), 0.004, 0.3), 0.12), 900, 0.7, "low"), 0.5)
def place(r):  # frames set down on dust
    x = env(tone(0.35, lambda t: 58 + 60 * math.exp(-t * 28)), 0.001, 0.32)
    add(x, env(band(noise(0.4, r), 700, 0.8, "low"), 0.002, 0.28), 0, 0.8)
    add(x, ring(0.3, [(620, 0.2, 0.16), (987, 0.14, 0.12), (1710, 0.08, 0.08)]), 0.02)
    return save("place", room(x, 0.12, tail=0.2), 0.75)

# ---- work outside -----------------------------------------------------------------
def pebbles(r, sec, count, lo, hi, loud=1.0, late=1.6):
    out = silence(sec + 0.1)
    for _ in range(count):
        at = sec * r.random() ** late; f = lo * (hi / lo) ** r.random(); d = 0.012 + 0.03 * r.random()
        add(out, env(band(noise(0.05, r), f, 3), 0.0005, d), at, loud * (0.25 + 0.75 * r.random()) * (1 - 0.6 * at / sec))
    return out
def dig_ice(r, k):
    f = (1, 1.09, 0.93)[k]
    x = ring(0.4, [(2310 * f, 0.5, 0.10), (3470 * f, 0.4, 0.13), (4890 * f, 0.25, 0.09), (6120 * f, 0.15, 0.06)])
    add(x, env(band(noise(0.1, r), 3800, 0.9), 0.0004, 0.05), 0, 1.6)
    add(x, env(tone(0.1, lambda t: 110 + 160 * math.exp(-t * 50)), 0.001, 0.09), 0, 0.8)
    return save(f"dig_ice_{k + 1}", add(x, pebbles(r, 0.32, 14, 2600, 8000, 0.9), 0.05), 0.7)
def dig_soil(r, k):  # a shovel into loose ground
    x = env(band(noise(0.32, r), lambda t: 2600 - 5200 * min(t, 0.3), 0.8), 0.035, 0.30)
    add(x, env(band(noise(0.2, r), 380, 0.9, "low"), 0.002, 0.13), 0.0, 1.6)
    return save(f"dig_soil_{k + 1}", add(x, pebbles(r, 0.4, 22, 900, 3600, 0.55, 1.1), 0.12), 0.7)
def dig_metal(r, k):  # a pick on ore
    f = (1, 0.94, 1.07)[k]
    x = ring(0.55, [(1240 * f, 0.5, 0.22), (1987 * f, 0.45, 0.28), (3105 * f, 0.35, 0.20), (4377 * f, 0.22, 0.13), (5930 * f, 0.12, 0.08)])
    add(x, env(band(noise(0.08, r), 2200, 0.8), 0.0003, 0.035), 0, 2.2)
    add(x, env(tone(0.12, lambda t: 90 + 170 * math.exp(-t * 45)), 0.001, 0.10), 0, 1.0)
    return save(f"dig_metal_{k + 1}", add(x, pebbles(r, 0.3, 9, 1500, 4500, 0.7), 0.05), 0.7)
def unload(r, _=0):
    x = pebbles(r, 0.75, 95, 350, 2600, 1.0, 0.9)
    add(x, env(band(noise(0.8, r), 420, 0.8, "low"), 0.05, 0.8), 0, 0.9)
    for i in range(5): add(x, ring(0.2, [(170 + 60 * r.random(), 0.8, 0.12), (411 + 90 * r.random(), 0.4, 0.09)]), 0.08 + 0.13 * i + 0.05 * r.random(), 0.7)
    return save("unload", x, 0.65)
def hammer(r, k):  # a bolt driven into a frame
    f = (1, 1.12, 0.9)[k]
    x = ring(0.5, [(520 * f, 0.6, 0.20), (1127 * f, 0.5, 0.26), (1893 * f, 0.35, 0.20), (2771 * f, 0.22, 0.14), (3990 * f, 0.12, 0.09)])
    add(x, env(band(noise(0.05, r), 1800, 0.8), 0.0003, 0.03), 0, 1.8)
    return save(f"hammer_{k + 1}", room(x, 0.10, tail=0.15), 0.65)
def wrench(r, _=0):  # a power tool: motor winds up, then rattles
    spin = lambda t: 70 + 150 * min(1, t / 0.09) - (60 * max(0, t - 0.38) / 0.12)
    x = tone(0.5, spin, ((1, 0.6), (2, 0.5), (3, 0.4), (5, 0.25), (8, 0.12)))
    hits = tone(0.5, 27)
    x = [v * (0.45 + 0.55 * max(0, h)) for v, h in zip(x, hits)]
    add(x, [v * max(0, h) ** 3 for v, h in zip(band(noise(0.5, r), 2300, 1.2), hits)], 0, 0.9)
    k = len(x); x = [v * min(1, i / n(0.03), (k - i) / n(0.08)) for i, v in enumerate(x)]
    return save("wrench", band(x, 3200, 0.7, "low"), 0.5)
def weld(r, _=0):  # crackle and hiss
    out = [0.0] * n(0.9); level = 0.0; hiss = band(noise(0.9, r), 4200, 0.8)
    for i in range(len(out)):
        if r.random() < 0.0022: level = 0.5 + 0.5 * r.random()
        level *= 0.9965
        out[i] = hiss[i] * (0.16 + level) + 0.12 * math.copysign(1, math.sin(TAU * 100 * i / RATE)) * (0.3 + level)
    k = len(out); out = [v * min(1, i / n(0.04), (k - i) / n(0.12)) for i, v in enumerate(out)]
    return save("weld", band(out, 500, 0.7, "high"), 0.42)

# ---- loops --------------------------------------------------------------------------
def slow(sec, r, step):  # a smooth random line between 0 and 1
    p = [r.random() for _ in range(int(sec / step) + 3)]
    def f(t):
        i = int(t / step); u = t / step - i; u = u * u * (3 - 2 * u)
        return p[i] * (1 - u) + p[i + 1] * u
    return f
def engine(r, _=0):  # electric motors and wheels on gravel, at a middling speed
    sec = 4.6; wob = slow(sec, r, 0.35)
    x = tone(sec, lambda t: 92 + 3 * wob(t), ((1, 0.5), (2, 0.35), (3, 0.2), (6.02, 0.16), (9.04, 0.10), (14.1, 0.04)))
    grit = band(noise(sec, r), 650, 0.7); lift = slow(sec, r, 0.08)
    x = [a * 0.55 + g * (0.5 + 0.9 * lift(i / RATE)) for i, (a, g) in enumerate(zip(x, grit))]
    return save("engine", loop(band(x, 2600, 0.7, "low")), 0.5, False)
def wind(r, _=0):  # thin and quiet
    sec = 10.6; gust = slow(sec, r, 1.3); pitch = slow(sec, r, 0.9)
    x = band(noise(sec, r), lambda t: 260 + 340 * pitch(t), 2.2)
    y = band(noise(sec, r), 180, 0.7, "low")
    return save("wind", loop([(a * 1.2 + b * 0.8) * (0.35 + 0.65 * gust(i / RATE)) for i, (a, b) in enumerate(zip(x, y))], 1.6), 0.5, False)
def storm(r, _=0):  # roar, howl and sand on the hull
    sec = 14.0; gust = slow(sec, r, 1.1); how = slow(sec, r, 0.8); how2 = slow(sec, r, 0.6); sandy = slow(sec, r, 0.35)
    roar = band(band(noise(sec, r), 210, 0.7, "low"), 38, 0.7, "high")
    howl = band(noise(sec, r), lambda t: 330 + 420 * how(t), 9)
    howl2 = band(noise(sec, r), lambda t: 620 + 700 * how2(t), 12)
    sand = band(noise(sec, r), 3900, 0.8)
    out = []
    for i in range(len(roar)):
        t = i / RATE; g = gust(t)
        out.append(roar[i] * 2.6 * (0.5 + 0.5 * g) + howl[i] * 2.0 * g * g + howl2[i] * 1.1 * g ** 3 + sand[i] * 0.34 * (0.25 + 0.75 * sandy(t)) * (0.4 + 0.6 * g))
    return save("storm", loop(out, 2.0), 0.8, False)
def thunder(r, k):  # dust storms on Mars may crackle: a far, dry rumble
    sec = 3.2; roll = slow(sec, r, 0.13)
    x = band(noise(sec, r), lambda t: 60 + 380 * math.exp(-t * 2.2), 0.8, "low")
    x = [v * (0.25 + roll(i / RATE)) * math.exp(-i / RATE * 1.5) * min(1, i / n(0.05)) for i, v in enumerate(x)]
    return save(f"thunder_{k + 1}", add(x, env(band(noise(0.25, r), 2500, 0.8), 0.001, 0.12), 0.02, 0.12), 0.8)
def meteor(r, _=0):  # falls out of the sky, louder and lower as it comes
    sec = 2.4; x = band(noise(sec, r), lambda t: 2600 - 880 * t, 3.0); y = tone(sec, lambda t: 980 - 300 * t, ((1, 0.5), (2.01, 0.2)))
    low = band(noise(sec, r), 240, 0.8, "low")
    return save("meteor", [(a + b * 0.35 + c * 1.4 * (i / len(x))) * (i / len(x)) ** 2.2 for i, (a, b, c) in enumerate(zip(x, y, low))], 0.7)
def impact(r, _=0):  # a blow in the ground, then stones raining down
    x = env(tone(1.6, lambda t: 34 + 95 * math.exp(-t * 9), ((1, 1), (2, 0.3))), 0.002, 1.5)
    add(x, env(band(noise(1.8, r), lambda t: 200 + 1500 * math.exp(-t * 7), 0.7, "low"), 0.001, 1.6), 0, 1.7)
    add(x, pebbles(r, 1.7, 120, 500, 3400, 0.5, 1.2), 0.35)
    return save("impact", room(x, 0.2, 1.7, 0.7), 0.9)
def rocket(r, _=0):  # the engine of the ship: a deep roar that flutters
    sec = 5.2; a = slow(sec, r, 0.06); b = slow(sec, r, 0.4)
    low = band(band(noise(sec, r), 150, 0.8, "low"), 32, 0.7, "high"); mid = band(noise(sec, r), 620, 0.6); top = band(noise(sec, r), 2600, 0.6)
    return save("rocket", loop([(x * 3.0 + y * 0.8 + z * 0.22) * (0.62 + 0.26 * a(i / RATE) + 0.12 * b(i / RATE)) for i, (x, y, z) in enumerate(zip(low, mid, top))]), 0.8, False)
def rain(r, _=0):  # a soft hiss, and drops close by on the roof
    sec = 9.0; g = slow(sec, r, 0.9)
    hiss = band(noise(sec, r), 5200, 0.6); far = band(noise(sec, r), 900, 0.6)
    drops = silence(sec)
    for _ in range(int(sec * 70)):
        i = r.randrange(len(drops)); f = r.uniform(900, 3200); a = r.uniform(0.05, 0.5) ** 2
        for k in range(min(n(0.03), len(drops) - i)): drops[i + k] += a * math.exp(-k / RATE * 160) * math.sin(2 * math.pi * f * k / RATE)
    return save("rain", loop([a * 0.7 * (0.75 + 0.25 * g(i / RATE)) + b * 0.5 + c for i, (a, b, c) in enumerate(zip(hiss, far, drops))], 1.2), 0.5, False)
def plane(r, _=0):  # two propellers that beat against each other, and the air behind them
    low, air = band(noise(4.6, r), 240, 0.8), band(noise(4.6, r), 1500, 0.8); a, b = tone(4.6, 88, tuple((k, 1 / k ** 0.8) for k in range(1, 9))), tone(4.6, 90.5, tuple((k, 1 / k ** 0.8) for k in range(1, 9)))
    return save("plane", loop([(u + v) * 0.28 + x * 1.2 + y * 0.3 for u, v, x, y in zip(a, b, low, air)]), 0.6, False)
def hum(r, _=0):  # pumps and fans of a base
    sec = 4.5; breathe = slow(sec, r, 0.5)
    x = tone(sec, 60, ((1, 0.5), (2, 0.5), (3, 0.2), (4, 0.16), (7, 0.05)))
    air = band(noise(sec, r), 520, 0.7)
    return save("hum", loop([a * 0.5 + b * (0.35 + 0.2 * breathe(i / RATE)) for i, (a, b) in enumerate(zip(x, air))], 0.5), 0.4, False)

# ---- news -----------------------------------------------------------------------------
C, D, E, F, G, A, B = 261.63, 293.66, 329.63, 349.23, 392.0, 440.0, 493.88
def chime(notes, each, last, bright=0.3):
    out = silence(0.1)
    for i, f in enumerate(notes):
        d = last if i == len(notes) - 1 else each * 3
        add(out, ring(d, [(f, 0.6, d), (2 * f, bright, d * 0.6), (3.01 * f, bright * 0.35, d * 0.35), (4.2 * f, bright * 0.12, d * 0.15)]), i * each)
    return out
def pad(freqs, sec, rise=0.15):
    out = silence(sec)
    for f in freqs:
        for off in (0.997, 1.0, 1.004): add(out, tone(sec, f * off, ((1, 0.5), (2, 0.18), (3, 0.08))))
    k = len(out)
    return [v * min(1, i / n(rise)) * (1 - i / k) ** 1.4 for i, v in enumerate(out)]
def built(r, _=0): return save("built", room(chime((G, 2 * C), 0.09, 0.7), 0.16), 0.5)
def rover_ready(r, _=0):
    x = env(tone(0.5, lambda t: 80 + 260 * min(1, t / 0.4), ((1, 0.5), (2, 0.4), (4, 0.2))), 0.05, 1.2)
    return save("rover_ready", room(add(x, chime((A, 2 * E), 0.1, 0.6), 0.32, 0.9), 0.15), 0.5)
def arrived(r, _=0): return save("arrived", room(chime((C, E, G, 2 * C), 0.11, 1.0, 0.2), 0.2), 0.5)
def research(r, _=0): return save("research", room(chime((2 * E, 2 * G, 2 * B, 4 * D), 0.07, 0.9, 0.12), 0.25), 0.42)
def age(r, _=0):
    x = pad((C / 2, C, E, G), 2.6)
    return save("age", room(add(x, chime((G, 2 * C, 2 * E, 2 * G), 0.16, 1.5), 0.15, 1.6), 0.25, 1.4, 0.8), 0.7)
def warning(r, _=0):
    x = silence(0.1)
    for i in range(2): add(x, env(tone(0.24, 622, ((1, 1), (2, 0.4), (3, 0.2))), 0.008, 0.5), i * 0.26); add(x, env(tone(0.24, 466, ((1, 1), (2, 0.4), (3, 0.2))), 0.008, 0.5), 0.13 + i * 0.26)
    return save("warning", room(band(x, 2600, 0.7, "low"), 0.12, tail=0.3), 0.5)
def storm_warning(r, _=0):  # a siren that climbs twice, with wind behind it
    x = silence(0.1)
    for i in range(2):
        s = tone(1.15, lambda t: 300 + 260 * math.sin(math.pi * min(1, t / 1.15)) ** 0.8, ((1, 0.8), (2, 0.35), (3, 0.2)))
        k = len(s); add(x, [v * min(1, j / n(0.1), (k - j) / n(0.3)) for j, v in enumerate(s)], i * 1.15)
    add(x, env(band(noise(2.6, r), 420, 1.2), 1.3, 2.5), 0, 0.9)
    return save("storm_warning", room(band(x, 1900, 0.7, "low"), 0.3, 1.6, 0.8), 0.6)
def lost(r, _=0): return save("lost", room(add(pad((A / 2, C, E), 1.8, 0.05), chime((E, C, A / 2), 0.24, 1.2, 0.15), 0, 1.2), 0.25, 1.4), 0.6)
def night(r, _=0): return save("night", room(chime((E, D, A / 2 * 1.4983), 0.3, 1.6, 0.08), 0.35, 1.6, 0.8), 0.35)
def claimed(r, _=0): return save("claimed", room(add(pad((C, G), 1.0, 0.02), chime((G, G, 2 * C), 0.1, 0.7), 0, 1.1), 0.18), 0.55)
def win(r, _=0):
    x = add(pad((F / 2, A, 2 * C), 1.3), pad((G / 2, B, 2 * D), 1.3), 0.7); add(x, pad((C / 2, C, E, G, 2 * C), 3.4), 1.4, 1.2)
    return save("win", room(add(x, chime((G, 2 * C, 2 * E, 2 * G, 4 * C), 0.15, 2.0), 1.4, 1.8), 0.3, 1.5, 1.0), 0.8)
def lose(r, _=0):
    x = add(pad((A / 2, C, E), 1.6), pad((F / 2, A / 2, C), 1.6), 0.9)
    return save("lose", room(add(x, pad((E / 4, E / 2, B / 2, G / 2), 3.2), 1.8, 1.2), 0.35, 1.7, 1.0), 0.75)

JOBS = [(f, 0) for f in (click, card, fit, order, refuse, place, unload, wrench, weld, engine, wind, storm, hum, built, rover_ready, arrived, research, age, warning, storm_warning, lost, night, claimed, win, lose, meteor, impact, rocket, rain, plane)] \
     + [(f, k) for f in (dig_ice, dig_soil, dig_metal, hammer) for k in range(3)] + [(thunder, k) for k in range(2)]
def run(i):
    f, k = JOBS[i]
    r = random.Random(f"{f.__name__} {k}")  # the same file every time
    return f(r, k) if f.__code__.co_argcount == 2 else f(r)
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    with ProcessPoolExecutor(6) as pool:
        for line in pool.map(run, range(len(JOBS))): print(line)
