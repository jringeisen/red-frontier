#!/usr/bin/env python3
"""Composes and plays the music of the story: assets/music/story_1.wav to story_5.wav, one piece for each scene. Nothing recorded, nothing borrowed.
Needs only Python itself:  python3 tools/make_music.py [folder]   (about half a minute)
A scene lasts 8.5 seconds, 12 beats. Each piece rings on for a few seconds after that, into the next one. 16-bit stereo WAV at 32 kHz.
One theme (D F E A, C B flat A) goes through all of them: alone on a piano, low on a cello, driven by strings, on the horns, and at last in D major."""
import array, math, os, random, sys, wave
from concurrent.futures import ProcessPoolExecutor
RATE, SCENE, BEAT, TAIL = 32000, 8.5, 8.5 / 12, 4.0
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "music")
TAU, SIZE = 2 * math.pi, 2048
hertz = lambda note: 440 * 2 ** ((note - 69) / 12)
THEME = [(0, 2, 74), (2, 1, 77), (3, 1, 76), (4, 3, 69), (7, 1, 72), (8, 2, 70), (10, 2, 69)] # beat, beats, note

def bump(f, at, wide): return math.exp(-((f - at) / wide) ** 2)
def colour(kind, f, k): # how loud overtone k of a tone of f hertz is
    h = f * k
    if kind == "strings": return k ** -1.15 * (0.55 + 0.9 * bump(h, 500, 350) + 0.6 * bump(h, 1500, 900)) * math.exp(-h / 6500)
    if kind == "bright": return k ** -0.75 * math.exp(-h / 7000)
    if kind == "horn": return k ** -1.2 * (0.4 + bump(h, 450, 400)) * math.exp(-h / 1700)
    if kind == "brass": return k ** -0.65 * (0.5 + bump(h, 1100, 900)) * math.exp(-h / 4200)
    if kind == "choir": return k ** -1.0 * (0.10 + 1.6 * bump(h, 700, 170) + 0.9 * bump(h, 1120, 190) + 0.30 * bump(h, 2700, 400) + (0.8 if k == 1 else 0))
    return {1: 1.0, 2: 0.35, 3: 0.12}.get(k, 0) # a plain deep tone
def table(kind, f, r):
    t = [0.0] * SIZE
    for k in range(1, 41):
        a = colour(kind, f, k)
        if f * k > 13000 or a < 0.0008: continue
        p = r.random() * TAU; w = TAU * k / SIZE
        for i in range(SIZE): t[i] += a * math.sin(w * i + p)
    rms = math.sqrt(sum(v * v for v in t) / SIZE); return [v / rms for v in t]

