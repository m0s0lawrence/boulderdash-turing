"""Check 4: grow Rule 110 from a single 1 in the cave, out to GENS generations (default 30; the paper uses
100), and compare every cell's output, read from the flies, with Rule 110 computed directly.

    python3 run_rule110.py [GENS] [--full] [--row 0110100111]

--full places every cell's structures from the first frame and never removes debris (slower; checks that
the lazy simulation changes nothing).  --row starts from a given finite row instead of a single 1.  --fuse makes
the input row a row of input cells that set themselves off: nothing is injected, a single runner lights the
fuse (bdturing/fuse.py).  --threads N steps the cave with N threads (src/world_mt.c; same results).
--checkpoint FILE (with --full and --threads) saves the run to FILE every hour (--checkpoint-every SECONDS) and,
if FILE exists, carries on from it, with any number of threads."""
import sys, time, json, os
from _common import ROOT
from bdturing import Lattice, Fuse
from bdturing.lattice import single_one, from_row

args = [a for a in sys.argv[1:] if not a.startswith("--")]
full = "--full" in sys.argv
if "--row" in sys.argv:
    bits = [int(ch) for ch in sys.argv[sys.argv.index("--row") + 1]]
    cells, sources = from_row(bits); args = []
    label = "row " + "".join(map(str, bits))
else:
    gens = int(args[0]) if args else 30
    cells, sources = single_one(gens); label = "a single 1, %d generations" % gens
fuse = Fuse() if "--fuse" in sys.argv else None
if fuse: label += ", lit by the fuse"
opt = lambda name, default=None: sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
threads = int(opt("--threads", 0)); ckpt = opt("--checkpoint"); ck_every = float(opt("--checkpoint-every", 3600))
if ckpt and not (full and threads): sys.exit("--checkpoint needs --full and --threads")
t0 = time.time()
L = Lattice(cells, sources, lazy=not full, fuse=fuse, threads=threads)
print("Rule 110 from %s: %d cells, frames %d..%d%s%s" % (label, len(cells), L.t, L.end_time(), " (all structures from the start)" if full else "",
      ", %d threads" % threads if threads else ""), flush=True)
if ckpt and os.path.exists(ckpt):
    L.resume(ckpt); print("  carrying on from %s at frame %d (%d cells read so far); %d s" % (ckpt, L.t, len(L.state), time.time() - t0), flush=True)
elif threads:
    L.advance(L.t); print("  every structure placed: %d flies; %d s" % (len(L.cur), time.time() - t0), flush=True)
if threads > 1: L.cur.rehome()
L.run(report=lambda z, s: print("  frame %d: %d cells read, %d wrong, %d flies in play, %d s" % (z.t, len(z.state), len(z.wrong()), len(z.cur), s), flush=True),
      checkpoint=ckpt, checkpoint_every=ck_every)
rows = sorted({i for i, k in L.cells}); ks = sorted({k for i, k in L.cells} | {k for i, k in sources})
if len(ks) <= 140:
    print()
    print("".join("#" if sources.get((0, k)) else "." for k in ks), "  (row 0)")
    for i in rows:
        print("".join(("#" if L.state[(i, k)] == 1 else "." if L.state[(i, k)] == 0 else "?") if (i, k) in L.state else " " for k in ks))
ones = sum(1 for k in L.state if L.state[k] == 1)
print()
print("cells read from the cave: %d (%d ones, %d zeros); disagreeing with Rule 110: %d; collisions: %d; %d s" %
      (len(L.state), ones, len(L.state) - ones, len(L.wrong()), len(L.collisions), time.time() - t0))
if fuse:
    # the runner must end swallowed: nothing moving near the end of the row
    from bdturing.engine import simulate
    DL = L.D(L.inputs[-1]); tip, _ = fuse.end_tip(); tip = (tip[0] + DL[1], tip[1] + DL[2])
    x0, y0, x1, y1 = tip[0] - 79, tip[1] - 9, tip[0] + 79, tip[1] + 9
    near = L.cur.region(x0, y0, x1, y1) if L.world else {p: v for p, v in L.cur.items() if x0 <= p[0] <= x1 and y0 <= p[1] <= y1}
    eaten = simulate(near, 8, L.walls_near(x0 - 12, y0 - 12, x1 + 12, y1 + 12)) == near
    print("the runner, at the end of the row:", "swallowed" if eaten else "NOT swallowed")
else: eaten = True
print("RESULT", "PASS" if not L.wrong() and not L.collisions and len(L.state) == len(cells) and eaten else "FAIL")
