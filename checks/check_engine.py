"""Check 1: the C engine agrees with the plain-Python statement of the rules, frame for frame, on random
crowded caves with walls; and the six gliders of the paper have the stated periods and displacements."""
import json, random
from _common import ROOT, simulate
from bdturing.engine import step, shift

def random_cave(rng, n, size, nwall):
    sq = rng.sample([(x, y) for x in range(size) for y in range(size)], n + nwall)
    state = {p: (rng.choice("FB"), rng.randint(1, 4)) for p in sq[:n]}
    return state, set(sq[n:])

rng = random.Random(110); bad = 0; trials = 300
for trial in range(trials):
    size = rng.randint(4, 30); n = rng.randint(1, size * size // 3); nw = rng.randint(0, size * size // 4)
    state, walls = random_cave(rng, n, size, nw)
    py = dict(state)
    for t in range(1, 61):
        py = step(py, walls)
        c = simulate(state, t, walls)
        if c != py: bad += 1; print("MISMATCH trial", trial, "frame", t); break
print("engine: %d random caves x 60 frames, C vs Python mismatches: %d" % (trials, bad))

G = json.load(open(ROOT + "/data/gliders.json"))["gliders"]; gbad = 0
for g in G:
    st = {(x, y): (k, d) for x, y, k, d in g["flies"]}
    after = simulate(st, g["period"])
    ok = after == shift(st, *g["displacement"]) and all(simulate(st, p) != shift(st, *g["displacement"]) for p in range(1, g["period"]))
    gbad += not ok
    print("glider %-4s (%s): period %d, moves %s per period: %s" % (g["name"], g["community_name"], g["period"], tuple(g["displacement"]), "ok" if ok else "FAILED"))
print("RESULT", "PASS" if bad == 0 and gbad == 0 else "FAIL")