class Piece:
    def __init__(s, seed): s.n = int((SCENE + TAIL) * RATE); s.l, s.r, s.R = [0.0] * s.n, [0.0] * s.n, random.Random(seed)
    def tone(s, kind, note, at, long, loud, attack=.25, release=.5, swell=None, people=4, wide=.7, pan=0.0, shine=None, shake=.0045):
        """Several players on one note, each a little off. at, long in beats. swell: loudness from start to end; shine: how much of a brighter table comes in"""
        f = hertz(note); t0, dur = at * BEAT, long * BEAT; tab = table(kind, f, s.R); hot = table(shine, f, s.R) if shine else None; a0, a1 = swell or (1, 1)
        for q in range(people):
            place = pan + wide * ((q + .5) / people * 2 - 1); gl, gr = math.cos((place + 1) * math.pi / 4), math.sin((place + 1) * math.pi / 4)
            f1 = f * 2 ** (s.R.gauss(0, 5) / 1200); vib, beat = s.R.uniform(4.6, 6.0), s.R.random() * TAU; late = s.R.uniform(0, .03) if people > 1 else 0
            p = s.R.random() * SIZE; i = int((t0 + late) * RATE); end = min(s.n, int((t0 + dur + release) * RATE)); g = 0.0; k = loud / math.sqrt(people); L, R = s.l, s.r
            while i < end:
                m = min(64, end - i); t = i / RATE - t0 - late
                e = min(1, t / attack) if attack else 1; e = e * e * (3 - 2 * e)
                if t > dur: e *= max(0, 1 - (t - dur) / release) ** 2
                x = min(1, max(0, t / dur)); want = k * e * (a0 + (a1 - a0) * x); d = (want - g) / m; step = f1 * SIZE / RATE * (1 + shake * min(1, t / .5) * math.sin(TAU * vib * t + beat))
                if hot:
                    b = max(0, min(1, (a0 + (a1 - a0) * x) * e)) ** 2 * .8; c = 1 - b
                    for j in range(i, i + m): z = int(p) & 2047; v = (tab[z] * c + hot[z] * b) * g; L[j] += v * gl; R[j] += v * gr; p += step; g += d
                else:
                    for j in range(i, i + m): v = tab[int(p) & 2047] * g; L[j] += v * gl; R[j] += v * gr; p += step; g += d
                i += m
    def struck(s, note, at, loud, pan=0.0, soft=1.0): # a piano string: overtones that die away one after another
        f = hertz(note); i0 = int(at * BEAT * RATE); gl, gr = math.cos((pan + 1) * math.pi / 4), math.sin((pan + 1) * math.pi / 4)
        for k in range(1, 13):
            h = f * k * math.sqrt(1 + .0004 * k * k)
            if h > 12000: break
            for off in (-.35, .4):
                a = loud * .5 * k ** (-1.1 - .5 * soft) * math.exp(-h / 5200); w = 2 * math.cos(TAU * (h + off * .6) / RATE); fall = math.exp(-1 / (RATE * 2.6 / (1 + .5 * k) * (440 / f) ** .4)); y1, y2 = 0.0, -math.sin(TAU * h / RATE); w *= fall; f2 = fall * fall; L, R = s.l, s.r; top = min(s.n, i0 + int(RATE * 6 / (1 + .3 * k)))
                for j in range(i0, top): y = w * y1 - f2 * y2; y2 = y1; y1 = y; r = min(1.0, (j - i0) / 96); L[j] += y * a * gl * r; R[j] += y * a * gr * r
    def drum(s, at, loud, high=96, low=46, long=1.1, skin=.5, pan=0.0): # a big drum: a falling tone, and the slap of the skin
        i0 = int(at * BEAT * RATE); p = 0.0; b = c = 0.0; gl, gr = math.cos((pan + 1) * math.pi / 4) * loud, math.sin((pan + 1) * math.pi / 4) * loud; rnd = s.R.random; fall = math.log(1000) / long
        for j in range(i0, min(s.n, i0 + int(long * RATE))):
            t = (j - i0) / RATE; p += TAU * (low + (high - low) * math.exp(-t * 22)) / RATE; b += (rnd() * 2 - 1 - b) * .16; c += (b - c) * .05; v = (math.sin(p) * math.exp(-t * fall) + (b - c) * skin * 3 * math.exp(-t * 28)) * min(1, t * 700); s.l[j] += v * gl; s.r[j] += v * gr
    def cymbal(s, at, long, loud, rise=False): # rise: swells up to a stop, else a crash that dies away
        i0 = max(0, int(at * BEAT * RATE)); n = int(long * BEAT * RATE); x1 = x2 = y1 = y2 = 0.0; rnd = s.R.random
        for j in range(i0, min(s.n, i0 + n)):
            x = (j - i0) / n; e = x ** 3 * min(1, (1 - x) * 30) if rise else math.exp(-x * 6.5) * min(1, x * n / 60); a, b = rnd() - .5, rnd() - .5; y1 = .80 * (y1 + a - x1); x1 = a; y2 = .80 * (y2 + b - x2); x2 = b; s.l[j] += y1 * e * loud; s.r[j] += y2 * e * loud
    def hall(s, wet=.30, size=1.0): # the echo of a large hall
        def side(x, more):
            out = [0.0] * s.n; x = [v * .05 for v in x]
            for d in (1617, 1711, 1857, 1968, 2064, 2167, 2261, 2347):
                k = int((d + more) * size); buf, last, q = [0.0] * k, 0.0, 0
                for j in range(s.n):
                    y = buf[q]; last += (y - last) * .62; buf[q] = x[j] + last * .885; out[j] += y; q += 1
                    if q == k: q = 0
            for d in (556, 441, 341, 225):
                k = d + more; buf, q = [0.0] * k, 0
                for j in range(s.n):
                    b = buf[q]; v = out[j]; out[j] = b - v; buf[q] = v + b * .5; q += 1
                    if q == k: q = 0
            return out
        a, b = side(s.l, 0), side(s.r, 23); s.l = [x + wet * y for x, y in zip(s.l, a)]; s.r = [x + wet * y for x, y in zip(s.r, b)]
    def save(s, name, peak):
        for x in (s.l, s.r): # nothing below what a speaker can play
            for _ in range(2):
                m = 0.0
                for j in range(s.n): m += (x[j] - m) * .009; x[j] -= m
        top = sorted(max(abs(a), abs(b)) for a, b in zip(s.l, s.r))[int(s.n * .997)]; g = peak / top; out = array.array("h"); fade = int(1.6 * RATE)
        for j in range(s.n):
            e = min(1, j / 60) * min(1, (s.n - 1 - j) / fade)
            for v in (s.l[j] * g, s.r[j] * g): m = abs(v); v = v if m < .6 else math.copysign(.6 + .34 * math.tanh((m - .6) / .34), v); out.append(int(v * e * 32767))
        if sys.byteorder == "big": out.byteswap()
        with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(out.tobytes())
        return "%-8s %5.1f s  loudness %.3f" % (name, s.n / RATE, math.sqrt(sum((a * g) ** 2 + (b * g) ** 2 for a, b in zip(s.l, s.r)) / s.n / 2))

