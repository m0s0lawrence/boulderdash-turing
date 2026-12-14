"""Check 3b (Lemma 2, cells do not interfere): simulate cell (0, 0) together with every cell whose
footprint comes near it (find_neighbours.py), with each signal lane that feeds those cells or passes near
cell (0, 0) independently present or absent.  In every combination, every cell must output exactly the
Rule 110 value of its inputs, nothing may collide with a placed structure, and nothing but signal
gliders may be left moving near cell (0, 0).  By translation, this covers every cell of the lattice."""
import itertools, json, os, sys, time
from multiprocessing import Pool
from _common import ROOT, simulate, signal_shapes, movers, normal
from bdturing import load_cell, Lattice
from bdturing.lattice import add

c = load_cell()
_nb = os.path.join(ROOT, "checks", "neighbours.json")
if not os.path.exists(_nb): sys.exit("run find_neighbours.py first: it writes checks/neighbours.json")
NB = json.load(open(_nb))
WIN = [(0, 0)] + [tuple(k) for k in NB["near_cells"]]
needed = {(i - 1, k + d) for (i, k) in WIN for d in (-1, 0, 1)} - set(WIN)
FREE = sorted(needed | {tuple(k) for k in NB["near_lanes"]})
M = NB["margin"]
def D(i, k): return add(add((0, 0, 0), c.V, i), c.H, k)
SIG = signal_shapes(c)
FOOT = {tuple(p) for p in NB["footprint"]}
DIL = {(x + a, y + b) for (x, y) in FOOT for a in range(-M, M + 1) for b in range(-M, M + 1)}

def one(bits):
    L = Lattice(WIN, dict(zip(FREE, bits)), lazy=False)
    L.run()
    bad = [("wrong", k, L.val[k], L.state.get(k)) for k in WIN if L.state.get(k) != L.val[k]]
    bad += [("collision",) + tuple(x) for x in L.collisions]
    # anything but signal gliders left moving near cell (0, 0)?
    near = {p: v for p, v in L.cur.items() if p in DIL}
    for cl in movers(near, L.walls):
        if normal(cl) not in SIG: bad.append(("stray", sorted(cl)[0]))
    return bad

if __name__ == "__main__":
    combos = list(itertools.product((0, 1), repeat=len(FREE)))
    print("window: cell (0, 0) and its near cells %s" % WIN[1:])
    print("signal lanes set present or absent independently: from %s -> %d combinations" % (FREE, len(combos)))
    t0 = time.time()
    with Pool(int(os.environ.get("NP", os.cpu_count() or 2))) as p:
        res = p.map(one, combos, chunksize=2)
    fails = [(b, r) for b, r in zip(combos, res) if r]
    for b, r in fails[:10]: print("FAIL", b, r[:3])
    print("%d combinations, %d failures, %d s" % (len(combos), len(fails), time.time() - t0))
    print("RESULT", "PASS" if not fails else "FAIL")
