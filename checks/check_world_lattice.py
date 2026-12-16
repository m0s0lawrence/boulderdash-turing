"""Check: a Lattice run with the persistent C cave (world=True, the default) goes through exactly the same
states as one with the original engine (world=False): the whole cave is compared every STEP frames.

    python3 check_world_lattice.py [BITS] [--row 0110...] [--fuse] [--step 997]"""
import sys, time
from _common import ROOT
from bdturing import Lattice, Fuse
from bdturing.lattice import from_row
a = sys.argv
bits = [int(c) for c in a[a.index("--row") + 1]] if "--row" in a else [int(c) for c in "0001001101111100"]
fuse = Fuse() if "--fuse" in a else None
STEP = int(a[a.index("--step") + 1]) if "--step" in a else 997
cells, sources = from_row(bits)
A = Lattice(cells, sources, fuse=fuse, world=False); B = Lattice(cells, sources, fuse=fuse, world=True)
T = A.end_time(); ta = tb = 0.0; n = 0; diff = 0
while A.t < T:
    to = min(T, A.t + STEP)
    t0 = time.time(); A.advance(to); ta += time.time() - t0
    t0 = time.time(); B.advance(to); tb += time.time() - t0
    n += 1
    if B.cur.as_dict() != A.cur or A.walls != B.walls or A.state != B.state or A.collisions != B.collisions:
        diff += 1; print("  DIFFERENT at frame", A.t, flush=True); break
print("%d cells, %d comparisons up to frame %d: %s;  original engine %.1f s, persistent cave %.1f s (x%.1f)" %
      (len(cells), n, A.t, "identical" if not diff else "DIFFERENT", ta, tb, ta / max(tb, 1e-9)))
print("cells read: %d, wrong: %d" % (len(B.state), len(B.wrong())))
print("RESULT", "PASS" if not diff and len(B.state) == len(cells) and not B.wrong() else "FAIL")