def chord(p, kind, notes, at, long, loud, **k):
    for i, note in enumerate(notes): p.tone(kind, note, at, long, loud, pan=.35 * (i / max(1, len(notes) - 1) * 2 - 1), **k)
def one(): # Earth from far away: a deep drone, a few voices, and the theme alone on a piano
    p = Piece(1); p.drum(0, .9, 60, 31, 4.0, .05)
    p.tone("deep", 26, 0, 12, .30, attack=2, release=2); p.tone("strings", 38, 0, 12, .13, attack=2.5, release=2, swell=(.6, 1)); p.tone("strings", 45, 2, 10, .08, attack=2.5, release=2)
    chord(p, "choir", (62, 65, 69), 3.5, 4.3, .040, attack=1.6, release=1.4); chord(p, "choir", (62, 65, 70), 7.8, 4.2, .055, attack=1.2, release=1.8)
    p.tone("strings", 86, 1, 11, .016, attack=2.5, release=2, people=5)
    for at, _, note in THEME: p.struck(note, at + .5 if at else .5, .17, .15); 
    p.struck(50, .5, .10, -.2); p.struck(45, 4.5, .09, -.2); p.struck(46, 8.5, .10, -.2); p.hall(.55, 1.15); return p.save("story_1", .36)
def two(): # the dead city: a blow, a heartbeat, high strings that rub against each other, a cello with the theme
    p = Piece(2); p.drum(0, 1.0, 70, 33, 3.6, .35); chord(p, "horn", (26, 38, 39), 0, 3, .13, attack=.03, release=2, swell=(1, .25))
    for at in (4, 8): p.drum(at, .50, 74, 40, .9, .2); p.drum(at + .45, .32, 70, 38, .8, .15)
    for bar, notes in enumerate(((50, 57, 65), (50, 58, 67), (49, 57, 64))): chord(p, "strings", notes, bar * 4, 4, .070, attack=.7, release=.9)
    p.tone("deep", 26, 0, 12, .24, attack=.6, release=2)
    for note, a in ((81, .020), (82, .020), (88, .010)): p.tone("strings", note, 1, 11, a, attack=2, release=1.6, people=5, shake=.011)
    for at, long, note in THEME: p.tone("strings", note - 24, at, long * .98, .17, attack=.14, release=.35, people=2, wide=.12, pan=-.15, shake=.0075, swell=(.8, 1))
    for at, note in ((2.5, 93), (6.5, 88), (10.5, 85)): p.struck(note, at, .05, .5)
    p.hall(.42, 1.1); return p.save("story_2", .48)
