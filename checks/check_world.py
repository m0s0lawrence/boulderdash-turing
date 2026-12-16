"""Check: the persistent C cave (World, src/world.c) runs the same rules as the reference engine
(bd_simulate), frame for frame, with flies and walls added and removed between runs."""
import random, sys
from _common import ROOT
from bdturing.engine import World, simulate, step
random.seed(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
bad = 0
for trial in range(40):
    W = World(); ref = {}; walls = set()
    for rnd in range(12):
        for _ in range(random.randint(0, 60)):                   # some new walls on empty squares
            p = (random.randint(0, 50), random.randint(0, 40))
            if p not in ref: walls.add(p); W.add_walls([p])
        gone = random.sample(sorted(walls), min(len(walls), random.randint(0, 15))) if walls else []
        walls -= set(gone); W.remove_walls(gone)
        for _ in range(random.randint(0, 80)):                   # new flies
            p = (random.randint(0, 50), random.randint(0, 40))
            if p not in walls:
                v = (random.choice("FB"), random.randint(1, 4)); ref[p] = v; W[p] = v
        for p in random.sample(sorted(ref), min(len(ref), random.randint(0, 10))):
            del ref[p]; del W[p]
        n = random.randint(1, 40)
        ref = simulate(ref, n, walls); W.step(n)
        if W.as_dict() != ref: bad += 1; break
        if trial < 3 and rnd < 2:                                 # and the plain-Python rules, for a few
            r2 = dict(ref)
            for _ in range(5): r2 = step(r2, walls)
            W2 = World(); W2.add_walls(walls); W2.update(ref); W2.step(5)
            if W2.as_dict() != r2: bad += 1
        reg = W.region(10, 10, 30, 25)
        if reg != {p: v for p, v in ref.items() if 10 <= p[0] <= 30 and 10 <= p[1] <= 25}: bad += 1
        if W.walls_in(5, 5, 20, 20) != {p for p in walls if 5 <= p[0] <= 20 and 5 <= p[1] <= 20}: bad += 1
print("World vs reference engine: %d mismatches in 40 random caves" % bad)
print("RESULT", "PASS" if bad == 0 else "FAIL")