def pulse(p, bars, loud, up=0, grow=(1, 1), each=2): # short strokes of the low strings that drive on
    n = len(bars) * 4 * each
    for i in range(n):
        root, third, fifth = bars[i // (4 * each)]; note = (root, fifth, root + 12, fifth, third + 12, fifth, root + 12, fifth)[i % 8]; a = loud * (grow[0] + (grow[1] - grow[0]) * i / n) * (1.3 if i % (2 * each) == 0 else .85)
        p.tone("strings", note + up, i / each, .55 / each, a, attack=.012, release=.13, people=3, wide=.5, pan=-.25, shake=0, shine="bright", swell=(1, .5))
def three(): # the dry land: people walk, and the music begins to walk with them
    p = Piece(3); bars = ((46, 50, 53), (48, 52, 55), (50, 53, 57)); p.drum(0, .8, 80, 38, 2.0, .3)
    pulse(p, bars, .13, 0, (.6, 1.25))
    for bar, (a, b, c) in enumerate(bars): chord(p, "horn", (a - 12, a, c), bar * 4, 4, .105, attack=.35, release=.5, swell=(.6, 1), shine="brass"); chord(p, "strings", (a + 12, b + 12, c + 12), bar * 4, 4, .05, attack=.5, release=.5, swell=(.7, 1 + .2 * bar))
    for i in range(12): p.drum(i, .22 + .035 * i, 92, 48, .7, .5, .25 * (-1) ** i)
    for at in (9.5, 10.5, 11, 11.5): p.drum(at, .5, 100, 52, .6, .7, .3)
    for at, long, note in ((0, 3, 77), (3, 1, 74), (4, 3, 79), (7, 1, 76), (8, 2, 81), (10, 2, 84)): p.tone("strings", note, at, long, .060 + .003 * at, attack=.18, release=.35, people=6, shine="bright", swell=(.8, 1))
    p.cymbal(8.5, 3.5, .30, True); p.hall(.32); return p.save("story_3", .66)
def four(): # the rocket: everybody plays, the horns have the theme
    p = Piece(4); bars = ((50, 53, 57), (46, 50, 53), (48, 52, 55)); p.cymbal(0, 5, .34); p.drum(0, 1.2, 84, 36, 2.6, .6)
    pulse(p, bars, .105, 0, (1, 1.2), 4)
    for bar, (a, b, c) in enumerate(bars): chord(p, "horn", (a - 24, a - 12, c - 12), bar * 4, 4, .14, attack=.06, release=.4, swell=(1, .75), shine="brass"); chord(p, "choir", (a + 12, b + 12, c + 12, a + 24), bar * 4, 4, .060, attack=.22, release=.6)
    for at, long, note in ((0, 2, 74), (2, 1, 77), (3, 1, 76), (4, 3, 74), (7, 1, 77), (8, 2, 79), (10, 2, 76)):
        p.tone("horn", note - 12, at, long * .97, .24, attack=.06, release=.25, people=5, wide=.5, shine="brass", swell=(1, .85), shake=.003); p.tone("strings", note + 12, at, long, .065, attack=.12, release=.3, people=6, shine="bright")
    for bar in range(3):
        for at, a in ((0, .95), (1.5, .5), (2, .7), (3, .6), (3.5, .6)): p.drum(bar * 4 + at, a, 94, 44, 1.0, .6, .2 * (1 if at % 1 else -1))
    for i in range(8): p.drum(10 + i / 4, .28 + .06 * i, 104, 56, .4, .8, .4 * (-1) ** i)
    p.cymbal(9, 3, .42, True); p.hall(.30); return p.save("story_4", .84)
def five(): # four people go: the same theme opens into D major, and stays
    p = Piece(5); p.cymbal(0, 5, .30); p.drum(0, 1.2, 84, 35, 2.8, .5)
    for bar, (a, b, c) in enumerate(((46, 50, 53), (48, 52, 55))):
        chord(p, "horn", (a - 12, a, c), bar * 4, 4, .14, attack=.08, release=.4, swell=(.8, 1), shine="brass"); chord(p, "choir", (a + 12, b + 12, c + 12, a + 24), bar * 4, 4, .070, attack=.3, release=.6, swell=(.8, 1)); chord(p, "strings", (a + 12, c + 12, b + 24), bar * 4, 4, .07, attack=.3, release=.5)
        for at, k in ((0, .8), (2, .5), (3, .6)): p.drum(bar * 4 + at, k, 90, 42, 1.1, .5)
    for at, long, note in ((0, 2, 74), (2, 1, 77), (3, 1, 74), (4, 2, 76), (6, 1, 79), (7, 1, 76)): p.tone("strings", note + 12, at, long, .085, attack=.12, release=.35, people=6, shine="bright"); p.tone("horn", note - 12, at, long, .17, attack=.08, release=.3, people=4, shine="brass")
    for i in range(12): p.drum(6.5 + i / 8, .10 + .05 * i, 80, 55, .35, .4)
    p.cymbal(4.5, 3.5, .38, True); p.cymbal(8, 6, .36); p.drum(8, 1.35, 86, 36.7, 3.2, .5)
    chord(p, "horn", (38, 50, 57, 62), 8, 5.5, .15, attack=.05, release=2.6, swell=(1, .45), shine="brass"); chord(p, "choir", (62, 66, 69, 74, 78), 8, 6, .075, attack=.2, release=2.6, swell=(1, .7)); chord(p, "strings", (50, 66, 69, 74, 81, 86), 8, 6, .065, attack=.12, release=2.8, swell=(1, .6)); p.tone("deep", 26, 8, 6, .28, attack=.05, release=2.5)
    for i, note in enumerate((74, 78, 81, 86, 90)): p.struck(note, 9 + i * .5, .10, .1 * i)
    p.hall(.42, 1.1); return p.save("story_5", .84)

def run(f): return globals()[f]()
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    with ProcessPoolExecutor(5) as pool:
        for line in pool.map(run, ("one", "two", "three", "four", "five")): print(line)
